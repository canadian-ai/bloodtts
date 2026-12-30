# 06 · CLI, npm launcher, localhost endpoint and MCP

Task `m179wycmg24kh7tar5v6jzw65s8n2e39`. **Staged, not published.** The brief makes this task conditional on a
positive decision in task 04, which is now "go" ([04-benchmarks.md](04-benchmarks.md)). Publishing still waits for the founder.
`npm/package.json` is `"private": true`, so `npm publish` refuses it.

## What is staged

| Piece | Where | What it does |
| --- | --- | --- |
| Native program | `dist/bloodtts` (from `scripts/build.sh`) | `speak`, `render`, `pipe`, `check`, `info`, `bench`, `version` |
| npm launcher | `npm/` | finds the native program for the platform, remembers the model folders, passes everything else through |
| `bloodtts setup` | launcher | explicit model setup: explains the licence steps, checks the folder, saves three paths |
| `bloodtts serve` | launcher | a speech endpoint on `127.0.0.1` |
| `bloodtts mcp` | launcher | an MCP server on stdio with two tools, `speak` and `info` |
| Web page | `dist/web/` (from `scripts/build-web.sh`) | runs in the visitor's browser: [09-browser.md](09-browser.md) |
| Pipecat service | `integrations/pipecat/` | a voice for Pipecat agents: [09-browser.md](09-browser.md#pipecat) |
| `bloodtts uninstall` | launcher | removes the saved setup; says the model files were left alone |

The launcher has **no dependencies**. Packed it is 221 KB with the stand-in build inside (460 KB unpacked). With
Neuphonic's library linked the program is about 9.9 MB on Linux x86-64.

## Model setup is the user's

BloodTTS ships no weights and no downloader, and reads no token. `setup` tells the user to accept Neuphonic's
terms with their own Hugging Face account, download with Neuphonic's script, and point `setup` at the folder. If
upstream's `SHA256SUMS` is beside the files, they must match it; if it is not, `setup` says the files were not
checked. Whether CAI may host the weights for users is question U4 in the licensing audit.

## The endpoint

`bloodtts serve [--port 4477]`, bound to `127.0.0.1`.

| Request | Answer |
| --- | --- |
| `GET /healthz` | `{"ok":true}` |
| `GET /v1/info` | the engine, its limits, its licence |
| `POST /v1/speech` with `{"text", "lang"?, "voice"?, "seed"?}` | words, SRT, licence fields, and paths to the audio and captions |
| `GET /v1/speech/<id>/audio.wav`, `captions.srt`, `words.json` | the files of one of the last 16 results |
| `DELETE /v1/speech/<id>` | cancels it |

Bounds and refusals: text up to 20,000 bytes (413); one synthesis at a time with four waiting (429); ten minutes
per request (504); JSON only (415, 400); a caller that disconnects cancels its synthesis; requests with an
`Origin` header or a `Host` other than localhost are refused (403), so a web page cannot use it.

## MCP

`bloodtts mcp` speaks JSON-RPC 2.0 over stdio, one message per line: `initialize`, `ping`, `tools/list`,
`tools/call`, and `notifications/cancelled`, which stops the synthesis. `speak` takes `text`, an absolute
`out_dir`, and optional `lang`, `voice`, `seed`; it writes the four narration files and returns their paths, the
duration, the word count, the licence note and the stand-in flag. Same bounds as the endpoint.

```json
{ "mcpServers": { "bloodtts": { "command": "bloodtts", "args": ["mcp"] } } }
```

## Supported API subset

Of `neutts.h`: model open and close, language support, voice open and close, streamed synthesis with word timings
and source ranges, cancellation by callback. **Not exposed:** voice cloning (`neutts_voice_create`), the Neural
Engine, `neutts_normalise`, `en-GB`, Japanese (built off), telemetry (compiled out).

## What is ours and what is upstream's

| Component | Whose | Licence |
| --- | --- | --- |
| CLI, backend interface, splitting, stitching, captions, adapter, launcher, endpoint, MCP | BloodTTS | MIT |
| `libneutts` with ggml and trimmed ICU, linked into the program | Neuphonic and others | NeuTTS Open License v1.1; MIT; Unicode v3 |
| Model files (54 MB backbone, 24.5 MB decoder; 49 MB voice encoder unused) | Neuphonic | NeuTTS Open License v1.1, gated |
| Voices | Neuphonic's encodings of FLEURS, VCTK, Common Voice | CC BY 4.0, CC BY-SA 4.0 transcripts, CC0 |

A binary with `libneutts` inside must ship with Neuphonic's `LICENSE` and notices. The staged pack does not carry
them yet, because the staged binary is the stand-in build. Add them before any real build is packed.

## Smoke tests

`tests/npm-smoke.sh`: 36 checks, all passing with the stand-in engine. Fresh install of the pack into an empty
folder with npm offline; `setup` refusals and success; `speak`; an offline repeat that is byte-identical; every
endpoint status above including a caller who leaves; MCP tools, errors and a cancelled call; `uninstall`; `npm
uninstall`. Sample outputs: [`evidence/03/`](../evidence/03/).

Not tested: macOS, the real engine, other platforms, installing from a registry.
