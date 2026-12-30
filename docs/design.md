# Design

```
bloodtts/                   the Blood package (toolchain 0.0.28)
  src/engine/               the Backend interface: models, voices, jobs, words, capabilities, licence
  src/text/                 sentence splitting and chunking below the engine's limit
  src/streaming/            long-form narration: speak pieces, stitch PCM, place every word
  src/audio/                WAV and raw PCM
  src/captions/             words JSON, SRT, Bloodshot cue source
  src/voices/               voice lookup (.mtv + transcript)
  src/cli/                  the bloodtts program
  backends/neutts/          the NeuTTS backend: a Blood layer over a small C adapter
stub/                       a stand-in for libneutts (tones), for work without weights
probe/                      the upstream C API on its own, as a baseline
benchmarks/                 upstream C against BloodTTS, and the continuity test
npm/                        launcher: setup, localhost endpoint, MCP server
tests/  fixtures/  examples/  scripts/  pins/  evidence/  docs/
```

## The backend interface

`bloodtts.engine.Backend` is a Blood `service`. Everything above it calls only this:

| Operation | Purpose |
| --- | --- |
| `info()` | name, version, licence, commercial note, stand-in flag, sample rate, per-call limit, streaming / word timings / cancellation, what it runs on |
| `open`, `close` | a model |
| `supports` | a language |
| `voice_open`, `voice_close` | a voice |
| `start` | begin speaking on the backend's own thread |
| `read` | the next samples; waits; 0 at the end |
| `cancel` | stop at the next piece of audio |
| `finish` | wait, return words and timings, free the job |

Handles are plain numbers. A backend refuses a wrong one instead of trusting it.

**To add a backend** (Kokoro, Pocket TTS): write `backends/<name>/`, declare `pub layer Live: bloodtts.engine.Backend`,
and provide it in `src/cli/main.blood`. A backend without word timings sets `word_timings: false`; captions then need
an aligner, which BloodTTS does not have.

## Why a C adapter

`neutts.h` delivers audio and words through callbacks and returns pointers with ordering rules. The adapter
(`backends/neutts/adapter/`) turns that into calls with numbers and buffers:

- **Memory:** the adapter owns every C object. Blood holds 64-bit handles with a generation count; a closed or
  made-up handle is refused.
- **Callback lifetime:** callbacks never enter Blood. The adapter's own callback copies samples into the job.
- **Thread safety:** upstream allows one call per model at a time. Each model has a lock; jobs queue behind it.
- **Lifetimes:** a job keeps its model and voice alive. Closing either mid-job is safe.
- **Cancellation:** a flag checked at each piece of audio. A closed pipe or a dropped HTTP caller sets it.
- **Model reuse:** open once, speak many times (`bloodtts bench`, the endpoint, the MCP server).

## One pass

`speak` and `render` write the WAV, the words JSON, the SRT and the Bloodshot cues from the same calls. Each piece
of the script is one engine call; its samples are appended and its words are shifted by the exact sample offset.
There is no second synthesis and no aligner, so audio and captions cannot disagree.

A piece the engine refuses or cuts short at its 30 s limit is split in two and spoken again.

## Not built yet

- **A narration cache** keyed by text, voice, seed and engine version, so a film re-render skips unchanged lines.
- **A second real backend.** The interface is ready; none is wired.
- **Other platforms.** The adapter uses POSIX threads.
