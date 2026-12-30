#!/usr/bin/env python3
"""validate-words.py - check a narration pair (<name>.wav + <name>.words.json) against the BloodTTS contract.

    python3 scripts/validate-words.py [--release] <name>.words.json [...]

The contract is what probe/words_probe.c prints from the real engine. Checks: required fields and types; 24 kHz mono
WAV whose length matches "seconds"; words in order with start < end, inside the audio; each word's source range
inside the text, on UTF-8 character boundaries and never moving backwards. --release also refuses "stub": true.
Exit 0 when every file passes.
"""
import json
import sys
import wave
from pathlib import Path

RATE = 24000
REQUIRED = {"stub": bool, "engine": str, "language": str, "sample_rate": int, "seconds": (int, float),
            "cut_short": bool, "text": str, "words": list}
WORD = {"index": int, "text": str, "start_s": (int, float), "end_s": (int, float), "src_begin": int, "src_end": int}


def check(path, release):
    errors = []
    doc = json.loads(Path(path).read_text(encoding="utf-8"))
    for key, kind in REQUIRED.items():
        if key not in doc:
            errors.append(f"missing field {key}")
        elif not isinstance(doc[key], kind) or (kind is int and isinstance(doc[key], bool)):
            errors.append(f"{key} has the wrong type")
    if errors:
        return errors
    if release and doc["stub"]:
        errors.append('"stub": true is not allowed in a release')
    if doc["sample_rate"] != RATE:
        errors.append(f"sample_rate is {doc['sample_rate']}, not {RATE}")
    if doc["cut_short"]:
        errors.append("the audio was cut short at the 30 s limit: split the text")
    raw = doc["text"].encode("utf-8")

    wav = Path(str(path).replace(".words.json", ".wav"))
    if not wav.exists():
        errors.append(f"no {wav.name} beside it")
    else:
        with wave.open(str(wav), "rb") as f:
            if f.getnchannels() != 1 or f.getframerate() != RATE:
                errors.append(f"{wav.name} is not 24 kHz mono")
            length = f.getnframes() / f.getframerate()
        if abs(length - doc["seconds"]) > 0.02:
            errors.append(f"{wav.name} is {length:.3f} s but seconds says {doc['seconds']}")

    if not doc["words"]:
        errors.append("no words")
    last_end, last_begin, last_src_end = 0.0, 0, 0
    for i, w in enumerate(doc["words"]):
        bad = [k for k, kind in WORD.items() if k not in w or not isinstance(w[k], kind) or isinstance(w[k], bool)]
        if bad:
            errors.append(f"word {i}: bad field(s) {', '.join(bad)}")
            continue
        if w["index"] != i:
            errors.append(f"word {i}: index is {w['index']}")
        if not w["text"]:
            errors.append(f"word {i}: empty text")
        if not (0 <= w["start_s"] < w["end_s"] <= doc["seconds"] + 0.02):
            errors.append(f"word {i} ({w['text']}): times {w['start_s']}..{w['end_s']} are not inside the audio")
        if w["start_s"] + 1e-9 < last_end - 0.25:
            errors.append(f"word {i} ({w['text']}): starts well before the word before it ends")
        b, e = w["src_begin"], w["src_end"]
        if not (0 <= b <= e <= len(raw)):
            errors.append(f"word {i} ({w['text']}): source range {b}..{e} is outside the text")
        else:
            try:
                raw[b:e].decode("utf-8")
            except UnicodeDecodeError:
                errors.append(f"word {i} ({w['text']}): source range {b}..{e} cuts a character in half")
            if b < last_begin or e < last_src_end:
                errors.append(f"word {i} ({w['text']}): source range moves backwards")
        last_end, last_begin, last_src_end = w["end_s"], b, e
    return errors


def main():
    args = [a for a in sys.argv[1:] if a != "--release"]
    release = "--release" in sys.argv[1:]
    if not args:
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    failed = 0
    for path in args:
        errors = check(path, release)
        print(f"{'FAIL' if errors else 'ok  '} {path}" + "".join(f"\n       {e}" for e in errors))
        failed += bool(errors)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
