# 04 · Benchmarks and the decision

Task `m176abgcjm8hc1m6vdqnmsrqmn8n2fmq`.

## Decision

**None yet.** A go or stop on a native port needs real numbers, and no speech model has run. What exists is the
harness, a run of it against the stand-in engine, and the rule the decision will follow.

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

## Results so far: stand-in engine only

[`benchmarks/results/stub/`](../benchmarks/results/stub/). 2-core virtualised Xeon 2.30 GHz, 21 passes per row.

- BloodTTS adds 0.35 to 0.53 ms per call over C (0.05 to 0.06 ms per second of audio).
- Peak memory: 6.6 to 7.4 MB for BloodTTS against 3.3 to 3.8 MB for C. BloodTTS holds the stitched audio as
  32-bit samples as well as the job's copy.
- Zero failed passes in 168.
- Continuity: 10.2 minutes of audio, 45 pieces, 1,377 words, no gaps or overlaps, no word out of order or past the
  end, contract passes.

**These figures time a tone generator.** They show the harness works and what the bindings cost. They say
nothing about NeuTTS's speed, memory or quality, and no speed claim should be made from them.

## Gaps

- **NeuTTS Mini 1:** not run. Gated weights.
- **Kokoro and Pocket TTS:** not run. Both need model downloads the agent's network did not allow, and neither has
  a backend here. To add one: write the backend ([design.md](design.md)) or time its own CLI on the same two
  texts and add rows tagged with its name to `raw.jsonl`. Neither reports word timings through an API like
  NeuTTS's, so a caption-drift row would need an aligner.
- **Laptop:** all numbers are from a cloud VM.
- **Usable takes and editing time:** need a person listening. Not measured.

## The decision rule (proposed)

Run on the laptop that will make films, with real weights, both languages:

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
scripts/build.sh --engine real && BLOODTTS_MODELS=~/neutts-models benchmarks/run.sh
```
