# Examples

| File | What it is |
| --- | --- |
| `script.en.txt`, `script.fr.txt` | The same 70 to 80 second CAI story in English and French, with Montréal, dollar amounts and dates. The contractor in it is imagined, not a customer. |
| `bloodshot/narrated.blood.txt` | A Bloodshot film that plays a narration with word-timed captions. **Not compiled**: see its first lines. |

```sh
bloodtts render --script examples/script.fr.txt --lang fr --out-dir out/fr
python3 scripts/preview-film.py out/fr out/preview-fr.mp4      # a quick captioned preview with ffmpeg
```
