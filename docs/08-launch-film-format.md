# Launch film: format research

Research for the BloodTTS launch film (tasks 03 and 07). Recorded 2026-12-30. **No film was rendered from this
research.** It says what the reference does, how that maps onto CAI's own cast, music and pipeline, and what is in
the way.

## The reference

Context.dev's Blood Browser launch video, posted on X by @mynameisyahia on 2026-12-25
(`x.com/mynameisyahia/status/2136600291478798415`). 61.7 s, 16:9, 1080p. Post metadata was read through Treg; the
video was watched in a browser. Nothing from it is stored in this repository, and nothing from it may be reused:
the motion repo's rule is that reference media stays in `canadian-ai-motion/references/` and audio is never taken
from a reference.

### What it does, beat by beat

| Beat | What is on screen |
| --- | --- |
| Cold open | A mascot (a clay cube with a face) in a physical-looking set says one line to camera. A monospace subtitle carries the line. |
| Claim cards | One idea per card in very large condensed serif capitals ("JUST ONE FILE"), with a single simple icon. |
| Benchmarks | A huge serif number ("34×", "3.8×", "7.6×") with a small serif phrase ("less memory", "faster"). Beside it, a picture of the measurement: a grid of blocks where one block is the unit, two race bars, two grids of runs filling at different speeds. Two mono labels name the things compared, with their raw values. |
| Method line | Under every benchmark, two lines of monospace saying what was measured, how many runs, and against what. |
| How it works | A code listing in monospace with one line highlighted, and a serif headline sliding in under it. |
| Integrations | Each name as a visual pun: the letters of one integration hang from strings. |
| Question card | A full-bleed colour card with a serif question, small page icons drifting behind. |
| "LIVE NOW" | Two words, black on the brand colour, filling the frame. |
| End card | Product name in serif capitals with a reflection, the repository address, the install command in monospace, the company mark. |

### The format, reduced to rules

1. **Two typefaces.** A condensed display serif for everything loud, a monospace for everything factual.
2. **Two colours and black.** One saturated brand colour, one pale tint of it, black. Cards alternate between
   them, so a cut is also a colour change.
3. **A character opens, type carries the middle, the product closes.** The mascot appears once, briefly.
4. **Every number has a picture and a footnote.** The picture shows the unit; the footnote states the method.
5. **One idea per card**, about two to four seconds each, around twenty cards in a minute.
6. **Spoken line shown as a monospace subtitle** at the bottom: the same thing BloodTTS produces.

## Mapping to CAI

| Reference | CAI version |
| --- | --- |
| Clay mascot cold open | A character from the flat cast in `canadian-ai-motion/open-launch-videos/packages/cai-brand/flat-cast.tsx`: sproute, atlas, pip, maple, skye, gizmo, poppy. One speaks the first line; BloodTTS supplies the voice and the word-timed subtitle. |
| Red, pink, black | CAI tokens: void `#171717`, pearl `#f0f0f0`, emerald `#10b981`. Emerald plays the role of the red; pearl the pale card. |
| Condensed serif + mono | CAI's own display face and mono from the brand system. Do not copy the reference's typefaces. |
| Benchmark cards | Only measured BloodTTS numbers, each with its machine and method line. **None exist yet** (task 04). |
| Code card | The one `bloodtts render` command and three lines of the words file. |
| Integration puns | Bloodshot, npm, MCP, the localhost endpoint. |
| End card | Official CAI logo (the two-wrench mark, animated the house way), the repo, the command, "Canadian AI. Here to help.", and the line that CAI is not associated with the government. |
| Music | An instrumental from CAI's own beat library: `scripts/music/beats.mjs find`, then `cut`. Never a track with vocals. |
| Captions | From `narration.words.json`, in monospace, at the bottom, word by word. |
| Second language | The same film in French from `script.fr.txt`: same cards, French type, French narration. |

A draft card order, about 60 s: character line, the problem (captions arriving late), "ONE PASS", "NO ALIGNER",
"RUNS OFFLINE", two or three benchmark cards, the command, the words file, integrations, "EN + FR" with the cast,
end card.

## How to build it

Use the motion repo's own process, not a new one:

- `docs/frame-locked-remake-workflow.md`: analysis first, then engine, build, integrate. This document is the
  start of phase 0; a frame-accurate shot list still has to be made from the reference file itself.
- `docs/cai-storyboard-guidelines.md`: brand system, sound (section 9), visual QA, claims sign-off (section 13).
- Remotion in `open-launch-videos/`, as a new study under `videos/`. Renders must be pure functions of the frame.
- Narration: `bloodtts render` both scripts, then read `narration.wav` and `narration.words.json` from the
  composition. `scripts/preview-film.py` already shows the caption timing working.

## What is in the way

1. **No speech yet.** The model weights are still not on any machine BloodTTS has run on. A film whose subject is
   narration cannot ship with tones.
2. **No benchmark numbers.** The middle of the reference is its numbers. Ours are blank until task 04 runs.
3. **The laptop is Windows.** BloodTTS's C adapter uses POSIX threads and has not been built on Windows. It
   should build under WSL, which the beat library's default path (`/mnt/g/My Drive/...`) suggests is already how
   the motion repo is used there. Untested.
4. **The music is on the laptop.** The beat files are read from Google Drive for Desktop on that machine. They
   are not in any repository.
5. **The agent could not run commands on the laptop.** In the session that wrote this, the laptop had no shared
   folder and no shell, and its in-app browser did not respond. The film has to be built by a session running on
   the laptop itself.

## Order of work

1. On the laptop, in WSL: get the weights, then run the README's "finish task 01" steps. This unblocks
   everything.
2. `benchmarks/run.sh` with the real engine: the numbers for the cards, and the go/stop decision.
3. Render both narrations; listen; fix the scripts where pronunciation is wrong.
4. Build the film as a study in `canadian-ai-motion`, following this format.
