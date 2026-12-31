# pipecat-bloodtts

[BloodTTS](../../README.md) as a [Pipecat](https://github.com/pipecat-ai/pipecat) speech service: English, French, Spanish and Turkish, on the machine the bot runs on, with a time for every word.

```python
from pipecat.transcriptions.language import Language
from pipecat_bloodtts import BloodTTSService

tts = BloodTTSService(settings=BloodTTSService.Settings(language=Language.FR_CA, voice="camille"))
```

Put it where any other `TTSService` goes in the pipeline.

## Set it up

1. Build `bloodtts` and put it on `PATH`, or pass `program="/path/to/bloodtts"`.
2. Accept Neuphonic's terms and download the model files yourself ([how](../../README.md)). This package has none.
3. Set `BLOODTTS_MODELS` and `BLOODTTS_VOICES`, or pass `models=` and `voices=`.
4. From a copy of this repository: `pip install ./integrations/pipecat`. It isn't on PyPI.

## What it does

- **Keeps the model open.** One `bloodtts pipe` process per service, started with the pipeline, so no caller waits for the model to load.
- **Streams.** Sound goes out as the engine makes it. Pipecat resamples it for the transport.
- **Stops when interrupted.** The engine stops within one buffer of sound and the model stays open for the next answer.
- **Says which word is being spoken.** Pipecat gets a `TTSTextFrame` for each word at its time, so the conversation history holds only what the caller heard. The engine gives a sentence's word times when it has finished making that sentence, so the first words of a sentence can arrive a moment after their sound.
- **Reports** time to first byte and usage like other services.

Changing the voice or language while running opens the model again.

Some names need help. `say={"CAI": "C A I"}` changes how a word sounds; it is still shown, and remembered, as written.

## Limits

One voice and one language per service. One sentence at a time. Licence: this package is MIT; the engine, the model and the voices have [their own terms](../../docs/01-licensing-audit.md), including Neuphonic's limit on commercial use. Limited environment testing so far.

## Test it

```bash
BLOODTTS=../../dist/bloodtts BLOODTTS_MODELS=<models> BLOODTTS_VOICES=<voices> python -m pytest tests
```

`examples/say.py` runs one line through a pipeline and writes a WAV. `benchmarks/pipecat.py` in this repository compares it with Pipecat's own Kokoro service.
