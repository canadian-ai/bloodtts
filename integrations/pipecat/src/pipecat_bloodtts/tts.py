"""BloodTTS as a Pipecat speech service: local, streamed, with word times.

The model stays open in one `bloodtts pipe` process beside the bot, so only the first sentence of a call waits for it to
load, and none does when the pipeline starts before the caller speaks. An interruption stops the engine, not the process.
"""

import asyncio
import json
import os
import re
import shutil
from collections.abc import AsyncGenerator
from contextlib import aclosing
from dataclasses import dataclass
from typing import Any

from loguru import logger
from pipecat.frames.frames import CancelFrame, EndFrame, ErrorFrame, Frame, StartFrame, TTSAudioRawFrame
from pipecat.services.settings import TTSSettings
from pipecat.services.tts_service import TTSService
from pipecat.transcriptions.language import Language, resolve_language

LANGUAGES = {
    Language.EN: "en", Language.EN_CA: "en", Language.EN_US: "en", Language.EN_GB: "en",
    Language.FR: "fr", Language.FR_CA: "fr", Language.FR_FR: "fr",
    Language.ES: "es", Language.ES_ES: "es", Language.ES_MX: "es", Language.ES_US: "es", Language.TR: "tr", Language.TR_TR: "tr",
}  # fmt: skip


class BloodTTSError(Exception):
    """BloodTTS refused a request or stopped."""


class _Pipe:
    """One `bloodtts pipe` process with the model open."""

    def __init__(self, command: list[str], env: dict[str, str]):
        self._command, self._env = command, env
        self._process: asyncio.subprocess.Process | None = None
        self._lock = asyncio.Lock()
        self._unfinished = False  # a request whose last line we haven't read
        self._owed = 0  # bytes of sound announced and not yet read
        self.ready: dict[str, Any] = {}

    async def open(self):
        """Starts the process and waits for the model, if that isn't done already."""
        async with self._lock:
            await self._open()

    async def _open(self):
        if self._process and self._process.returncode is None:
            return
        self._unfinished, self._owed = False, 0
        pipe = asyncio.subprocess.PIPE
        # The limit is for a line, not for sound: a long text's word times come as one line.
        self._process = await asyncio.create_subprocess_exec(
            *self._command, stdin=pipe, stdout=pipe, stderr=pipe, env=self._env, limit=1 << 22
        )
        line = await self._process.stdout.readline()
        if not line:
            raise BloodTTSError(await self._why())
        self.ready = json.loads(line)

    async def _why(self) -> str:
        said = (await self._process.stderr.read()).decode(errors="replace").strip()
        return said or f"bloodtts stopped (exit {await self._process.wait()})"

    async def _message(self) -> dict[str, Any] | bytes:
        """The next piece of sound, or the line that ends the request. Safe to cancel: nothing read is lost."""
        out = self._process.stdout
        try:
            if not self._owed:
                line = await out.readline()
                if not line:
                    raise BloodTTSError(await self._why())
                message = json.loads(line)
                if "pcm" not in message:
                    self._unfinished = False
                    return message
                self._owed = message["pcm"]
            sound = await out.readexactly(self._owed)
        except asyncio.IncompleteReadError:
            raise BloodTTSError(await self._why()) from None
        self._owed = 0
        return sound

    async def speak(self, text: str) -> AsyncGenerator[dict[str, Any] | bytes, None]:
        """Yields sound as it is made, then the line that ends the request. Closing this early stops the engine."""
        async with self._lock:
            await self._open()
            while self._unfinished:  # what was left of an interrupted request
                await self._message()
            self._process.stdin.write(json.dumps({"text": text}).encode() + b"\n")
            self._unfinished = True
            try:
                while self._unfinished:
                    yield await self._message()
            finally:
                if self._unfinished and self._process and self._process.returncode is None:
                    self._process.stdin.write(b"\n")  # an empty line stops it

    async def close(self):
        """Lets the process finish, or stops it."""
        process, self._process = self._process, None
        if not process or process.returncode is not None:
            return
        process.stdin.close()
        try:
            await asyncio.wait_for(process.wait(), 2)
        except TimeoutError:
            process.kill()
            await process.wait()


@dataclass
class BloodTTSSettings(TTSSettings):
    """Settings for BloodTTSService. `voice` is a name in the voices folder; `language` is English, French, Spanish or Turkish."""


class BloodTTSService(TTSService):
    """Speaks with BloodTTS on this machine.

    Needs the `bloodtts` program and the model files, which you download from Neuphonic after accepting their terms.
    Everything can come from the environment instead of arguments: BLOODTTS_MODELS, BLOODTTS_VOICES, BLOODTTS_DATA.
    """

    Settings = BloodTTSSettings
    _settings: BloodTTSSettings

    def __init__(
        self,
        *,
        program: str = "bloodtts",
        models: str | None = None,
        voices: str | None = None,
        data: str | None = None,
        threads: int | None = None,
        say: dict[str, str] | None = None,
        settings: BloodTTSSettings | None = None,
        **kwargs,
    ):
        """Initialize the service.

        Args:
            program: The `bloodtts` program: a name on PATH, or a path.
            models: Folder with the two model files. Defaults to BLOODTTS_MODELS.
            voices: Folder of voices. Defaults to BLOODTTS_VOICES.
            data: The engine's data folder. Defaults to BLOODTTS_DATA.
            threads: Engine threads. Defaults to the engine's choice.
            say: Words to say another way: `{"CAI": "C A I"}`. They are still shown, and remembered, as written.
            settings: Voice and language. Defaults to English and that language's first voice.
            **kwargs: Passed to `TTSService`.
        """
        chosen = self.Settings(model=None, voice=None, language=Language.EN)
        if settings is not None:
            chosen.apply_update(settings)
        super().__init__(
            push_text_frames=False,  # the words go out as they are spoken
            push_start_frame=True,
            push_stop_frames=True,
            settings=chosen,
            **kwargs,
        )
        self._program, self._threads, self._say = program, threads, say or {}
        self._env = {**os.environ}
        for name, value in (("BLOODTTS_MODELS", models), ("BLOODTTS_VOICES", voices), ("BLOODTTS_DATA", data)):
            if value:
                self._env[name] = str(value)
        self._pipe: _Pipe | None = None
        self._spoken: dict[str, float] = {}  # seconds of sound so far in each context: a turn is many sentences

    def can_generate_metrics(self) -> bool:
        """This service reports time to first byte and usage."""
        return True

    def language_to_service_language(self, language: Language) -> str:
        """English or French, whatever the region."""
        return resolve_language(language, LANGUAGES, use_base_code=True)

    def _script(self, text: str) -> str:
        """The text with `say` marked in BloodTTS's own way, `{shown|spoken}`. Pipecat never sees the marks."""
        if not self._say:
            return text
        words = "|".join(re.escape(w) for w in sorted(self._say, key=len, reverse=True))
        return re.sub(rf"(?<!\w)(?:{words})(?!\w)", lambda m: f"{{{m[0]}|{self._say[m[0]]}}}", text)

    def _command(self) -> list[str]:
        program = shutil.which(self._program)
        if not program:
            raise BloodTTSError(f"can't find the program '{self._program}'")
        command = [program, "pipe", "--lang", str(self._settings.language)]
        if self._settings.voice:
            command += ["--voice", self._settings.voice]
        if self._threads:
            command += ["--threads", str(self._threads)]
        return command

    async def _connect(self):
        if self._pipe is None:
            self._pipe = _Pipe(self._command(), self._env)
        await self._pipe.open()
        if self._pipe.ready.get("stub"):
            logger.warning(f"{self}: this bloodtts was built with the stand-in engine: it makes tones, not speech")

    async def _disconnect(self):
        pipe, self._pipe = self._pipe, None
        self._spoken.clear()
        if pipe:
            await pipe.close()

    async def start(self, frame: StartFrame):
        """Opens the model before anyone speaks."""
        await super().start(frame)
        try:
            await self._connect()
        except BloodTTSError as e:
            await self.push_error(error_msg=f"BloodTTS: {e}")

    async def stop(self, frame: EndFrame):
        """Closes the model once everything has been said."""
        await super().stop(frame)
        await self._disconnect()

    async def cancel(self, frame: CancelFrame):
        """Closes the model now."""
        await super().cancel(frame)
        await self._disconnect()

    async def cleanup(self):
        """Closes the model if nothing else did."""
        await super().cleanup()
        await self._disconnect()

    async def _update_settings(self, delta: TTSSettings) -> dict[str, Any]:
        changed = await super()._update_settings(delta)
        if changed.keys() & {"voice", "language"} and self._pipe:  # a voice belongs to a process: open another
            await self._disconnect()
            await self._connect()
        return changed

    async def on_audio_context_interrupted(self, context_id: str):
        """Forgets an interrupted turn."""
        self._spoken.pop(context_id, None)
        await super().on_audio_context_interrupted(context_id)

    async def on_audio_context_completed(self, context_id: str):
        """Forgets a finished turn."""
        self._spoken.pop(context_id, None)
        await super().on_audio_context_completed(context_id)

    async def run_tts(self, text: str, context_id: str) -> AsyncGenerator[Frame | None, None]:
        """Speaks `text`, yielding sound as the engine makes it."""
        try:
            await self.start_tts_usage_metrics(text)
            await self._connect()
            rate = self._pipe.ready["sample_rate"]
            async with aclosing(self._pipe.speak(self._script(text))) as messages:
                async for m in messages:
                    if isinstance(m, bytes):
                        await self.stop_ttfb_metrics()
                        yield TTSAudioRawFrame(audio=m, sample_rate=rate, num_channels=1, context_id=context_id)
                    elif "error" in m:
                        yield ErrorFrame(error=f"BloodTTS: {m['error']}")
                    elif m.get("done"):
                        at = self._spoken.get(context_id, 0.0)
                        self._spoken[context_id] = at + m["seconds"]
                        await self.add_word_timestamps([(w, at + a, at + b) for w, a, b in m["words"]], context_id)
        except BloodTTSError as e:
            yield ErrorFrame(error=f"BloodTTS: {e}")
        finally:
            await self.stop_ttfb_metrics()
