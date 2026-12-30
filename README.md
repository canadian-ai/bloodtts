# BloodTTS

A script in, narration and captions out, on your own machine.

BloodTTS reads a script in English or French and writes the audio, word-level timings and subtitles in one pass.
It is written in [Blood](https://github.com/anomalyco/blood) and speaks with Neuphonic's
[NeuTTS Mini 1](https://github.com/neuphonic/neutts), linked unmodified.

> **Early.** It builds and passes its tests against a stand-in engine that makes tones. It has not yet been run
> with the real model, so there are no speed or quality figures here.

## Build

Needs Blood 0.0.28, a C compiler, CMake, `git` and `jq`.

```sh
scripts/build.sh                 # stand-in engine: builds and tests everything, no model needed
scripts/repro-upstream.sh        # builds NeuTTS at the pinned commit
scripts/build.sh --engine real   # links it
```

## Use

You download the model yourself: accept the terms at
[huggingface.co/neuphonic/neutts-mini-1](https://huggingface.co/neuphonic/neutts-mini-1), then run Neuphonic's
`get_models.sh`.

```sh
export BLOODTTS_MODELS=~/neutts-models BLOODTTS_VOICES=<neutts>/neutts/voices
dist/bloodtts speak  --text "You know the industry. We build the software." --out hello
dist/bloodtts render --script examples/script.fr.txt --lang fr --out-dir out/fr
```

Each writes a `.wav`, a `.words.json`, a `.srt` and caption source for a
[Bloodshot](https://github.com/anomalyco/bloodshot) film. `bloodtts --help` lists the rest.

## Licence

BloodTTS is MIT. NeuTTS Mini 1 is not: Neuphonic's licence allows commercial use, including of the audio, only
for companies under US$1M annual revenue. See [NOTICE.md](NOTICE.md).

[Design](docs/design.md) · [Docs](docs/)

Canadian AI Solutions Inc. is not associated with the Government of Canada.
