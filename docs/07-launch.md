# 07 · Launch drafts and how adoption is measured

Task `m1795qpnaq5dbydtz8zr6p4ahs8n3a42`. **Drafts only. Nothing here is published, and nothing here may be until
the blanks are filled with real measurements.** Depends on tasks 03, 04 and 06, none of which has real-engine
results yet.

## What Blood Browser's launch does that we should copy

From Context.dev's post (https://www.context.dev/blog/introducing-blood-browser), structure only:

1. Opens with a small concrete problem, not a product claim.
2. One command to try it, then a demo whose result the reader can check themselves.
3. Benchmarks after the hands-on part, with the machine, the method, the comparison target and a link to raw
   results. It admits where a test can't be reproduced.
4. A section on when the incumbent is the better choice, and plain warnings about what is unfinished.
5. The paid product last, as the managed version of what the reader just did.
6. No star counts or adoption figures.

## What we can honestly say today

Yes: the build is reproducible from pins; captions come from the engine's own word timings with no aligner;
audio and captions come from one pass; it runs offline; MIT for our code; telemetry compiled out.

Not yet: any speed, memory or quality figure for speech; "one command"; that it works on a laptop; that French
sounds right; a Bloodshot film. Each needs a measurement that does not exist.

Never: that BloodTTS is a speech model (it is NeuTTS Mini 1 inside), or that it is free for any company (Neuphonic's
licence stops at US$1M annual revenue).

## Draft README opening (for the public repo, once true)

> **A script in, narration and captions out. On your laptop.**
> BloodTTS reads a script in English or French and writes the audio, word-level timings and subtitles in one
> pass, with no cloud service and no second model to line the captions up. It is written in Blood and speaks
> with Neuphonic's NeuTTS Mini 1.

Then: the one command; the two example films; the benchmark table with machine and method; "when not to use
it"; licences and credits; CAI Voice.

## Draft post outline

1. **The problem.** A captioned explainer in two languages means a voice service, an aligner and an afternoon of
   nudging subtitles. Show one caption arriving late.
2. **Try it.** `[the one command]`, then the French example. The reader hears it and sees the words light up.
3. **How it works.** Script, pieces, engine, stitched audio, words with byte ranges, cues. One diagram.
4. **Numbers.** `[machine]`, `[real-time factor]`, `[first audio]`, `[memory]`, against upstream's C on the same
   inputs, with the scripts and raw results linked. Kokoro and Pocket TTS only if actually run.
5. **When to use something else.** Voice cloning, languages beyond the nine, companies over the licence's
   revenue limit, Windows, anything needing a guarantee: it is early and built on a pre-alpha language.
6. **Credits.** Neuphonic (model, licence), Anomaly (Blood, Bloodshot), the voice datasets.
7. **CAI Voice.** Below.

## Screen recording: shot list (about 45 seconds)

| Time | Shot |
| --- | --- |
| 0 to 5 s | Terminal. The script file, six lines of French, on screen. |
| 5 to 12 s | Run the one command. The summary line appears: seconds of audio, words, time taken. Real numbers. |
| 12 to 30 s | The film plays with sound: captions in sync, the active word lit. |
| 30 to 38 s | Same command with `--lang en`. Cut to the English film. |
| 38 to 45 s | Machine spec on screen, the repo address, "runs offline". |

Record on the machine named in the benchmarks, with the network off, in one take.

## Path to CAI Voice

Local BloodTTS is one voice, one machine, one film at a time. The managed version is the same script-in,
narration-out contract for batches: many scripts, both languages, a consented brand voice, review of takes, and
delivery into CAI Reels. The bridge is a single request to a hosted endpoint that takes the same JSON the local
endpoint takes. That product does not exist yet; the post should say "we are building" and collect interest, not
promise a date or a price.

It also depends on licensing questions U1 to U4 in the audit: a hosted service is commercial use, and whose
revenue counts is unresolved.

## Funnel and how it is measured

| Stage | Definition | How we count it | Privacy |
| --- | --- | --- | --- |
| Trial | someone runs it once | unique clones and release downloads from GitHub's own traffic page; npm weekly downloads | no code of ours runs; aggregate counts only |
| Successful render | a narration finished | **not counted remotely.** The program sends nothing. Proxy: issues and discussions that include an output | none collected |
| Repeat use | used again a week or more later | opt-in only: a proposed `bloodtts feedback` command (not built) that prints a short anonymous summary the user chooses to paste into an issue | the user sees and sends it themselves |
| Qualified inquiry | a company asks about batches or a brand voice | messages to a CAI Voice contact form or address, tagged by source | ordinary business contact data, CAI's privacy policy |

No analytics in the binary, the launcher, the endpoint or the MCP server, and none added later without an opt-in
that is off by default. This matches telemetry being compiled out of the engine. It means the middle of the
funnel is estimated, and we should say so.

Targets are deliberately left blank until there is a baseline: a first month's numbers are the baseline.

## Setup caveats to print wherever the command appears

- You download the model yourself after accepting Neuphonic's terms. It is about 80 MB.
- Intel and AMD need AVX2. Build from source for now.
- Commercial use only under US$1M annual revenue, company-wide.
- English and French are tested; the model speaks seven more.

## Before any of this goes out

1. Real weights: tasks 01 (spoken run), 03 (listening notes, Bloodshot film) and 04 (numbers, decision).
2. Answers to U1 to U4 and U7 (the name) in the licensing audit.
3. A consented CAI voice in both languages, replacing the stock voices.
4. Neuphonic's licence and notices packed with any binary.
