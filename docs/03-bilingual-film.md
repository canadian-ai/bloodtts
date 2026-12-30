# 03 · The same story in English and French

Task `m17az3rb2k5ez1veghgx8797nd8n2gry`.

## Status

| Part | State |
| --- | --- |
| Original 70 to 80 s script per language, with Montréal, currency and dates | done: [`examples/`](../examples/) |
| Sentence splitting below the engine's limit | done, tested |
| PCM stitched with sample offsets | done, tested (no gaps, no overlaps, every sample accounted for) |
| JSON and SRT export | done, plus Bloodshot cue source |
| File handoff to Bloodshot with independent compiler pins | done on our side; Bloodshot's side is **not compiled** |
| Two captioned films rendered with Bloodshot | **not done** |
| Listening notes (intelligibility, pronunciation, sync) | **not possible**: no speech was made |

Two blockers, both outside the code: no model weights (see task 01), and no Bloodshot build. Bloodshot's Linux
build needs a Vulkan driver, FFmpeg 8 headers and wgpu-native; the agent's machine had no Vulkan package to
install and could not reach Bloodshot's release host.

## What was rendered instead

With the stand-in engine, both scripts went through the whole pipeline:

| | English | French |
| --- | --- | --- |
| Audio (tones) | 68.2 s | 79.4 s |
| Words placed | 153 | 169 |
| Pieces stitched | 5 | 6 |
| Samples at full scale | 0 | 0 |

`scripts/preview-film.py` then made a captioned preview of each with ffmpeg: the text as written, the active word
highlighted at the engine's reported time. Spot checks of frames against `narration.words.json` matched (at 14.0 s
the French preview highlights "équipe", timed 13.845 to 14.265 s). The outputs are in
[`evidence/03/`](../evidence/03/). **These are not Bloodshot films and the audio is not speech.**

## The handoff

`bloodtts render --script S --lang L --out-dir D` writes:

| File | For |
| --- | --- |
| `narration.wav` | the film's audio track (24 kHz mono 16-bit) |
| `narration.words.json` | every word: text, start, end, byte range in the script; pieces and sample offsets |
| `narration.srt` | subtitles |
| `narration.cues.blood` | `bloodshot.CaptionCue` values with word timings, as Blood source |

The cue file contains only literals, so Bloodshot compiles it with its own compiler (0.0.23) while BloodTTS stays
on 0.0.28. It is checked on every build: it compiles and loads under 0.0.28 against stand-ins for Bloodshot's two
caption types. Whether it compiles under 0.0.23 is **unverified**.

[`examples/bloodshot/narrated.blood.txt`](../examples/bloodshot/narrated.blood.txt) is a film that plays the
narration with `draw_captions`. It is a sketch from reading Bloodshot's source and has never been compiled.

## To finish, on a machine with weights and Bloodshot

1. `bloodtts render` both scripts with the real engine.
2. Listen. Note each of: unintelligible words, wrong pronunciation ("Montréal", "$150", "150 $", "January 12,
   2027", "le 12 janvier 2027", "1er mars", "IA"), clipping, repeated words, missing endings. The model has one
   French tag, `fr`, and no Canadian French variant.
3. Compile the film sketch in Bloodshot, fix it, render both languages.
4. Attach both renders, the commands and the notes.

## Known caption limits

- A cue breaks at sentence ends, at 42 bytes, at a 0.7 s pause or at 6 s. It does not yet prefer clause breaks, so
  a line can end on a short word ("... de ces").
- With the real engine one written token can be several spoken words ("$5"). They share one byte range; the cue
  shows the text as written once.
