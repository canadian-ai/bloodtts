#!/usr/bin/env python3
"""summarize.py - turn benchmarks/run.sh's raw JSON lines into results.json and results.md.

    python3 benchmarks/summarize.py <raw.jsonl> <out-folder> [--context key=value ...]

Per implementation (c, bloodtts), language and thread count: cold first audio (pass 0), warm p50 and p95 first
audio and real-time factor (passes 1..), peak memory, model-open time, error rate, and how far the last word's end
is from the end of the audio. Then BloodTTS's overhead over C on the warm medians. It reports what is in the file
and nothing else: with fewer than 5 warm passes it prints the numbers and says the percentiles are not reliable.
"""
import json
import statistics
import sys
from collections import defaultdict
from pathlib import Path


def pct(values, q):
    if not values:
        return None
    values = sorted(values)
    k = (len(values) - 1) * q
    lo, hi = int(k), min(int(k) + 1, len(values) - 1)
    return values[lo] + (values[hi] - values[lo]) * (k - lo)


def main():
    raw, out = Path(sys.argv[1]), Path(sys.argv[2])
    context = dict(a.split("=", 1) for a in sys.argv[3:] if "=" in a and not a.startswith("--"))
    groups = defaultdict(lambda: {"passes": [], "summary": None})
    for line in raw.read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        row = json.loads(line)
        key = (row["impl"], row["lang"], row["threads"])
        if row.get("summary"):
            groups[key]["summary"] = row
        else:
            groups[key]["passes"].append(row)

    rows = []
    for (impl, lang, threads), g in sorted(groups.items()):
        ok = [p for p in g["passes"] if p.get("ok")]
        warm = ok[1:]
        s = g["summary"] or {}
        rtf = [p["engine_ms"] / 1000 / p["seconds"] for p in warm if p["seconds"] > 0]
        rows.append({
            "impl": impl, "lang": lang, "threads": threads, "stub": s.get("stub"),
            "passes": len(g["passes"]), "failed": len(g["passes"]) - len(ok),
            "error_rate": (len(g["passes"]) - len(ok)) / len(g["passes"]) if g["passes"] else None,
            "open_ms": s.get("open_ms"), "peak_rss_mb": round(s["peak_rss_kb"] / 1024, 1) if s.get("peak_rss_kb") else None,
            "cold_first_audio_ms": ok[0]["first_audio_ms"] if ok else None,
            "warm_first_audio_p50_ms": pct([p["first_audio_ms"] for p in warm], 0.5),
            "warm_first_audio_p95_ms": pct([p["first_audio_ms"] for p in warm], 0.95),
            "warm_wall_p50_ms": pct([p["wall_ms"] for p in warm], 0.5),
            "warm_rtf_p50": pct(rtf, 0.5), "warm_rtf_p95": pct(rtf, 0.95),
            "audio_seconds": statistics.median([p["seconds"] for p in ok]) if ok else None,
            "caption_tail_s": max((abs(p["seconds"] - p["last_word_end_s"]) for p in ok), default=None),
            "warm_passes": len(warm),
        })

    overhead = []
    by = {(r["impl"], r["lang"], r["threads"]): r for r in rows}
    for (impl, lang, threads), r in by.items():
        c = by.get(("c", lang, threads))
        if impl != "bloodtts" or not c or not c["warm_wall_p50_ms"] or not r["warm_wall_p50_ms"]:
            continue
        extra = r["warm_wall_p50_ms"] - c["warm_wall_p50_ms"]
        overhead.append({"lang": lang, "threads": threads, "c_ms": c["warm_wall_p50_ms"], "bloodtts_ms": r["warm_wall_p50_ms"],
                         "extra_ms": extra, "overhead_pct": 100 * extra / c["warm_wall_p50_ms"],
                         "extra_ms_per_audio_second": extra / r["audio_seconds"] if r["audio_seconds"] else None})

    stub = any(r["stub"] for r in rows)
    out.mkdir(parents=True, exist_ok=True)
    (out / "results.json").write_text(json.dumps({"context": context, "stub": stub, "rows": rows, "overhead": overhead}, indent=2) + "\n")

    def f(x, d=1):
        return "n/a" if x is None else f"{x:.{d}f}"

    md = ["# Benchmark results", ""]
    if stub:
        md += ["> **Stand-in engine.** These rows time the tone generator, not a speech model. They say nothing about",
               "> NeuTTS's speed or quality. The only meaningful figure is the binding's cost in milliseconds per call.", ""]
    md += [f"- {k}: {v}" for k, v in context.items()] + [""]
    md += ["| impl | lang | threads | passes | failed | open ms | cold first audio ms | warm first audio p50 / p95 ms | warm RTF p50 / p95 | peak RSS MB | caption tail s |",
           "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |"]
    for r in rows:
        md.append(f"| {r['impl']} | {r['lang']} | {r['threads']} | {r['passes']} | {r['failed']} | {f(r['open_ms'])} | {f(r['cold_first_audio_ms'], 2)} | "
                  f"{f(r['warm_first_audio_p50_ms'], 2)} / {f(r['warm_first_audio_p95_ms'], 2)} | {f(r['warm_rtf_p50'], 4)} / {f(r['warm_rtf_p95'], 4)} | "
                  f"{f(r['peak_rss_mb'])} | {f(r['caption_tail_s'], 3)} |")
    md += ["", "## BloodTTS over upstream C (warm median wall time per pass)", "",
           "| lang | threads | C ms | BloodTTS ms | extra ms | overhead % | extra ms per second of audio |", "| --- | --- | --- | --- | --- | --- | --- |"]
    for o in overhead:
        md.append(f"| {o['lang']} | {o['threads']} | {f(o['c_ms'], 3)} | {f(o['bloodtts_ms'], 3)} | {f(o['extra_ms'], 3)} | {f(o['overhead_pct'])} | {f(o['extra_ms_per_audio_second'], 3)} |")
    if stub:
        md += ["", "With the stand-in engine the C baseline is a few milliseconds, so the percentage is not the figure the 5% target",
               "is about. Read the extra milliseconds: that is what the bindings add to a real call, whatever the model costs."]
    if any(r["warm_passes"] < 5 for r in rows):
        md += ["", "Fewer than 5 warm passes in some rows: the percentiles there are not reliable."]
    md += ["", "Caption tail: the largest gap between the end of the last word and the end of the audio. Word times and audio",
           "come from the same calls, so there is no drift to accumulate; this shows trailing silence only.", ""]
    (out / "results.md").write_text("\n".join(md))
    print("\n".join(md))


if __name__ == "__main__":
    main()
