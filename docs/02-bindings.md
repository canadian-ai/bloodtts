# 02 · Blood bindings and streaming

Task `m17bdhhd0jtz11azg9tdcx8c9s8n2rfx`. Design: [design.md](design.md).

## What exists

- `bloodtts speak` and `bloodtts render`: WAV, words JSON, SRT and Bloodshot cues from one pass, English and
  French, stock voices `arthur` and `camille`. Also `check`, `info`, `bench`, and `--stream` (PCM to a pipe).
- The program links **Neuphonic's library, unmodified**: `scripts/build.sh --engine real` produced a 9.9 MB
  binary that reports `NeuTTS Mini 1 (Neuphonic), 2.1.0`.
- No Python at run time. The binary links libc, libm and libstdc++ only.

## What was tested, and with which engine

| Check | Stand-in engine | Neuphonic's library |
| --- | --- | --- |
| C adapter: 125 checks, under AddressSanitizer and UBSan | pass | not run (no weights) |
| Blood unit tests (17): splitting, WAV, captions, cue source | pass | pass |
| End to end (50 cases) | pass | 14 pass, the 36 that speak skipped |
| Missing models, missing voice, missing transcript | pass | pass (missing models) |
| Malformed input: not UTF-8, empty, blank, zero byte, bad language, bad options | pass | not run |
| Repeated calls: 20 on one model, same seed, same sample count, no leak | pass | not run |
| Two jobs on one model queue and both finish | pass | not run |
| Cancel mid-stream; closing model and voice mid-job; stale handles | pass | not run |
| Same seed gives byte-identical WAV | pass | not run |
| Offline (network namespace removed) | pass | not run |
| Sentence over the limit is split, not cut | pass | not run |

**Nothing here has spoken a word.** The stand-in makes tones. Every behaviour above that depends on the real
model (its error texts, where it refuses long text, how it responds to cancel) is unverified until
`BLOODTTS_MODELS=<folder> scripts/build.sh --engine real` runs on a machine with weights.

## Overhead against native C

Target: under 5%. Measured with the stand-in, where a call costs about 1.5 ms, BloodTTS adds **0.35 to 0.53 ms
per call** (0.05 to 0.06 ms per second of audio): reading samples through the adapter, copying them, and building
the word list. See [`benchmarks/results/stub/results.md`](../benchmarks/results/stub/results.md).

The percentage against a real model is **not measured**. The added work does not depend on the model, so if a
real 7-second call takes hundreds of milliseconds the same half millisecond would be far under 5%, but that is arithmetic,
not a result. `benchmarks/run.sh` measures it.

## Reproduce

```sh
scripts/build.sh                       # stand-in engine: adapter test, build, unit tests, end to end
scripts/repro-upstream.sh              # builds Neuphonic's library
scripts/build.sh --engine real         # links it; speaking cases need BLOODTTS_MODELS
```
