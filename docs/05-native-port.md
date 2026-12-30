# 05 · Profile and port one bottleneck

Task `m17fkm2qfmx5y6daxc1fg513m18n2h83`.

## Status: not needed

The brief says to begin only after task 04 identifies a worthwhile bottleneck. It did not find one: on the laptop,
Neuphonic's library makes speech about nine times faster than real time and BloodTTS adds nothing measurable on top
([04-benchmarks.md](04-benchmarks.md)). The bar was twice as fast. Porting a stage would save about a second on a
one-minute film and would end "built unmodified". No code was written for this task.

Reopen it if a slower machine that matters misses the bar. The notes below are for that day.

## What is known

- BloodTTS's own stages (splitting, stitching, WAV, captions) cost well under a millisecond per call with the
  stand-in engine. They are not candidates.
- The plausible hot spots are inside Neuphonic's library: the backbone's sampling steps and the decoder
  ([01-architecture.md](01-architecture.md)). Upstream already ships hand-tuned kernels for them.
- Upstream's internal API exposes a per-call split (prefill, generation, decode) that `neutts.h` does not. A
  profile should start there.

## When there are numbers

1. Build upstream with `-DCMAKE_BUILD_TYPE=RelWithDebInfo` and `-DGGML_NATIVE=OFF`, and profile `bench_c` with
   `perf record` (Linux) or Instruments (macOS) on both example scripts.
2. Pick the single largest stage. If it is upstream code, read the audit first: a changed or ported file needs a
   prominent change notice, becomes a Derivative Work under the NeuTTS Open License, and ends "built unmodified".
3. Write one Blood implementation of that stage behind a build switch, with the upstream path as the fallback.
4. Test parity: identical word timings, sample-level difference within a stated bound, same memory or less.
5. Keep it only if the gain reproduces on a second machine. Otherwise delete it and record why.

Text processing is the lowest-risk candidate if it shows up at all: it is self-contained and its output is
testable byte for byte with `neutts_normalise`.
