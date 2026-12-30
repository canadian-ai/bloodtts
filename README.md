# BloodTTS

Local bilingual narration and captions for CAI Motion: script in, English and French speech with word timings
out, on the CPU you already have. The speech engine is Neuphonic's NeuTTS Mini 1, linked unmodified and
attributed; the bindings are written in Blood; the film is compiled by Bloodshot.

> **Status: internal feasibility sprint.** No public release. Nothing here is a product yet.
> Agent Base project `ms783dzt3xfzdynbw74swa1rx98n2wt3`.

## Where things stand

| Task | State |
| --- | --- |
| 01 · Reproduce NeuTTS and audit redistribution | **Done except the spoken run.** Upstream builds from the pinned commit and the word-timing probe links against it. Speaking needs the gated weights, which were not available; stub fixtures stand in. |
| 02 · Blood bindings and streaming | not started |
| 03 · Bilingual Bloodshot film | not started |
| 04 · Benchmarks and feasibility decision | not started |
| 05–07 | wait on the sprint decision |

## Task 01 results

- [docs/01-architecture.md](docs/01-architecture.md): `neutts.h` traced to audio, and what it means for the bindings.
- [docs/01-licensing-audit.md](docs/01-licensing-audit.md): code, models, voices, notices, gated download, output terms, the US$1M review trigger, and seven unresolved questions.
- [docs/01-setup-and-timings.md](docs/01-setup-and-timings.md): the machine, the build, what ran and what did not.
- [pins/pins.lock.json](pins/pins.lock.json): Blood, Bloodshot (and its own compiler), NeuTTS, ggml, ICU, the model revision and the voices, each pinned separately.
- [evidence/01/](evidence/01/): the raw record the documents quote.

## Finish task 01 on the laptop (about ten minutes)

You need CMake 3.20+, Clang 16+ (or Apple clang, or GCC 11+), `git`, `jq`, and on Intel/AMD a CPU with AVX2.

```sh
# 1. Once, with your own Hugging Face account: accept the terms at
#    https://huggingface.co/neuphonic/neutts-mini-1 and run `hf auth login`.

# 2. Build upstream at the pinned commit (also records the machine). Exits 3: no weights yet.
scripts/repro-upstream.sh

# 3. Download the weights OUTSIDE this repository with upstream's own script.
../bloodtts-work/neutts/runtime/scripts/get_models.sh --cpu-only ~/neutts-models

# 4. Pin their hashes (hashes only), then speak English and French and record timings and samples.
scripts/pin-model-checksums.sh ~/neutts-models
scripts/repro-upstream.sh --models ~/neutts-models

# 5. Check, then commit pins/ and evidence/01/.
scripts/check.sh
```

Step 4 writes `evidence/01/timings.txt` (real-time factor and first audio per thread count),
`sample-en.wav`, `sample-fr.wav`, `words-en.json` and `words-fr.json`.

## Rules

1. **No weights, voices or tokens in this repository, ever.** `scripts/check-no-gated-assets.sh` refuses them.
2. **Upstream is built unmodified.** The build script stops if the NeuTTS checkout has local changes.
3. **Telemetry is compiled out** (`-DNEUTTS_TELEMETRY_DEFAULT=-1`) and switched off at run time.
4. **Stubs are labelled.** `fixtures/stub/` is tones with rule-based timings; `"stub": true` must never reach a release.
5. **Commercial use depends on revenue.** NeuTTS's licence covers commercial use only under US$1M annual revenue,
   counted company-wide. See the audit before shipping anything.

## Layout

```
pins/        what is pinned, and to which commit or hash
scripts/     repro-upstream.sh, pin-model-checksums.sh, check.sh, the guard, the stub maker, the contract checker
probe/       words_probe.c: the upstream C API, streamed, as caption-ready JSON
fixtures/    stub narration in the contract's shape
docs/        task write-ups
evidence/    raw records per task
```

## Licence

BloodTTS's own code is © Canadian AI Solutions Inc., all rights reserved, until a licence is chosen for release.
Third-party terms: [NOTICE.md](NOTICE.md).

Canadian AI Solutions Inc. is a private company and is not associated with the Government of Canada.
