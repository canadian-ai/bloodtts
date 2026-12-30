#!/usr/bin/env python3
"""compare_kokoro.py - BloodTTS beside Kokoro on ONNX Runtime, the pair a Pipecat user chooses between.

    python3 benchmarks/compare_kokoro.py <bloodtts|kokoro|kokoro-int8> <en|fr> <threads> [--passes 8] >> raw.jsonl
    python3 benchmarks/compare_kokoro.py table raw.jsonl

Each run is one process with one open model, so peak memory is that engine's own. Both speak the same three sentences,
each a request of its own, as Pipecat sends them. The first pass is thrown away. `first audio` is when the caller could
start hearing: BloodTTS sends sound while it speaks, kokoro-onnx hands over each sentence when all of it is made.

Needs kokoro-onnx and its model files (~/.cache/pipecat/kokoro-onnx, where Pipecat's own service puts them), and for
BloodTTS the environment that `bloodtts` reads. The two are different models: this compares cost, not how they sound.
"""
import json
import os
import resource
import statistics
import subprocess
import sys
import time

TEXT = {
    "en": ["Every industry has problems worth solving.", "You know the industry, and we build the software.",
           "What they often lack is a team to design it, build it, and keep it running."],
    "fr": ["Chaque industrie a des problèmes qui valent la peine d'être résolus.", "Vous connaissez l'industrie, et nous construisons le logiciel.",
           "Ce qui manque souvent, c'est une équipe pour le concevoir, le bâtir et le faire vivre."],
}


def bloodtts(lang, threads):
    prog = os.environ.get("BLOODTTS", os.path.join(os.path.dirname(__file__), "../dist/bloodtts"))
    p = subprocess.Popen([prog, "pipe", "--lang", lang, "--threads", str(threads)], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    ready = json.loads(p.stdout.readline())

    def speak(text):
        p.stdin.write(json.dumps({"text": text}).encode() + b"\n")
        p.stdin.flush()
        while True:
            m = json.loads(p.stdout.readline())
            if "pcm" not in m:
                assert m.get("done"), m
                return
            yield len(p.stdout.read(m["pcm"])) / 48000

    def peak():
        p.stdin.close()
        p.wait()
        return resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss

    return speak, peak, {"stub": ready["stub"], "voice": ready["voice"]}


def kokoro(lang, threads, name):
    import onnxruntime as ort
    from kokoro_onnx import Kokoro

    home = os.path.expanduser("~/.cache/pipecat/kokoro-onnx/")
    options = ort.SessionOptions()
    options.intra_op_num_threads = threads
    k = Kokoro.from_session(ort.InferenceSession(home + name, options, providers=["CPUExecutionProvider"]), home + "voices-v1.0.bin")
    voice, code = {"en": ("af_heart", "en-us"), "fr": ("ff_siwis", "fr-fr")}[lang]

    def speak(text):
        samples, rate = k.create(text, voice=voice, lang=code)
        yield len(samples) / rate

    return speak, lambda: resource.getrusage(resource.RUSAGE_SELF).ru_maxrss, {"voice": voice, "onnxruntime": ort.__version__}


def run(engine, lang, threads, passes):
    t0 = time.perf_counter()
    speak, peak, about = bloodtts(lang, threads) if engine == "bloodtts" else kokoro(
        lang, threads, "kokoro-v1.0.int8.onnx" if engine == "kokoro-int8" else "kokoro-v1.0.onnx")
    opened = time.perf_counter() - t0
    first, rtf = [], []
    for i in range(passes + 1):
        for text in TEXT[lang]:
            t, heard, sound = time.perf_counter(), None, 0.0
            for s in speak(text):
                heard = heard or time.perf_counter() - t
                sound += s
            if i:
                first.append(heard * 1000)
                rtf.append((time.perf_counter() - t) / sound)
    q = lambda v, p: statistics.quantiles(v, n=100, method="inclusive")[p - 1]
    print(json.dumps({"engine": engine, "lang": lang, "threads": threads, **about, "requests": len(rtf), "open_s": round(opened, 2),
                      "first_p50_ms": round(q(first, 50)), "first_p95_ms": round(q(first, 95)), "rtf_p50": round(q(rtf, 50), 3),
                      "rtf_p95": round(q(rtf, 95), 3), "peak_mb": round(peak() / 1024)}))


def table(path):
    names = {"bloodtts": "BloodTTS", "kokoro": "Kokoro, ONNX Runtime", "kokoro-int8": "Kokoro int8, ONNX Runtime"}
    print("| Language | Threads | Engine | First audio p50 / p95 | Real-time factor p50 / p95 | Opens in | Peak memory |\n| --- | --- | --- | --- | --- | --- | --- |")
    for r in sorted(map(json.loads, open(path)), key=lambda r: (r["lang"], r["threads"], list(names).index(r["engine"]))):
        print(f"| {({'en': 'English', 'fr': 'French'})[r['lang']]} | {r['threads']} | {names[r['engine']]} | {r['first_p50_ms']} / {r['first_p95_ms']} ms "
              f"| {r['rtf_p50']} / {r['rtf_p95']} | {r['open_s']} s | {r['peak_mb']} MB |")


if sys.argv[1] == "table":
    table(sys.argv[2])
else:
    run(sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[sys.argv.index("--passes") + 1]) if "--passes" in sys.argv else 8)
