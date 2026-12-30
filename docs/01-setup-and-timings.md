# 01 · Setup, build and timings

Task: BloodTTS 01 (`m17bygne0bymwwfckp6hgp3sxd8n3sv9`). Everything below is copied from
[`evidence/01/`](../evidence/01/), which `scripts/repro-upstream.sh` wrote on 2026-12-30.

## What ran and what did not

| Step | Result |
| --- | --- |
| Pin Blood, Bloodshot (and its compiler), NeuTTS, ggml, ICU, model revision, voices | **Done**: [`pins/pins.lock.json`](../pins/pins.lock.json) |
| Check out NeuTTS and ggml at the pins, unmodified | **Done**: hashes in `upstream-hashes.txt` |
| Build upstream's C library and its `neutts` example | **Done**: `neutts 2.1.0`, 662 build steps |
| Build BloodTTS's word-timing probe against `libneutts` | **Done**: compiles, links and runs (`--info`); its WAV and words pair passes the contract with the stand-in engine |
| Speak English and French; record timings and a sample WAV | **Not done: blocked.** No authorised weights. |
| Pin model checksums | **Not done: blocked** for the same reason. |

**Two things differ from the brief and must not be read as done:**

1. **This was not the laptop.** The run was on a 2-core cloud VM (below), because the agent session had no way
   to run commands on the laptop. The build recipe is the same; every number here describes the VM.
2. **No audio was synthesised.** NeuTTS Mini 1 is gated: the weights download only for a Hugging Face account
   that accepted Neuphonic's terms, and `huggingface.co` was not reachable from the VM. Nobody's token was used
   or requested. Per the brief, the gap is reported and [`fixtures/stub/`](../fixtures/stub/) stands in.

There are therefore **no speed measurements of any kind** in this task. The stub WAVs are tones, not speech.

## The machine (`environment.txt`)

| | |
| --- | --- |
| Kind | cloud VM (virtualised), not a laptop |
| OS | Ubuntu 24.04.5 LTS, Linux 6.18 x86-64 |
| CPU | Intel Xeon @ 2.30 GHz, 2 logical cores |
| Memory | 7.8 GB |
| CPU flags that matter | `avx avx2 fma f16c bmi2 sse4_2 avx_vnni` and AVX-512 (`f bw cd dq vl ifma vbmi vbmi2 vnni bf16 fp16 bitalg vpopcntdq`) |
| Compiler | Ubuntu clang 18.1.3 (C and C++), CMake 3.28.3, Ninja |

NeuTTS needs AVX2, FMA and F16C on Intel and AMD. This CPU has all three.

## The build (`build-result.txt`)

Command, as the script runs it:

```sh
cmake -S neutts/runtime -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
      -DNEUTTS_TELEMETRY_DEFAULT=-1 -DNEUTTS_JAPANESE=OFF
cmake --build build -j 2
```

| | |
| --- | --- |
| Configure | about 1.9 to 3.2 s over four cold runs (fetches ICU 78.3's sources, hash-checked by upstream) |
| Compile, cold, `-j 2` | about 166 to 217 s over four cold runs, 662 steps (trimmed ICU, ggml, the runtime, the tool). The slowest ran while other builds were using the machine. |
| Output | `neutts` 11.6 MB (static), `libneutts.a` 0.9 MB plus the ggml and ICU archives, `neutts-data/` 8 files, 14 MB |
| Threads at run time | not exercised (no weights) |

The exact figures of the last run are in `build-result.txt`.

### Findings from the build

- **The Linux binary is tuned to the build machine.** ggml's `GGML_NATIVE` is on by default outside Apple, so 17
  build rules compile with `-march=native`. On this VM that means AVX-512 code. A binary built this way may crash
  with an illegal instruction on an older CPU, and its speed says nothing about another CPU. For anything shipped
  (task 06) build with `-DGGML_NATIVE=OFF`; for benchmarks (task 04) record which was used.
- **One compiler warning, repeated about 17,500 times:** clang 18 reports
  `invalid feature combination: +avx10.1-256; will be promoted to avx10.1-512`. It comes from `-march=native` on
  this CPU and is noise, not a defect. The other four distinct warning lines occur eight times in total.
- **Telemetry is off in this build.** `neutts_telemetry_enabled()` returns `0` (the probe prints it). The
  endpoint's URL text is still present in the binary, because upstream compiles the string in either way; the
  flag is what stops reporting. Upstream's own header also says the C library never sends by itself.
- **The build needs the network once**, for ICU's sources (GitHub) and, without the submodule, ggml. Both are
  hash-checked by upstream's CMake files.

## The spoken run, when weights are present

`scripts/repro-upstream.sh --models <folder>` will, for each thread count (1, half the cores, all cores):

- speak one English and one French line (three short sentences each, seed 1), plain and streamed, with upstream's
  own `neutts` tool, and save its report line: seconds of audio, wall time, **real-time factor**, and for
  streams the **time to first audio**;
- run the probe once per language and write `en.wav` with `en.words.json`, and `fr.wav` with `fr.words.json`: each
  pair from the same call, so the audio and its word timings cannot disagree;
- check both pairs with `scripts/validate-words.py --release`, and stop with an error if either fails.

The script refuses weights that have no trusted checksum (a pin, or upstream's `SHA256SUMS` beside them), and it
stops if the probe does not build or run.

Voices: `arthur` for English and `camille` for French, from upstream's tree at the pinned commit, hashes checked
before use. See the audit for why these two are sprint defaults only.

The lines are the first three captions of the launch-film storyboard, so task 03 can reuse the audio:

- en: "Every industry has problems worth solving. You know the industry. We build the software."
- fr: "Chaque industrie a des problèmes qui méritent d'être résolus. Vous connaissez l'industrie. Nous
  construisons le logiciel."

## Cost

US$0. Existing compute only; nothing was provisioned and no paid API was called.
