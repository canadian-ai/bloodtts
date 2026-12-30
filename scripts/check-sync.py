#!/usr/bin/env python3
"""How far caption times are from the voice, measured at every pause.

usage: check-sync.py narration.wav narration.words.json [more pairs ...]

After each silence of 0.15 s or longer the voice starts again at a moment anyone can measure. This compares that
moment with the start time the engine gave the word spoken there. Positive means the caption lights up late.
It says nothing about words inside a phrase, where there is no silence to measure against.
"""
import array, json, statistics, sys, wave

HOP = 0.005      # seconds per loudness reading
QUIET = 0.02     # of the loudest reading: below this is a pause
PAUSE = 0.15     # shortest pause that counts


def onsets(path):
    with wave.open(path) as w:
        rate, pcm = w.getframerate(), array.array("h", w.readframes(w.getnframes()))
    n = int(rate * HOP)
    level = [sum(abs(v) for v in pcm[i:i + n]) / n for i in range(0, len(pcm) - n, n)]
    floor, out, quiet = max(level) * QUIET, [], PAUSE  # the start of the file counts as after a pause
    for i, v in enumerate(level):
        if v > floor:
            if quiet >= PAUSE:
                out.append(i * HOP)
            quiet = 0
        else:
            quiet += HOP
    return out


for wav, words in zip(sys.argv[1::2], sys.argv[2::2]):
    doc = json.load(open(words))
    rows = []
    for t in onsets(wav):
        near = min(doc["words"], key=lambda w: abs(w["start_s"] - t))
        rows.append((near["start_s"] - t, near["text"], t))
    off = sorted(abs(r[0]) for r in rows)
    worst = max(rows, key=lambda r: abs(r[0]))
    print(f"{words}\n  pauses {len(rows)}  median {statistics.median(off) * 1000:.0f} ms  p95 {off[int(0.95 * (len(off) - 1))] * 1000:.0f} ms"
          f"  mean signed {statistics.mean(r[0] for r in rows) * 1000:+.0f} ms  worst {worst[0] * 1000:+.0f} ms at {worst[2]:.2f} s ({worst[1]})")
    print("  over 100 ms: " + (", ".join(f"{t:.2f} s {w} {d * 1000:+.0f}" for d, w, t in rows if abs(d) > 0.1) or "none"))
