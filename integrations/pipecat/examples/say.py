"""One line through a Pipecat pipeline, into a WAV: python say.py "Hello there." out.wav [en|fr]"""

import asyncio
import sys
import wave

from pipecat.frames.frames import EndFrame, TTSAudioRawFrame, TTSSpeakFrame, TTSTextFrame
from pipecat.pipeline.pipeline import Pipeline
from pipecat.pipeline.worker import PipelineWorker
from pipecat.processors.frame_processor import FrameProcessor
from pipecat.transcriptions.language import Language
from pipecat.workers.runner import WorkerRunner
from pipecat_bloodtts import BloodTTSService


class Listener(FrameProcessor):
    """Stands where the transport would."""

    def __init__(self):
        super().__init__()
        self.sound, self.rate = b"", 24000

    async def process_frame(self, frame, direction):
        await super().process_frame(frame, direction)
        if isinstance(frame, TTSAudioRawFrame):
            self.sound, self.rate = self.sound + frame.audio, frame.sample_rate
        if isinstance(frame, TTSTextFrame):
            print(frame.text, end=" ", flush=True)
        await self.push_frame(frame, direction)


async def main(text: str, out: str, language: str = "en"):
    tts, listener = BloodTTSService(settings=BloodTTSService.Settings(language=Language(language))), Listener()
    worker = PipelineWorker(Pipeline([tts, listener]))
    await worker.queue_frames([TTSSpeakFrame(text), EndFrame()])
    await WorkerRunner().run(worker)
    with wave.open(out, "wb") as w:
        w.setparams((1, 2, listener.rate, 0, "NONE", ""))
        w.writeframes(listener.sound)
    print(f"\n{out}: {len(listener.sound) / 2 / listener.rate:.1f} s")


asyncio.run(main(*sys.argv[1:]))
