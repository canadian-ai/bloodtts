#!/usr/bin/env python3
"""preview-film.py - a captioned preview video from one narration, with ffmpeg. NOT the Bloodshot film.

    python3 scripts/preview-film.py <folder with narration.wav, .words.json, .srt> <out.mp4> [--size 1920x1080]

It exists to check caption sync by eye and ear before a film is compiled: the audio plays, each cue shows the
text as written, and the word being spoken lights up at the time the engine reported. Output of the stand-in
engine is stamped as such on every frame. Needs ffmpeg with libass and libx264, and the Inter font.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

VOID, PEARL, ZINC, EMERALD = "171717", "f0f0f0", "a8a8a8", "10b981"   # CAI brand tokens


def ass_colour(rgb):
    return f"&H00{rgb[4:6]}{rgb[2:4]}{rgb[0:2]}&"


def stamp(t):
    cs = int(round(max(t, 0) * 100))
    return f"{cs // 360000}:{cs // 6000 % 60:02d}:{cs // 100 % 60:02d}.{cs % 100:02d}"


def srt_cues(path):
    cues = []
    for block in re.split(r"\n\s*\n", path.read_text(encoding="utf-8").strip()):
        lines = block.splitlines()
        if len(lines) < 3:
            continue
        a, b = (sum(float(x) * m for x, m in zip(re.split("[:,]", t.strip()), (3600, 60, 1, 0.001))) for t in lines[1].split("-->"))
        cues.append((a, b, " ".join(lines[2:])))
    return cues


def esc(text):
    return text.replace("\\", "\\\\").replace("{", "(").replace("}", ")")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    size = sys.argv[sys.argv.index("--size") + 1] if "--size" in sys.argv else "1920x1080"
    folder, out = Path(args[0]), Path(args[1])
    doc = json.loads((folder / "narration.words.json").read_text(encoding="utf-8"))
    width, height = (int(x) for x in size.split("x"))
    raw = doc["text"].encode("utf-8")
    tall = height > width
    font = round(height * (0.034 if tall else 0.052))

    events = []
    for a, b, text in srt_cues(folder / "narration.srt"):
        inside = [w for w in doc["words"] if a - 0.001 <= w["start_s"] < b + 0.001]
        at = 0
        spans = []
        for w in inside:   # where each word sits in the cue's text, left to right
            written = raw[w["src_begin"]:w["src_end"]].decode("utf-8", "replace")
            i = text.find(written, at) if written else -1
            if i < 0:
                i, written = at, ""
            spans.append((i, i + len(written)))
            at = max(at, i)
        for k, w in enumerate(inside):
            start = w["start_s"]
            end = inside[k + 1]["start_s"] if k + 1 < len(inside) else b
            i, j = spans[k]
            line = (f"{{\\c{ass_colour(PEARL)}}}{esc(text[:i])}{{\\c{ass_colour(EMERALD)}}}{esc(text[i:j])}"
                    f"{{\\c{ass_colour(ZINC)}}}{esc(text[j:])}")
            if end > start:
                events.append(f"Dialogue: 0,{stamp(start)},{stamp(end)},Cue,,0,0,0,,{line}")
        if not inside:
            events.append(f"Dialogue: 0,{stamp(a)},{stamp(b)},Cue,,0,0,0,,{esc(text)}")

    note = f"BloodTTS caption preview · {doc['language']} · {doc.get('backend', doc['engine'])}"
    events.append(f"Dialogue: 1,{stamp(0)},{stamp(doc['seconds'])},Note,,0,0,0,,{esc(note)}")
    if doc["stub"]:
        events.append(f"Dialogue: 1,{stamp(0)},{stamp(doc['seconds'])},Warn,,0,0,0,,STAND-IN AUDIO: TONES, NOT SPEECH")
    margin = round(width * 0.09)
    ass = f"""[Script Info]
ScriptType: v4.00+
PlayResX: {width}
PlayResY: {height}
WrapStyle: 0

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, OutlineColour, BackColour, Bold, Italic, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV
Style: Cue,Inter,{font},{ass_colour(ZINC)},{ass_colour(VOID)},{ass_colour(VOID)},-1,0,1,0,0,5,{margin},{margin},0
Style: Note,Inter,{round(font * 0.36)},{ass_colour(ZINC)},{ass_colour(VOID)},{ass_colour(VOID)},0,0,1,0,0,1,{margin},{margin},{round(height * 0.06)}
Style: Warn,Inter,{round(font * 0.36)},{ass_colour(EMERALD)},{ass_colour(VOID)},{ass_colour(VOID)},-1,0,1,0,0,3,{margin},{margin},{round(height * 0.06)}

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
""" + "\n".join(events) + "\n"
    ass_path = out.with_suffix(".ass")
    ass_path.write_text(ass, encoding="utf-8")
    filt = f"ass={str(ass_path).replace(':', chr(92) + ':')}"
    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "lavfi", "-i", f"color=c=0x{VOID}:s={width}x{height}:r=30",
           "-i", str(folder / "narration.wav"), "-vf", filt, "-t", f"{doc['seconds']:.3f}",
           "-c:v", "libx264", "-pix_fmt", "yuv420p", "-preset", "veryfast", "-crf", "20", "-c:a", "aac", "-b:a", "128k",
           "-movflags", "+faststart", str(out)]
    subprocess.run(cmd, check=True)
    print(f"{out}  {doc['seconds']:.1f} s  {len(events)} caption events" + ("  [stand-in audio]" if doc["stub"] else ""))


if __name__ == "__main__":
    main()
