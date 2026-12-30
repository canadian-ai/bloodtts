# 07 · Launch drafts and how adoption is measured

Task `m1795qpnaq5dbydtz8zr6p4ahs8n3a42`. **Drafts only. Nothing here is published.** The numbers are now
real ([04-benchmarks.md](04-benchmarks.md)). What still stops a launch is listed at the end, and the founder decides.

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

Yes, each measured on one laptop (AMD Ryzen 7 4800H, 4 threads, no GPU):

- a minute of speech takes about 7 seconds to make (608.9 s of audio in 68.2 s);
- the first sound arrives in about 0.1 s once the model is open;
- the model is 79 MB, and memory peaks around 220 MB;
- captions stay within 65 ms of the voice, from the engine's own word times, with no aligner;
- next to Kokoro on ONNX Runtime, on the same laptop and sentences, it takes about a quarter of the processor time and
  starts speaking in 0.06 s where Kokoro takes 1.7 s ([how](09-browser.md#beside-kokoro)): say "costs less to run", never
  "sounds better", and say that Kokoro has no limit on commercial use;
- two hours of narration a month costs US$220 a year on ElevenLabs' Creator plan, billed yearly (US$60 for 30 minutes, US$990
  for ten hours; their price page, 2026-12-30), and nothing with BloodTTS under US$1M in yearly revenue: check the prices
  again on the day, and say it compares cost, not sound;
- one command makes the audio, the word times and the subtitles; it runs offline; telemetry is compiled out; our code
  is MIT.

Not yet: that it sounds good (nobody has listened with a critical ear), that it beats Pocket TTS (never run), that it
works anywhere but that laptop (say "limited environment testing" and name no platform), or that
anyone outside has used it.

Never: that BloodTTS is a speech model (it is NeuTTS Mini 1 inside), or that it is free for any company (Neuphonic's
licence stops at US$1M annual revenue).

## Draft README opening (for the public repo, once true)

> **A script in, narration and captions out. On your laptop.**
> BloodTTS reads a script in English or French and writes the audio, word-level timings and subtitles in one
> pass, with no cloud service and no second model to line the captions up. It is written in Blood and speaks
> with Neuphonic's NeuTTS Mini 1.

Then: the one command; the launch film; the benchmark table with machine and method; "when not to use
it"; licences and credits; CAI Voice.

## Draft post outline

1. **The problem.** A captioned explainer in two languages means a voice service, an aligner and an afternoon of
   nudging subtitles. Show one caption arriving late.
2. **Try it.** `bloodtts render --script story.txt --lang en --out-dir out`, then the launch film. The reader hears
   it and sees the words light up.
3. **How it works.** Script, pieces, engine, stitched audio, words with byte ranges, cues. One diagram.
4. **Numbers.** The table from [04-benchmarks.md](04-benchmarks.md), against upstream's C on the same inputs, with the
   script and raw results linked. BloodTTS adds nothing measurable at 4 or 8 threads. The Kokoro table, with what it
   doesn't show: which one sounds better. Pocket TTS was not run, and the post says so.
5. **When to use something else.** Voice cloning, languages beyond the nine, companies over the licence's
   revenue limit, anything needing a guarantee: it is early and built on a pre-alpha language.
6. **Credits.** Neuphonic (model, licence), Anomaly (Blood, Bloodshot), the voice datasets.
7. **CAI Voice.** Below.

## Draft post (short, for X and LinkedIn)

> We made BloodTTS: a script goes in, narration and captions come out, on your own machine.
>
> On a laptop with no GPU, a minute of speech takes about 7 seconds. Every word arrives with its own time, so there is
> nothing to line up afterwards.
>
> It speaks English and French, with Neuphonic's NeuTTS Mini 1. It's early: limited environment testing so far,
> and you build it from source.
>
> Tell us what breaks. github.com/canadian-ai/bloodtts

Attach the launch film (`86-bloodtts` in `canadian-ai-motion`). It is narrated by an ElevenLabs voice and says so on
the end card; BloodTTS's own clips are labelled where they play. Say the same in the post if anyone asks whose voice
it is.

## Failure cases to publish with it

| What happens | What to do |
| --- | --- |
| All 16 threads of an 8-core laptop: speech about 40 times slower than at 8 | Don't set `--threads`; the default is 4 |
| GCC 9.4 can't build the engine | Use a recent Clang |
| French reads English initials by their French names ("Canadian AI" came out as "Canadian Eye") | Write `{AI\|é aï}` in the script |
| The program is tuned to the processor that built it | Build it on the machine that runs it |
| The model needs a Hugging Face account and Neuphonic's terms | Say so before the first command |

## Screen recording: shot list (about 45 seconds)

| Time | Shot |
| --- | --- |
| 0 to 5 s | Terminal. The script file, six lines, on screen. |
| 5 to 12 s | Run the one command. The summary line appears: seconds of audio, words, time taken. Real numbers. |
| 12 to 38 s | A captioned film made from it plays with sound: captions in sync, the active word lit. |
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
| Visit | someone opens the [live page](09-browser.md#live) | Cloudflare's own count of requests to that address, kept 31 days | no script, cookie or event on the page; what people type or make is never collected |
| Trial | someone runs it once | unique clones and release downloads from GitHub's own traffic page; npm weekly downloads | no code of ours runs; aggregate counts only |
| Successful render | a narration finished | **not counted remotely.** The program sends nothing. Proxy: issues and discussions that include an output | none collected |
| Repeat use | used again a week or more later | opt-in only: a proposed `bloodtts feedback` command (not built) that prints a short anonymous summary the user chooses to paste into an issue | the user sees and sends it themselves |
| Qualified inquiry | a company asks about batches or a brand voice | messages to a CAI Voice contact form or address, tagged by source | ordinary business contact data, CAI's privacy policy |

No analytics in the binary, the launcher, the web page, the endpoint or the MCP server, and none added later without an opt-in
that is off by default. This matches telemetry being compiled out of the engine. It means the middle of the
funnel is estimated, and we should say so.

Targets are deliberately left blank until there is a baseline: a first month's numbers are the baseline.

## Setup caveats to print wherever the command appears

- You download the model yourself after accepting Neuphonic's terms. It is about 80 MB.
- Intel and AMD need AVX2. Build from source for now, on the machine that will run it, with a recent Clang.
- Leave `--threads` alone: using every logical thread is far slower.
- Commercial use only under US$1M annual revenue, company-wide.
- English and French are tested; the model speaks seven more.

## Before any of this goes out

1. The founder watches the launch film with sound and approves it and the post.
2. The repository is made public. It is private today, so the film's address leads nowhere.
3. Answers to U1 to U4 and U7 (the name) in the licensing audit.
4. A consented CAI voice in both languages, or a decision to launch with the stock voices.
5. Neuphonic's licence and notices packed with any binary.
6. ElevenLabs' written permission for its name on the savings card, or the card without the name.

Trial and adoption can only be measured after that. The funnel above is the plan, not a result.
