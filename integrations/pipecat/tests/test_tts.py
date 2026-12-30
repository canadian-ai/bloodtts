"""The service inside a real Pipecat pipeline. Set BLOODTTS (the program), BLOODTTS_MODELS and BLOODTTS_VOICES."""

import asyncio
import os
import time

import pytest
from pipecat.frames.frames import (
    ErrorFrame, InterruptionFrame, LLMFullResponseEndFrame, LLMFullResponseStartFrame, LLMTextFrame, TTSAudioRawFrame,
    TTSSpeakFrame, TTSStartedFrame, TTSStoppedFrame, TTSTextFrame, TTSUpdateSettingsFrame,
)  # fmt: skip
from pipecat.tests.utils import SleepFrame, WaitUntilFrame, run_test
from pipecat.transcriptions.language import Language
from pipecat_bloodtts import BloodTTSService

PROGRAM = os.environ.get("BLOODTTS", "bloodtts")
pytestmark = pytest.mark.asyncio


def service(**kw):
    return BloodTTSService(program=PROGRAM, **kw)


async def play(tts, frames, **kw):
    down, up = await run_test(tts, frames_to_send=frames, **kw)
    return list(down), list(up)


def of(frames, kind):
    return [f for f in frames if isinstance(f, kind)]


def seconds(frames):
    return sum(len(f.audio) / 2 / f.sample_rate / f.num_channels for f in of(frames, TTSAudioRawFrame))


def words(frames):
    return [f.text.strip(".,!?") for f in of(frames, TTSTextFrame)]


async def test_speaks_a_line_with_its_words():
    down, up = await play(service(), [TTSSpeakFrame("Hello there. How can I help?")])
    assert not of(down + up, ErrorFrame)
    assert 1 < seconds(down) < 6
    assert words(down) == ["Hello", "there", "How", "can", "I", "help"]
    kinds = [type(f) for f in down]
    assert kinds.index(TTSStartedFrame) < kinds.index(TTSAudioRawFrame) < kinds.index(TTSStoppedFrame)


async def test_word_times_run_on_through_a_turn():
    text = ["Every industry has problems worth solving. ", "You know the industry. ", "We build the software."]
    frames = [LLMFullResponseStartFrame(), *[LLMTextFrame(t) for t in text], LLMFullResponseEndFrame()]
    down, up = await play(service(), frames)
    assert not of(down + up, ErrorFrame)
    assert " ".join(words(down)) == " ".join(text).replace(".", "").replace("  ", " ").strip()
    times = [f.pts for f in of(down, TTSTextFrame)]
    assert times == sorted(times) and len(set(times)) == len(times)
    # The last word starts near the end of all the sound, not near the end of its own sentence.
    assert 0 < seconds(down) - (times[-1] - times[0]) / 1e9 < 2.0


async def test_an_interruption_stops_the_engine_and_keeps_the_model_open():
    tts, seen = service(), []
    speak = tts.run_tts

    async def watched(text, context_id):
        async for f in speak(text, context_id):
            seen.append(time.monotonic())
            yield f

    tts.run_tts = watched
    first = {}

    def started():
        if seen and not first:
            first["process"] = tts._pipe._process.pid
        return seen

    def second_done():
        first["same"] = tts._pipe._process.pid == first["process"]
        return tts._pipe._unfinished is False

    long = " ".join(["Every industry has problems worth solving."] * 20)
    down, up = await play(tts, [TTSSpeakFrame(long), WaitUntilFrame(started, 10), InterruptionFrame(), SleepFrame(0.1),
                                TTSSpeakFrame("Hello there."), SleepFrame(1.0), WaitUntilFrame(second_done, 10)])  # fmt: skip
    assert not of(down + up, ErrorFrame)
    assert first["same"]
    assert words(down)[-2:] == ["Hello", "there"]
    assert seconds(down) < 20  # the long text alone is about fifty


async def test_french_and_a_change_of_voice():
    tts = service(settings=BloodTTSService.Settings(language=Language.FR_CA))
    down, up = await play(tts, [TTSSpeakFrame("Ça va très bien, merci."), SleepFrame(0.5),
                                TTSUpdateSettingsFrame(delta=BloodTTSService.Settings(voice="louis")), TTSSpeakFrame("Bonjour.")])  # fmt: skip
    assert not of(down + up, ErrorFrame)
    assert words(down) == ["Ça", "va", "très", "bien", "merci", "Bonjour"]


async def test_says_what_is_wrong():
    _, up = await play(service(models="/nowhere"), [TTSSpeakFrame("Hello.")])
    assert "no neutts-backbone-q8_0.gguf in /nowhere" in of(up, ErrorFrame)[0].error
    _, up = await play(BloodTTSService(program="no-such-program"), [TTSSpeakFrame("Hello.")])
    assert "can't find the program" in of(up, ErrorFrame)[0].error


async def test_leaves_no_process_behind():
    tts = service()
    kept = {}
    down, _ = await play(tts, [TTSSpeakFrame("Hello there."), WaitUntilFrame(lambda: kept.update(p=tts._pipe._process) or True)])
    await asyncio.sleep(0)
    assert kept["p"].returncode is not None and tts._pipe is None


async def test_say_changes_how_a_word_sounds_and_not_how_it_is_shown():
    frames = [LLMFullResponseStartFrame(), LLMTextFrame("Welcome to CAI, not CAIRO."), LLMFullResponseEndFrame()]
    tts = service(say={"CAI": "C A I"})
    assert tts._script("CAI, not CAIRO.") == "{CAI|C A I}, not CAIRO."
    down, up = await play(tts, frames)
    assert not of(down + up, ErrorFrame)
    assert words(down) == ["Welcome", "to", "CAI", "not", "CAIRO"]
