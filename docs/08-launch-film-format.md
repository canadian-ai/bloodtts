# Launch film: format research

Research for the BloodTTS launch film (task 07). Recorded 2026-12-30. It says what the reference does, how that maps
onto our own cast, music and pipeline, and how the film was built from it.

**The film is about BloodTTS, not Canadian AI.** Canadian AI appears once, as the maker, at the end.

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

## Mapping to our film

| Reference | Our version |
| --- | --- |
| Clay mascot cold open | A character from the flat cast in `canadian-ai-motion/open-launch-videos/packages/cai-brand/flat-cast.tsx`: sproute, atlas, pip, maple, skye, gizmo, poppy. Gizmo speaks the first line. An ElevenLabs voice narrates (the founder's choice), and the film stops three times for BloodTTS's own voice, labelled on screen. |
| Red, pink, black | CAI tokens: void `#161717`, pearl `#eff0f0`, emerald `#0f7b4e`. Cards alternate pearl and void; emerald is an accent only, never text and never a full card. |
| Condensed serif + mono | Playfair Display and IBM Plex Mono, both open licence. Do not copy the reference's typefaces. |
| Benchmark cards | Only measured BloodTTS numbers, each with its machine and method line ([04-benchmarks.md](04-benchmarks.md)). |
| 3D | Four shots made with Baku (Blender, scripted, rendered on the laptop): a laptop that opens and lights a play mark, the name in red rising out of a dark pool, the model as 79 blocks of a megabyte each, and BloodTTS's own clip as a row of ceramic bars that rise with the voice. |
| Code card | The one `bloodtts render` command and three lines of the words file. |
| Integration puns | Left out: none of them has been tried by a user yet. |
| End card | The BloodTTS name, the repo, the command, and credits: who narrates, whose model speaks, and Canadian AI as the maker, with its small mark and the line that it is not associated with the government. |
| Music | An instrumental from CAI's own beat library: `scripts/music/beats.mjs find`, then `cut`. Never a track with vocals. |
| Captions | Monospace, at the bottom, word by word. On BloodTTS's own clips, from its own word times. |
| Second language | Narration is English only (the founder's choice). One labelled BloodTTS clip speaks French, right after the English one, to show that it does both. |
| The name "in blood" | Right after the name card, the name again as red letters standing in a dark, rippling pool: the founder asked for this look, after another launch clip. Our own scene and an open-licence typeface (Instrument Serif); nothing is taken from that clip. It is the only card that leaves the emerald, pearl and void palette. |
| Comparisons | Two cards the founder asked for: BloodTTS against Kokoro on the same laptop, and what a year of an ElevenLabs plan costs at three amounts of narration. Both footnotes say that sound isn't compared. |

## How to build it

Use the motion repo's own process, not a new one:

- `docs/frame-locked-remake-workflow.md`: analysis first, then engine, build, integrate. This document is the
  start of phase 0; a frame-accurate shot list still has to be made from the reference file itself.
- `docs/cai-storyboard-guidelines.md`: brand system, sound (section 9), visual QA, claims sign-off (section 13).
- Remotion in `open-launch-videos/`, as a new study under `videos/`. Renders must be pure functions of the frame.
- Lines, takes and word times: `lines.json`, `cut-narrator.mjs` (the ElevenLabs take) and `speak.mjs` (BloodTTS) in
  the study folder.

## What was built

`canadian-ai-motion`, `open-launch-videos/videos/86-bloodtts/`: 24 cards, 96 s, 1920x1080, narrated in English with one French clip. Public release needs the
founder's sign-off, and the repository address on the end card needs the repository to be public first.

The savings card names ElevenLabs. Its terms ask for written permission to use the name, so get that or switch the card to a
neutral phrase before release (one constant in the film's `facts.ts`).

The film doesn't mention the browser page ([09-browser.md](09-browser.md)), which isn't live. Once the page is live, its address is a better last line than the build command.
