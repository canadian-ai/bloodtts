# 03 · The same story in English and French

Task `m17az3rb2k5ez1veghgx8797nd8n2gry`.

## Status

| Part | State |
| --- | --- |
| Original 60 to 90 s script per language, with Montréal, currency and dates | done: [`examples/`](../examples/), 61.1 s and 74.0 s spoken |
| Sentence splitting below the engine's limit | done, tested |
| PCM stitched with sample offsets | done, tested (no gaps, no overlaps, every sample accounted for) |
| JSON and SRT export | done, plus Bloodshot cue source |
| File handoff to Bloodshot with independent compiler pins | done: Bloodshot 0.1.1 compiles the cues and the film with its own Blood 0.0.23 |
| Captioned film rendered with Bloodshot, real speech, English | done: 62.7 s, 1920x1080, 30 fps, with the checks described below |
| The same film in French | done: 75.6 s, same source and settings. It is evidence for this task only: the founder wants the *launch* film narrated in English |
| Checks a machine can make (words, sync, clipping) | done, below |
| Listening notes by a person | **not done.** The agent can't hear. |

## The films

One source, [`narrated.blood`](../examples/bloodshot/narrated.blood), makes either language. Every scene and move is timed from
the narration's own cues, so a new take or another language needs no re-timing. `narrated_en.blood` and
`narrated_fr.blood` hold only the words on screen. Bloodshot 0.1.1 has no caption drawing of its own, so
[`captions.blood`](../examples/bloodshot/captions.blood) adds a one-line track that marks the word being spoken.

This is a test film about Canadian AI, as the task asks. The launch film about BloodTTS is a separate one:
[08-launch-film-format.md](08-launch-film-format.md).

```sh
bloodtts render --script examples/script.fr.txt --lang fr --out-dir out/fr
# in a Bloodshot 0.1.1 checkout, with examples/bloodshot/*.blood in src/examples/flagship/:
cp out/fr/narration.cues.blood src/examples/flagship/narration_fr.blood
cp out/fr/narration.wav        target/narration/fr.wav
./scripts/bloodshot build narrated_fr
./target/narrated_fr -o film-fr.mp4 --size 1920x1080
```

## What the checks found

Each narration was transcribed by a local Whisper model (large-v3-turbo) and compared with its script, sentence by
sentence. [`evidence/03/laptop/`](../evidence/03/laptop/) has the transcripts, words files, subtitles and sync report,
and both films: `film-en.mp4` and `film-fr.mp4` (720p copies of the 1080p renders) with a sheet of stills from each.

| | English (`arthur`) | French (`camille`) |
| --- | --- | --- |
| Sentences transcribed as written | 20 of 20 | 20 of 20, apart from silent endings (17 before the fix below) |
| Dates and money | "$50", "$150", "January 12, 2027", "March 1" | "50 $", "150 $", "le 12 janvier 2027", "1er mars" |
| "Montréal", "IA" | right | right |
| Caption sync at pauses, worst | 65 ms | 65 ms |
| Clipped samples | 0 | 0 |

A transcript shows that a machine heard the right words. It says nothing about accent, rhythm or whether a Quebecer
would accept the voice. **Please listen before using either.**

Two faults only real speech could show, both fixed:

1. **French read "Canadian AI" as "Canadian Eye"**, all three times: it said the letters by their French names, in a
   quarter of a second. Scripts can now say `{AI|é aï}`: captioned "AI", spoken as spelled. How good it sounds is a
   question for a listener.
2. **Captions ran across sentence ends.** Neuphonic's library counts a full stop as part of its word; the stand-in
   engine doesn't, so the tests passed. Fixed, with a test in the real engine's shape.

### Bloodshot's own check fails

Before it renders, Bloodshot 0.1.1 checks every frame and stops on any finding. The English film has 1,631, so both were rendered
with `--no-verify`. They are about style: 710 on motion (mostly things that appear without easing in), 251 on moving text
that isn't on whole pixels, 243 on contrast, 194 on fast moves that may strobe, 233 on padding and clipping. It found no
dropped frames, overflowing or overlapping text, or audio faults. Good enough for a test of the handoff; not a film to publish.

## The handoff

`bloodtts render --script S --lang L --out-dir D` writes:

| File | For |
| --- | --- |
| `narration.wav` | the film's audio track (24 kHz mono 16-bit) |
| `narration.words.json` | every word: text, start, end, byte range in the script; pieces and sample offsets |
| `narration.srt` | subtitles |
| `narration.cues.blood` | `bloodshot.CaptionCue` values with word timings, as Blood source |

The cue file contains only literals, so Bloodshot compiles it with its own compiler (0.0.23) while BloodTTS stays
on 0.0.28. It is checked on every build against stand-ins for Bloodshot's two caption types, and was compiled for
real by Bloodshot 0.1.1 for the films above.

## Known caption limits

- A cue breaks at sentence ends, at 42 bytes, at a 0.7 s pause or at 6 s. It does not yet prefer clause breaks, so
  a line can end on a short word ("... de ces").
- With the real engine one written token can be several spoken words ("$5"). They share one byte range; the cue
  shows the text as written once.
