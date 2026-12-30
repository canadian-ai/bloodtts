# 01 · NeuTTS architecture: from `runtime/include/neutts.h` to audio

Task: BloodTTS 01 (`m17bygne0bymwwfckp6hgp3sxd8n3sv9`). Read from `neuphonic/neutts` at
`dfd1c3c88297c190f69ca6b7f7b3431373a211fa` (tag `v2.1.0`, runtime `2.1.0`). Paths below are in that tree.

Each statement is marked **[read]** (seen in the source or its README) or **[inferred]** (my reading of
names and constants, not confirmed by running the model). Nothing here was measured with weights: see
[01-setup-and-timings.md](01-setup-and-timings.md).

## The short version

NeuTTS Mini 1 is one C library (`libneutts`) with a 275-line C header. Text goes in as written, 24 kHz mono
float audio comes out, and **word timings and their byte ranges in the source text are part of the API**.
That last point matters most for BloodTTS: captions need no forced aligner and no second model.

```
text (UTF-8, as written) + language + voice (.mtv + its transcript) + seed
        │
        ▼  runtime/include/neutts.h            public C API: neutts_*            [read]
        ▼  runtime/src/neutts.cpp              API layer, telemetry counters      [read]
        ▼  runtime/src/engine/neutts_mini.cpp  engine (mtts_*): request, sentence
        │                                      split, streaming, word bookkeeping [read]
        ▼  runtime/src/runtime/text/           text front-end: per-language number,
        │                                      date, money, unit read-out; ICU    [read]
        ▼  runtime/src/runtime/models/minitts/ minitts.cpp: backbone  → latent frames
        │                                      minidec.cpp: decoder   → waveform  [read]
        ▼  runtime/src/runtime/src/            "neurun": GGUF loader, tokenizers,
        │                                      matmul kernels, memory             [read]
        ▼  runtime/third_party/ggml            tensor library, CPU backend only   [read]
        │
        ▼
24 kHz mono float PCM in [-1, 1]  +  words[{text, start_s, end_s, source byte range}]
```

## Layer by layer

### 1. Public API (`runtime/include/neutts.h`)

| Call | What it gives BloodTTS | |
| --- | --- | --- |
| `neutts_model_open(backbone, decoder, options, &model)` | Loads the two GGUF files. `options.data_dir` is the front-end's data folder the build makes (`neutts-data`). `options.telemetry = 0` turns reporting off for this model. `options.n_threads <= 0` picks the device default. | [read] |
| `neutts_voice_open(model, voice.mtv, transcript, lang, &voice)` | A voice is a `.mtv` file **plus the exact words spoken in its recording**. The transcript is a runtime input, not metadata. | [read] |
| `neutts_synthesize(...)` | Whole audio at once. | [read] |
| `neutts_synthesize_stream_ex(..., options, on_audio, on_sources, on_word, user, &audio)` | Audio in pieces on the calling thread; `on_word(index, text, start_s, end_s)` once per word, in order; `on_sources(n, begins, ends)` once, with each word's byte range in the text as written. `options.sentences = 1` speaks sentence by sentence. | [read] |
| `neutts_audio_word`, `neutts_audio_word_source` | The same timings and ranges after the call. | [read] |
| `neutts_normalise(model, text, lang, &out)` | The text as it will be read ("$5" → "five dollars"). | [read] |
| `neutts_voice_create(_ex)` | Makes a `.mtv` from a recording, with the optional voice-encoder GGUF. Reports quality warnings (too short, noisy, transcript mismatch, …). | [read] |

Rules the bindings must respect, all from the header **[read]**:

- **One call at a time per model.** Calls on one model are serialised. Parallel narration needs one model per worker.
- **30 s per call.** Longer text is refused, or the audio stops at the limit (`neutts_audio_cut_short`). With
  `sentences = 1` the limit is per sentence, and a text may have up to 2,000 characters (600 without a space).
- **Deterministic per machine.** "The same seed gives the same audio for the same text and voice on a newly opened
  model, on the same compute and computer." It is *not* promised across CPUs. A film's audio must therefore be
  rendered once and stored, not re-rendered per frame or per machine.
- **Callbacks run on the calling thread.** `on_word` never fires during an audio callback. Word text pointers are
  valid during the callback only.
- **Close voices before the model.** Errors come back as `neutts_status`; `neutts_last_error()` is per thread.
- Sample rate is fixed: `NEUTTS_SAMPLE_RATE 24000`.

### 2. API layer and engine (`src/neutts.cpp`, `src/engine/neutts_mini.cpp`)

- `neutts.cpp` maps `neutts_*` to the engine's internal `mtts_*` API and feeds the telemetry counters **[read]**.
- `make_request` normalises quotes, splits the text into whitespace units and builds a prompt from the language,
  the voice's units and the text **[read]**.
- `split_sentences` implements the sentence mode; `stream_sentences` runs one request per sentence with the same
  seed and appends the parts **[read]**.
- `synthesize_request` is the core: `gen.generate(prompt, voice, draws)` returns latent frames, then
  `dec.latent_in(...)` and `dec.decode_frames(...)` turn frames into samples. It records `prefill_ms`,
  generation and `decode_ms` separately **[read]**. Those stats exist on the internal `mtts_result`
  (`mtts_result_stats`, `mtts_result_ttfa_split`) but are **not** exposed through `neutts.h` **[read]**. Task 04
  must either time from outside or build a bench against the internal header.
- The engine keeps threads warm between requests (`keep_warm`, `spin_from_now`) **[read]**. First-request and
  steady-state timings will differ; benchmarks must report both.

### 3. Text front-end (`src/runtime/text/`)

Per-language folders (`english`, `french`, `german`, `spanish`, `portuguese`, `italian`, `korean`, `chinese`,
`japanese`) hold normalisers for numbers, dates, time, money, ranges, telephone numbers, units and abbreviations
**[read]**. French has its own (`french/normalise.cpp` and `french/resources/*`). ICU 78.3 is built trimmed
(0.8 MB of data instead of 33 MB) and compiled into the library **[read]**. Japanese needs a 107 MB dictionary
and Open JTalk; BloodTTS builds with `-DNEUTTS_JAPANESE=OFF`.

`fr` is the only French tag; there is no `fr-CA` variant, where English has `en` and `en-GB` **[read]**. How
Canadian French numbers, dates and currency read is unknown until it is heard. Task 03 should check it.

### 4. Model (`src/runtime/models/minitts/`)

- **Backbone** (`minitts.cpp`, 2,896 lines; `neutts-backbone-q8_0.gguf`, 54 MB). Default hyper-parameters in
  `minitts.h`: 512-wide transformer, 9 layers, 8 heads, FFN 2,048, token vocabulary 4,000, plus a 4-deep head
  with a 128-dimension latent `z` **[read]**. `Settings` has `steps = 8` and `temp = 0.4` **[read]**, which reads
  as a few-step sampler producing continuous latents per frame rather than discrete codec tokens **[inferred]**.
- **Frames.** `F = 0.08` and `max_frames_cap = 375` **[read]**; 375 × 0.08 s = 30 s, which matches the API's 30 s
  limit, so a frame is 80 ms (12.5 per second) **[inferred]**.
- **Word timings.** Event ids `START0`, `END0`, `DUR0`, `DUR_MAX = 100` and `RES = 0.02` sit beside a
  `timestamps` hyper-parameter **[read]**. The model itself emits word start/end/duration events at 20 ms
  resolution; timings are generated, not aligned afterwards **[inferred]**.
- **Decoder** (`minidec.cpp`, 930 lines; `neutts-decoder-q8_0.gguf`, 24.5 MB). Stateful and chunked
  (`decode`, `decode_frames`, `decode_more` with a `State` carrying history and tails), which is what makes
  streaming possible **[read]**.
- **Voice encoder** (`voice_encoder.cpp`, `voice_make.cpp`; optional 49 MB GGUF). Only for cloning **[read]**.

### 5. Runtime and ggml

"neurun" (`src/runtime/src/`) loads GGUF, holds the BPE and unigram tokenizers and the matmul kernels
**[read]**. ggml is a submodule at `d9fe7bff…`, unchanged, with Neuphonic's overrides laid on top at build time
(`cmake/ggml.cmake`); only its CPU backend is compiled **[read]**. On x86 the engine **requires AVX2, FMA and
F16C** **[read]**. On Apple chips it can also use Core ML models on the Neural Engine; those are separate gated
files and are out of scope for the sprint's CPU baseline.

## Files at run time

| File | Size | From | Needed for |
| --- | --- | --- | --- |
| `neutts-backbone-q8_0.gguf` | 54.1 MB | gated Hugging Face repo | always |
| `neutts-decoder-q8_0.gguf` | 24.5 MB | gated Hugging Face repo | always |
| `neutts-voice-encoder-q8_0.gguf` | 49.2 MB | gated Hugging Face repo | cloning only |
| `neutts-data/` | built by CMake | the neutts source | always (`options.data_dir`) |
| `<voice>.mtv` + transcript | 57–80 KB | `neutts/voices/` in git, or cloned | always |

Sizes are from the model page and the checkout. Model hashes are not pinned yet: see
[`pins/pins.lock.json`](../pins/pins.lock.json).

## What this means for the next tasks

1. **Task 02 (Blood bindings).** Bind `neutts.h` as it is: about a dozen functions, three opaque handles, three
   callbacks. Keep upstream unmodified and link it, so no "modified file" notices are owed. The data shape is
   fixed by [`probe/words_probe.c`](../probe/words_probe.c) and [`fixtures/stub/`](../fixtures/stub/).
2. **Task 03 (bilingual film).** Narrate once per language, store WAV + words JSON, and let the film read those.
   Bloodshot pins Blood `0.0.23` while the bindings target `0.0.28`. Treat the two as separate programs joined by
   files until someone proves one toolchain builds both.
3. **Task 04 (benchmarks).** Report first-audio and real-time factor per thread count, cold and warm, English and
   French. The `neutts` tool prints total time, RTF and first audio; finer splits need the internal stats.
4. **Task 05 (native port).** The plausible hot spots are the backbone's sampling steps and the decoder. Do not
   pick one before task 04 has numbers.
