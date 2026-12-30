#!/usr/bin/env python3
"""make-stub-fixtures.py - write stand-in narration fixtures for work that can't wait for the weights.

    python3 scripts/make-stub-fixtures.py [fixtures/stub]

For each language it writes <lang>.wav (24 kHz mono 16-bit) and <lang>.words.json, in the exact shape
probe/words_probe.c prints from the real engine, with "stub": true.

The audio is NOT speech and no model made it: each word is a short tone, so a caption test can hear and see
where words start and end. The timings are a fixed rule (below), not a measurement. Nothing here says
anything about NeuTTS's speed or quality. The output is the same on every run and machine.
"""
import json
import math
import re
import struct
import sys
import wave
from pathlib import Path

RATE = 24000                 # NEUTTS_SAMPLE_RATE in neutts.h
LEAD_S = 0.12                # silence before the first word
PER_CHAR_S = 0.055           # a word lasts 0.09 s plus this per letter
WORD_MIN_S = 0.09
GAP_S = 0.035                # between words
SENTENCE_GAP_S = 0.32        # after . ! ?
CLAUSE_GAP_S = 0.14          # after , ; :

SCRIPTS = {
    "en": "Every industry has problems worth solving. You know the industry. We build the software.",
    "fr": "Chaque industrie a des problèmes qui méritent d'être résolus. Vous connaissez l'industrie. "
          "Nous construisons le logiciel.",
}


def words_of(text):
    """Each run of non-space characters is one word; byte offsets are into the UTF-8 text, as in neutts.h."""
    out = []
    for m in re.finditer(r"\S+", text):
        begin = len(text[: m.start()].encode("utf-8"))
        end = len(text[: m.end()].encode("utf-8"))
        out.append((m.group(0), begin, end))
    return out


def timeline(text):
    t = LEAD_S
    words = []
    for index, (raw, begin, end) in enumerate(words_of(text)):
        spoken = raw.strip(".,;:!?«»\"()")
        letters = sum(1 for c in spoken if c.isalnum())
        dur = WORD_MIN_S + PER_CHAR_S * letters
        words.append({"index": index, "text": spoken, "start_s": round(t, 3), "end_s": round(t + dur, 3),
                      "src_begin": begin, "src_end": begin + len(spoken.encode("utf-8"))})
        t += dur + GAP_S
        if raw[-1] in ".!?":
            t += SENTENCE_GAP_S
        elif raw[-1] in ",;:":
            t += CLAUSE_GAP_S
    return words, round(t - GAP_S + 0.2, 3)


def tone(words, seconds):
    n = int(round(seconds * RATE))
    pcm = [0.0] * n
    for w in words:
        a, b = int(w["start_s"] * RATE), min(n, int(w["end_s"] * RATE))
        freq = 180.0 + 37.0 * (sum(w["text"].encode("utf-8")) % 13)   # a fixed pitch per word
        fade = max(1, int(0.012 * RATE))
        for i in range(a, b):
            k = i - a
            env = min(1.0, k / fade, (b - 1 - i) / fade)
            pcm[i] = 0.25 * env * math.sin(2 * math.pi * freq * k / RATE)
    return struct.pack("<%dh" % n, *(int(max(-1.0, min(1.0, s)) * 32767) for s in pcm))


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "fixtures" / "stub")
    out.mkdir(parents=True, exist_ok=True)
    for lang, text in SCRIPTS.items():
        words, seconds = timeline(text)
        with wave.open(str(out / f"{lang}.wav"), "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes(tone(words, seconds))
        doc = {"stub": True, "engine": "none (scripts/make-stub-fixtures.py: tones, rule-based timings)",
               "language": lang, "sample_rate": RATE, "seconds": seconds, "first_audio_ms": None, "total_ms": None,
               "rtf": None, "cut_short": False, "text": text, "words": words}
        (out / f"{lang}.words.json").write_text(json.dumps(doc, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        print(f"{out / lang}.wav  {seconds:.2f} s  {len(words)} words")


if __name__ == "__main__":
    main()
