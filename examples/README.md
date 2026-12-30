# Examples

| File | What it is |
| --- | --- |
| `script.en.txt`, `script.fr.txt` | The same 60 to 75 second CAI story in English and French, with Montréal, dollar amounts and dates. The contractor in it is imagined, not a customer. |
| `bloodshot/narrated.blood` | The film of that story for Bloodshot 0.1.1. Scenes and moves are timed from the narration's own cues, so one source fits both languages and any new take. |
| `bloodshot/narrated_en.blood`, `narrated_fr.blood` | The on-screen words, credits and `main` for each language. |
| `bloodshot/captions.blood` | The cue types `bloodtts render` writes, and a one-line caption track that marks the word being spoken. Bloodshot 0.1.1 has none of its own. |

```sh
bloodtts render --script examples/script.fr.txt --lang fr --out-dir out/fr
python3 scripts/preview-film.py out/fr out/preview-fr.mp4      # a quick captioned preview with ffmpeg
```
