# 04 · Benchmarks and the decision

Task `m176abgcjm8hc1m6vdqnmsrqmn8n2fmq`.

## Decision

**Go: use BloodTTS with NeuTTS Mini 1 for narrated films. Stop: no native port (task 05).**

On the laptop that makes the films it speaks about nine times faster than real time, starts within 60 ms once warm,
and its captions stay within 65 ms of the voice. Every measure a machine can take is far inside the bar. One is not
a machine's to take: **nobody has listened yet**, so "go" holds for speed, memory and sync, and waits on a person for
how it sounds (see [What is still open](#what-is-still-open)).

| Measure | Bar to go | Measured, 4 threads (the default) | |
| --- | --- | --- | --- |
| Warm real-time factor, p50 | under 0.5 | 0.121 English, 0.109 French | go |
| Warm first audio, p95 | under 500 ms | 44 ms English, 58 ms French | go |
| Usable takes, of the two example scripts | 9 in 10 | 20 of 20 in each language, by machine transcript | go, once a person agrees |
| Dates, money and "Montréal" in French | correct or fixable by rewording | all transcribed right; "Canadian AI" needed a respelling | go, once a person agrees |
| Caption sync | no visible lag | worst 65 ms, median 5 to 10 ms, over 64 pauses | go |

## What the harness measures

`benchmarks/run.sh` runs upstream's C API (`benchmarks/bench_c.c`) and `bloodtts bench` on the same text, voice,
seed, thread counts and machine, one model opened once per run:

| Asked for | Measured as |
| --- | --- |
| Cold start | model-open time, and first audio of pass 0 |
| Warm p50 / p95 first audible speech | first audio of passes 1 to N |
| Real-time factor | engine time over audio seconds, p50 and p95 |
| Peak RSS | `getrusage` at exit |
| Binary against weights | bytes of each, in `machine.txt` |
| Error rate | failed passes over passes |
| Caption drift | largest gap between last word end and audio end; chunk offsets checked for gaps and overlaps |
| 10-minute continuity | one narration of about 10 minutes, checked end to end |

Raw passes go to `raw.jsonl`; `summarize.py` writes `results.json` and `results.md`.

## Results with the real model

[`benchmarks/results/real/`](../benchmarks/results/real/). AMD Ryzen 7 4800H laptop, no GPU, 21 passes per
row, 2026-12-30. "C" is upstream's own API called directly, with the same text, voice and seed.

| Language | Threads | Warm first audio p50 / p95 | Warm real-time factor p50 / p95 | C, same row | Peak memory |
| --- | --- | --- | --- | --- | --- |
| English | 1 | 82 / 90 ms | 0.211 / 0.216 | 0.211 / 0.263 | 218 MB |
| English | 4 | 40 / 44 ms | 0.121 / 0.143 | 0.126 / 0.153 | 218 MB |
| English | 8 | 35 / 41 ms | 0.112 / 0.138 | 0.114 / 0.122 | 220 MB |
| French | 1 | 122 / 160 ms | 0.232 / 0.294 | 0.200 / 0.208 | 221 MB |
| French | 4 | 53 / 58 ms | 0.109 / 0.120 | 0.113 / 0.126 | 221 MB |
| French | 8 | 45 / 48 ms | 0.109 / 0.119 | 0.107 / 0.122 | 221 MB |

- **Cold start:** opening the model takes 0.23 to 0.34 s; the first pass then gives audio in 60 to 273 ms (96 and
  111 ms at 4 threads).
- **Cost of BloodTTS over C:** between 4.3% faster and 2.6% slower at 4 and 8 threads, which is noise. The French
  one-thread row is 16.5% slower. It was not repeated, so whether that is real or another program on the laptop is
  unknown.
- **Failed passes:** none in 252.
- **Ten minutes in one go:** 608.9 s of audio in 68.2 s, 55 pieces, 1,804 words. No gaps, overlaps, words out of
  order or clipped samples.
- **Size:** the program is 9.8 MB, the weights 78.5 MB, the engine's data 14 MB.

### Where it fails

- **All 16 threads of this 8-core laptop:** real-time factor over 4, about 40 times slower than at 8, and first audio
  up to 1.6 s. Upstream's own tool does the same. The default (4) avoids it; `--threads` above the real core count
  does not ([`threads-over-cores.jsonl`](../benchmarks/results/real/threads-over-cores.jsonl), 3 passes per row).
- **The build is tuned to this processor** (`-march=native`), so these numbers and this binary belong to this laptop.

### Beside Kokoro

Kokoro 1.0 on ONNX Runtime, 4 threads, the same three short sentences each. First audio is when a caller could start
hearing it ([method and raw rows](../benchmarks/results/real/kokoro/)):

| Language | Engine | First audio p50 | Real-time factor p50 | Peak memory |
| --- | --- | --- | --- | --- |
| English | BloodTTS | 63 ms | 0.169 | 221 MB |
| English | Kokoro | 1,650 ms | 0.651 | 638 MB |
| English | Kokoro, 8-bit | 1,784 ms | 0.703 | 382 MB |
| French | BloodTTS | 73 ms | 0.140 | 219 MB |
| French | Kokoro | 1,779 ms | 0.526 | 639 MB |
| French | Kokoro, 8-bit | 1,857 ms | 0.560 | 398 MB |

Short sentences cost BloodTTS more per second than the text above, because each call has a fixed start-up cost. They
are different models: this is what they cost to run, not how they sound. Kokoro is Apache 2.0, with no limit on commercial
use. In a web page, BloodTTS itself runs at 0.31 and 0.29. [More on both](09-browser.md).

### Caption sync

After every pause of 0.15 s or more, `scripts/check-sync.py` compares the moment the voice starts again with the
start time the engine gave that word, on the finished narrations of both example scripts:

| | Pauses | Median | p95 | Worst |
| --- | --- | --- | --- | --- |
| English | 33 | 10 ms | 50 ms | 65 ms early ("By") |
| French | 31 | 5 ms | 20 ms | 65 ms early ("projet.") |

A film frame at 30 fps is 33 ms. Words inside a phrase have no silence to measure against and are not covered.

### The words

A local Whisper model (large-v3-turbo) wrote down both narrations without seeing the scripts. The English transcript is
the script, word for word (190 words). The French one (204 words) differs only in silent endings that sound the same,
such as "soumission" for "soumissions". Dates, sums of money and "Montréal" came back right. "Canadian AI" did not at
first: French read the letters by their French names, so the script now spells it `{AI|é aï}`, which is captioned "AI".
[Transcripts and word times](../evidence/03/laptop/).

## What is still open

- **Nobody has listened.** The agent that ran this cannot hear. The transcripts above are a machine's
  opinion of the words, not of the voice: accent, rhythm and whether Montréal sounds right to a Quebecer need a
  person. The model has one French tag and no Canadian French voice.
- **Editing time in CAI Motion was not measured.** The brief ties the decision to it, and it needs a person making a film both
  ways. What is known: captions come from the same pass as the voice, with no aligning step.
- **Pocket TTS was not run.** The brief asked for it, so this is a gap, not a result.
- **How BloodTTS sounds next to Kokoro.** Its cost is measured below; its sound is for a person to compare.
- **One machine.** No Mac, no older processor, no GPU.

## Results with the stand-in engine

[`benchmarks/results/stub/`](../benchmarks/results/stub/), from a cloud VM. It times a tone generator, so it says what
the bindings cost (0.35 to 0.53 ms per call over C) and nothing about speech.

## The decision rule

Written before the run, and unchanged since:

| Measure | Go for the sprint's goal | Stop or change backend |
| --- | --- | --- |
| Warm real-time factor at default threads | under 0.5 | over 1.0 |
| Warm p95 first audio | under 500 ms | over 2 s |
| Usable takes: lines needing no re-record, of the two example scripts | 9 in 10 or better | under 7 in 10 |
| French pronunciation of dates, money and "Montréal" | correct or fixable by rewording | wrong and not fixable |
| Caption sync by eye in the preview | no visible lag | lag on most cues |

Between the columns: go, with the weak measure written down as the first thing to fix.

A **native port (task 05)** is worth starting only if (a) the above says go, and (b) a profile shows one stage of
BloodTTS's own code, or one upstream operation, taking a large share of a call. If upstream's library already
meets the bar, porting it buys nothing and costs the "unmodified upstream" position in the licensing audit.

## Run it

```sh
scripts/build.sh --engine real && BLOODTTS_MODELS=~/neutts-models benchmarks/run.sh --threads "1 4 8"
python3 scripts/check-sync.py narration.wav narration.words.json
```
