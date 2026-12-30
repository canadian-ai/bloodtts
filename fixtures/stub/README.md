# Stub fixtures

**These are not speech and no model made them.** They stand in for real narration until authorised NeuTTS
Mini 1 weights are on the machine, so the bindings (task 02) and the captioned film (task 03) can be built
and tested against the right data shape.

| File | What it is |
| --- | --- |
| `en.wav`, `fr.wav` | 24 kHz mono 16-bit. One short tone per word, silence between. |
| `en.words.json`, `fr.words.json` | The shape `probe/words_probe.c` prints from the real engine, with `"stub": true`. |

Each word has `index`, `text`, `start_s`, `end_s`, and `src_begin`/`src_end` (byte offsets into `text`, UTF-8).
The timings follow a fixed rule (0.09 s plus 0.055 s per letter, with pauses at punctuation). They are not
measurements, and `first_audio_ms`, `total_ms` and `rtf` are `null` on purpose.

Two differences from real output to keep in mind:

- The real engine splits words as spoken: "$5" becomes "five" and "dollars", both pointing at the same source
  bytes. The stub has one word per run of non-space characters.
- Real word text and timing come from the model and will differ.

Regenerate (same bytes every time): `python3 scripts/make-stub-fixtures.py`

Any code that reads these must refuse `"stub": true` in a release build.
