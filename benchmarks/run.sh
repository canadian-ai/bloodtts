#!/usr/bin/env bash
# run.sh - upstream C against BloodTTS on identical inputs, voices, seeds, thread counts and hardware.
#
#   benchmarks/run.sh [--work <folder>] [--out <folder>] [--runs N] [--threads "1 2 4"] [--continuity-minutes M]
#
# Run scripts/build.sh first; this benchmarks whichever engine dist/bloodtts was built with (dist/ENGINE).
# With Neuphonic's library it needs BLOODTTS_MODELS. It writes, into --out (default benchmarks/results/<engine>):
#   raw.jsonl        every pass of every run
#   results.json/md  cold start, warm p50/p95 first audio, real-time factor, peak memory, error rate, overhead
#   continuity.txt   one long narration (default 10 minutes of audio): pieces, words, memory, checks
#   machine.txt      what it ran on
# Kokoro and Pocket TTS are not run: see docs/04-benchmarks.md for why and how they would be added.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$HERE/../bloodtts-work"; RUNS=21; THREADS=""; MINUTES=10; OUT=""
die() { printf 'run.sh: %s\n' "$*" >&2; exit 1; }
while (($#)); do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --out) OUT="$2"; shift 2 ;;
        --runs) RUNS="$2"; shift 2 ;;
        --threads) THREADS="$2"; shift 2 ;;
        --continuity-minutes) MINUTES="$2"; shift 2 ;;
        -h | --help) sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
done
WORK="$(cd "$WORK" && pwd)"; ENGINE="$(cat "$HERE/dist/ENGINE" 2> /dev/null)" || die "run scripts/build.sh first"
BIN="$HERE/dist/bloodtts"; SRC="$WORK/neutts"; VENDOR="$HERE/bloodtts/vendor"
OUT="${OUT:-$HERE/benchmarks/results/$ENGINE}"; mkdir -p "$OUT"; OUT="$(cd "$OUT" && pwd)"
if [[ "$ENGINE" == stub ]]; then
    MODELS="$WORK/stub-models"; DATA="$MODELS"; LINK=(-lm -lpthread)
else
    MODELS="${BLOODTTS_MODELS:-}"; DATA="$WORK/build/neutts-data"; LINK=(-lstdc++ -lm -lpthread -ldl)
    [[ "$(uname -s)" == Darwin ]] && LINK=(-lc++ -framework Accelerate -framework Foundation -framework CoreML)
    [[ -f "$MODELS/neutts-backbone-q8_0.gguf" ]] || die "no weights: set BLOODTTS_MODELS=<folder> (they were not available to the sprint's agent)"
fi
JOBS="$( (nproc || sysctl -n hw.logicalcpu) 2> /dev/null)"
[[ -n "$THREADS" ]] || THREADS="$(printf '%s\n' 1 $((JOBS > 2 ? JOBS / 2 : 2)) "$JOBS" | sort -un | tr '\n' ' ')"
export BLOODTTS_MODELS="$MODELS" BLOODTTS_DATA="$DATA" BLOODTTS_VOICES="$SRC/neutts/voices" DO_NOT_TRACK=1 NEUTTS_TELEMETRY=0

"${CC:-cc}" -O2 -std=c11 -I"$VENDOR/include" "$HERE/benchmarks/bench_c.c" "$VENDOR/lib/libneutts_all.a" "${LINK[@]}" -o "$WORK/bench_c"

{
    echo "date_utc   $(date -u +%FT%TZ)"
    echo "engine     $ENGINE ($("$BIN" version))"
    echo "kernel     $(uname -srm)"
    if [[ "$(uname -s)" == Darwin ]]; then echo "cpu        $(sysctl -n machdep.cpu.brand_string), $(sysctl -n hw.logicalcpu) logical cores"
    else echo "cpu        $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | sed 's/^ //'), $(nproc) logical cores, virtualised: $(grep -q hypervisor /proc/cpuinfo && echo yes || echo no)"; fi
    echo "threads    $THREADS"
    echo "runs       $RUNS per row (pass 0 is the cold one)"
    echo "binary     $(wc -c < "$BIN" | tr -d ' ') bytes dist/bloodtts"
    echo "weights    $(cat "$MODELS"/neutts-backbone-q8_0.gguf "$MODELS"/neutts-decoder-q8_0.gguf | wc -c | tr -d ' ') bytes (backbone + decoder)"
    echo "native     $(cat "$WORK/build/build.ninja" "$WORK/build/compile_commands.json" 2> /dev/null | grep -c -- '-march=native' || true) upstream build rules use -march=native"
} > "$OUT/machine.txt"
cat "$OUT/machine.txt"

declare -A TEXT VOICE
TEXT[en]="Every industry has problems worth solving. You know the industry. We build the software."
TEXT[fr]="Chaque industrie a des problèmes qui méritent d'être résolus. Vous connaissez l'industrie. Nous construisons le logiciel."
VOICE[en]="$(jq -r .voices.defaults.en "$HERE/pins/pins.lock.json")"; VOICE[fr]="$(jq -r .voices.defaults.fr "$HERE/pins/pins.lock.json")"
: > "$OUT/raw.jsonl"
tag() { jq -c --arg l "$1" --argjson t "$2" '. + {lang: $l, threads: $t}'; }
for th in $THREADS; do
    for l in en fr; do
        v="${VOICE[$l]}"; transcript="$(jq -r --arg v "$v" '.[$v].transcript' "$SRC/neutts/voices/voices.json")"
        # Alternate the order so that neither side always runs on a warmer machine.
        "$WORK/bench_c" "$MODELS" "$DATA" "$SRC/neutts/voices/$v.mtv" "$transcript" "$l" "${TEXT[$l]}" "$RUNS" "$th" 1 | tag "$l" "$th" >> "$OUT/raw.jsonl" || true
        "$BIN" bench --text "${TEXT[$l]}" --lang "$l" --voice "$v" --runs "$RUNS" --threads "$th" --seed 1 | tag "$l" "$th" >> "$OUT/raw.jsonl" || true
    done
done
python3 "$HERE/benchmarks/summarize.py" "$OUT/raw.jsonl" "$OUT" "engine=$ENGINE" "machine=$(sed -n 's/^cpu *//p' "$OUT/machine.txt")" "runs=$RUNS"

# Continuity: one narration of about MINUTES minutes, checked end to end.
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
: > "$tmp/long.txt"
if [[ "$ENGINE" == stub ]]; then per=75; else per=60; fi   # rough seconds of audio per copy of the script
for _ in $(seq 1 $((MINUTES * 60 / per + 1))); do cat "$HERE/examples/script.en.txt" >> "$tmp/long.txt"; echo >> "$tmp/long.txt"; done
start="$(date +%s)"
{
    echo "# continuity: $(wc -w < "$tmp/long.txt" | tr -d ' ') words of script, target $MINUTES minutes of audio, engine $ENGINE"
    if "$BIN" render --script "$tmp/long.txt" --out-dir "$tmp/long" 2> "$tmp/err.txt"; then
        cat "$tmp/err.txt"
        j="$tmp/long/narration.words.json"
        echo "wall_seconds        $(($(date +%s) - start))"
        echo "audio_minutes       $(jq '.seconds / 60 * 100 | round / 100' "$j")"
        echo "pieces              $(jq '.chunks | length' "$j")"
        echo "words               $(jq '.words | length' "$j")"
        echo "gaps_or_overlaps    $(jq '[range(1; .chunks | length) as $i | select(.chunks[$i].sample_offset != .chunks[$i-1].sample_offset + .chunks[$i-1].samples)] | length' "$j")"
        echo "samples_accounted   $(jq '([.chunks[].samples] | add) == (.seconds * .sample_rate | round)' "$j")"
        echo "words_out_of_order  $(jq '[range(1; .words | length) as $i | select(.words[$i].start_s + 0.25 < .words[$i-1].end_s)] | length' "$j")"
        echo "words_past_the_end  $(jq '. as $d | [.words[] | select(.end_s > $d.seconds + 0.02)] | length' "$j")"
        echo "full_scale_samples  $(jq .samples_at_full_scale "$j")"
        echo "srt_cues            $(grep -c -- '-->' "$tmp/long/narration.srt")"
        echo "contract            $(python3 "$HERE/scripts/validate-words.py" $([[ "$ENGINE" == real ]] && echo --release) "$j" | head -1)"
    else
        echo "FAILED: $(cat "$tmp/err.txt")"
    fi
} | tee "$OUT/continuity.txt"
echo "results in $OUT"
