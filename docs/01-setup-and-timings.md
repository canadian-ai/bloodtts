# 01 · Setup, build and timings

Task: BloodTTS 01 (`m17bygne0bymwwfckp6hgp3sxd8n3sv9`). Everything below is copied from
[`evidence/01/`](../evidence/01/), which `scripts/repro-upstream.sh` wrote on 2026-12-30. Two machines ran it: a
cloud VM first, without weights, then the laptop, with them.

## On the laptop, with the real model

Evidence: [`evidence/01/laptop/`](../evidence/01/laptop/). The founder accepted Neuphonic's terms and downloaded the
weights; they stay outside the repository. Their SHA-256s match upstream's `SHA256SUMS` and are now pinned.

| | |
| --- | --- |
| Machine | AMD Ryzen 7 4800H (8 cores, 16 threads), 7.4 GB of RAM available. No GPU used. |
| Compiler | Clang 23.1.8. **GCC 9.4 is too old** to build NeuTTS. |
| Cold build | configure 4.9 s, compile 124 s at `-j 16`, 662 steps |
| Speech made | one English and one French line; both WAVs and their word timings pass the release contract |

Upstream's own tool, one pass per row (real-time factor: seconds of work per second of speech):

| Threads | English | French | First audio, English / French |
| --- | --- | --- | --- |
| 1 | 0.250 | 0.261 | 189 / 347 ms |
| 8 | 0.099 | 0.091 | 62 / 92 ms |
| 16 | **7.756** | **7.895** | 4,573 / 8,752 ms |

**Never use every logical thread.** At 16 threads on 8 cores, speech took about 80 times longer than at 8. BloodTTS
shows the same cliff ([`threads-over-cores.jsonl`](../benchmarks/results/real/threads-over-cores.jsonl)): 0.10 at 8
and 10 threads, 0.15 to 0.26 at 12 and 14, over 4 at 16. The likely cause is ggml's threads spinning while they wait
for each other with no core left over for anything else; that was not proven. Leave `--threads` alone: the engine
picks 4.

The rest of this page is the first run, on the VM.

## What ran and what did not

| Step | Result |
| --- | --- |
| Pin Blood, Bloodshot (and its compiler), NeuTTS, ggml, ICU, model revision, voices | **Done**: [`pins/pins.lock.json`](../pins/pins.lock.json) |
| Check out NeuTTS and ggml at the pins, unmodified | **Done**: hashes in `upstream-hashes.txt` |
| Build upstream's C library and its `neutts` example | **Done**: `neutts 2.1.0`, 662 build steps |
| Build BloodTTS's word-timing probe against `libneutts` | **Done**: compiles, links and runs (`--info`); its WAV and words pair passes the contract with the stand-in engine |
| Speak English and French; record timings and a sample WAV | Blocked on the VM (no authorised weights). **Done on the laptop**, above. |
| Pin model checksums | Blocked on the VM. **Done on the laptop.** |

**About the VM run only:**

1. **This was not the laptop.** The run was on a 2-core cloud VM (below), because the agent session had no way
   to run commands on the laptop. The build recipe is the same; every number here describes the VM.
2. **No audio was synthesised.** NeuTTS Mini 1 is gated: the weights download only for a Hugging Face account
   that accepted Neuphonic's terms, and `huggingface.co` was not reachable from the VM. Nobody's token was used
   or requested. Per the brief, the gap is reported and [`fixtures/stub/`](../fixtures/stub/) stands in.

The VM therefore gave **no speed measurements**. The stub WAVs are tones, not speech.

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
