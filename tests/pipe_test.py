#!/usr/bin/env python3
"""bloodtts pipe, driven as a voice agent would: python3 tests/pipe_test.py [program]. Uses BLOODTTS_MODELS and friends."""
import json, os, select, subprocess, sys, time, wave

prog = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "../dist/bloodtts")
passed = failed = 0


def ok(what, good, seen=""):
    global passed, failed
    if good: passed += 1
    else: failed += 1; print("FAIL", what, seen)


class Pipe:
    def __init__(self, *args):
        self.p = subprocess.Popen([prog, "pipe", *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.ready = json.loads(self.p.stdout.readline() or b"{}")

    def send(self, line): self.p.stdin.write(line if isinstance(line, bytes) else (json.dumps(line, ensure_ascii=False) + "\n").encode()); self.p.stdin.flush()

    def message(self):
        m = json.loads(self.p.stdout.readline())
        return m, (self.p.stdout.read(m["pcm"]) if "pcm" in m else b"")

    def rest(self):
        """All the sound, and the line that ends the request."""
        pcm = b""
        while True:
            m, b = self.message()
            if "pcm" not in m: return pcm, m
            pcm += b


line, long = "Hello there. How can I help?", " ".join(["Every industry has problems worth solving."] * 12)
p = Pipe()
ok("says it is ready", p.ready.get("ready") and p.ready["sample_rate"] == 24000 and p.ready["voice"] == "arthur", p.ready)
p.send({"text": line}); pcm, end = p.rest()
ok("ends with done and the words", end.get("done") and [w[0].strip(".?") for w in end["words"]] == ["Hello", "there", "How", "can", "I", "help"], end)
ok("the sound is as long as it says", abs(len(pcm) / 48000 - end["seconds"]) < 0.001, (len(pcm), end["seconds"]))
ok("words are in order and inside the sound", all(0 <= a <= b <= end["seconds"] + 0.05 for _, a, b in end["words"]) and end["words"] == sorted(end["words"], key=lambda w: w[1]))
out = os.path.join(os.environ.get("TMPDIR", "/tmp"), f"pipe-test-{os.getpid()}")
subprocess.run([prog, "speak", "--text", line, "--out", out], check=True, stderr=subprocess.DEVNULL)
with wave.open(out + ".wav") as w: ok("the same samples as bloodtts speak", w.readframes(w.getnframes()) == pcm)
for ext in ("wav", "words.json", "srt", "cues.blood"): os.unlink(f"{out}.{ext}")
p.send({"text": line, "seed": 1}); ok("the same again on the open model", p.rest()[0] == pcm)

p.send({"text": "Welcome to {CAI|C A I} today."}); _, end = p.rest()
ok("one entry for a word said another way", [w[0].strip(".") for w in end["words"]] == ["Welcome", "to", "CAI", "today"], end)

p.send({"text": long}); m, first = p.message(); ok("sound comes before the end", "pcm" in m, m)
t = time.time(); p.send(b"\n"); rest, end = p.rest()
ok("an empty line stops it", end == {"stopped": True}, end)
ok("and soon", time.time() - t < 1 and len(rest) < 48000 * 3, (time.time() - t, len(rest)))
p.send({"text": line}); pcm2, end = p.rest(); ok("the model is still open after a stop", end.get("done") and pcm2 == pcm, end)
p.send({"text": long}); p.message(); p.send({"text": line}); _, a = p.rest(); pcm3, b = p.rest()
ok("a new request replaces the one being spoken", a == {"stopped": True} and b.get("done") and pcm3 == pcm, (a, b))
p.send((json.dumps({"text": long}) + "\n" + json.dumps({"text": line}) + "\n").encode()); a, b = p.rest()[1], p.rest()[1]
ok("of two sent together the later is spoken", a == {"stopped": True} and b.get("done") and len(b["words"]) == 6, (a, b))
p.send(b"\n\n"); time.sleep(0.1); ok("empty lines between requests say nothing", not select.select([p.p.stdout], [], [], 0)[0])
for bad in (b"hello\n", b'{"txt": "x"}\n', b'{"text": ""}\n', b'{"text": 5}\n'):
    p.send(bad); _, end = p.rest(); ok(f"refuses {bad!r} and stays open", "error" in end, end)
p.send({"text": line}); ok("still speaks after refusals", p.rest()[1].get("done"))
p.send({"text": line}); p.p.stdin.close(); ok("finishes the last request when input closes", p.rest()[1].get("done")); ok("then exits 0", p.p.wait(10) == 0, p.p.returncode)

p = Pipe("--lang", "fr"); p.send({"text": "Ça va ? Très bien, merci."}); _, end = p.rest()
ok("French, with its own voice and accents", p.ready["voice"] == "camille" and "".join(w[0] for w in end["words"]).startswith("Çava"), (p.ready, end))
p.send({"text": long}); p.message(); p.p.stdout.close(); ok("stops and exits when the listener goes away", p.p.wait(20) is not None); p.p.stdin.close()
print(f"{passed} passed, {failed} failed"); sys.exit(failed > 0)
