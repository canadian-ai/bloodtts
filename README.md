# BloodTTS

**[Try it in your browser: blood-tts.canadian-ai.ca](https://blood-tts.canadian-ai.ca)**

[![Type a line. Your own computer reads it out loud.](web/page/og-image.png)](https://blood-tts.canadian-ai.ca)

Type a line in English, French, Spanish or Turkish and hear it, or record a few seconds and hear it in your own voice.
The first visit downloads the voice (79 MB), and then your own computer does the work: nothing you type or record is sent
anywhere. **Get the offline app**, on the same page, installs it in a window of its
own with the voice saved, and it works with no internet.

There is also a command-line program. It reads a script and writes the audio, word-level timings and subtitles in one pass.
It is written in [Blood](https://github.com/anomalyco/blood) and speaks with Neuphonic's
[NeuTTS Mini 1](https://github.com/neuphonic/neutts), to which it adds Turkish text.

> **Early.** Limited environment testing: one laptop, built from source. Turkish and cloned voices were
> checked by transcribing them with a speech recogniser, not yet by native listeners.

On that laptop (AMD Ryzen 7 4800H, no GPU, 4 threads): a minute of speech takes about 7 seconds to make, the
first sound arrives in about 0.1 s, and captions stay within 65 ms of the voice.
[How that was measured](docs/04-benchmarks.md), and what wasn't.

## Build

Needs Blood 0.0.28, a recent Clang (GCC 9 is too old for the real engine), CMake, `git` and `jq`.

```sh
scripts/build.sh                 # stand-in engine: builds and tests everything, no model needed
scripts/repro-upstream.sh        # builds NeuTTS at the pinned commit
scripts/build-engine.sh          # builds it again with Turkish text added
scripts/build.sh --engine real   # links that
```

## Use

You download the model yourself: accept the terms at
[huggingface.co/neuphonic/neutts-mini-1](https://huggingface.co/neuphonic/neutts-mini-1), then run Neuphonic's
`get_models.sh`.

```sh
export BLOODTTS_MODELS=~/neutts-models                       # where you put the two model files
export BLOODTTS_VOICES=../bloodtts-work/neutts/neutts/voices  # the build above made these two
export BLOODTTS_DATA=../bloodtts-work/engine-build/neutts-data
dist/bloodtts speak  --text "You know the industry. We build the software." --out hello
dist/bloodtts render --script examples/script.fr.txt --lang fr --out-dir out/fr
```

`speak` and `render` write a `.wav`, a `.words.json`, a `.srt` and caption source for a
[Bloodshot](https://github.com/anomalyco/bloodshot) film. `bloodtts --help` lists the rest.

It is also the voice of a [Pipecat](integrations/pipecat/) agent. How the web page works: [docs/09-browser.md](docs/09-browser.md).

- **Spanish:** `--lang es`, with the voices `javier` and `valeria`.
- **Turkish:** `--lang tr`, with the voices `elif` and `emre`. It needs [a model of its own](https://huggingface.co/ekremcet/neutts-mini-1-tr),
  made from Neuphonic's by Ekrem Çetinkaya: put its `neutts-backbone-q8_0.gguf` in `turkish/` in your models folder, then
  run `scripts/make-turkish-voices.sh`.
- **Your own voice:** 5 to 8 seconds of one person, and every word they say. It needs `neutts-voice-encoder-q8_0.gguf` beside
  the other model files. Only clone your own voice, or one you have permission to use.

  ```sh
  dist/bloodtts clone --recording me.wav --voice-text "Every word I say in it." --out me.mtv
  dist/bloodtts speak --voice me.mtv --voice-text "Every word I say in it." --text "Hello." --out hello
  ```
- **Say it differently from how it's written:** `{shown|spoken}` in a script. `Canadian {AI|é aï}` is captioned
  "Canadian AI" and pronounced the way you spell it on the right.
- **Leave `--threads` alone.** The engine uses 4. Using every logical thread made speech about 40 times slower.

## Licence

BloodTTS is MIT. NeuTTS Mini 1 is not: Neuphonic's licence allows commercial use, including of the audio, only
for companies under US$1M annual revenue. See [NOTICE.md](NOTICE.md).

[Design](docs/design.md) · [Docs](docs/)

Canadian AI Solutions Inc. is not associated with the Government of Canada.
