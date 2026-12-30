#!/usr/bin/env bash
# repro-upstream.sh - build Neuphonic's own C example at the pinned commit and record the evidence.
#
#   scripts/repro-upstream.sh [--work <folder>] [--models <folder>] [--evidence <folder>] [--threads "1 2 4"]
#
# What it does, in order:
#   1. Clones neuphonic/neutts at the commit in pins/pins.lock.json (and its ggml submodule), and checks both.
#   2. Records the machine: OS, CPU model, CPU flags, cores, memory, compilers.
#   3. Builds runtime/ (the `neutts` tool and libneutts) with telemetry compiled out, and times it.
#   4. Builds probe/words_probe.c against the same library. If it doesn't build or run, the script stops.
#   5. With --models: checks the weights against the pins or upstream's SHA256SUMS (no checksum, no run), times
#      one English and one French line per thread count, then writes <lang>.wav and <lang>.words.json from one
#      call each and checks them against the captions contract. Any failure stops the script with an error.
#      Without --models: records that the run is blocked and exits 3. Stub fixtures stand in (fixtures/stub).
#
# It never downloads weights and never reads a Hugging Face token. Weights stay outside the repository.
# Everything it writes goes to --work (default: ../bloodtts-work) and --evidence (default: evidence/01).
set -euo pipefail

HERE="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$HERE/../bloodtts-work"
EVID="$HERE/evidence/01"
MODELS=""
THREADS=""
die() { printf 'repro-upstream.sh: %s\n' "$*" >&2; exit 1; }
while (($#)); do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --models) MODELS="$2"; shift 2 ;;
        --evidence) EVID="$2"; shift 2 ;;
        --threads) THREADS="$2"; shift 2 ;;
        -h | --help) sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
done
for tool in git cmake jq; do command -v "$tool" > /dev/null || die "needs $tool"; done
PINS="$HERE/pins/pins.lock.json"
pin() { jq -er "$1" "$PINS"; }
sha256() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64; }
now_ms() { python3 -c 'import time; print(int(time.time()*1000))' 2> /dev/null || echo $(($(date +%s) * 1000)); }

mkdir -p "$WORK" "$EVID"
WORK="$(cd "$WORK" && pwd)"; EVID="$(cd "$EVID" && pwd)"
SRC="$WORK/neutts"; BUILD="$WORK/build"; OUT="$WORK/out"; LOGS="$WORK/logs"
mkdir -p "$LOGS"   # full build logs stay here; the evidence folder gets the short record
NEUTTS_COMMIT="$(pin .neutts.commit)"; GGML_COMMIT="$(pin .neutts.build_deps.ggml.commit)"

# 1. Sources at the pins.
if [[ ! -d "$SRC/.git" ]]; then git clone -q "$(pin .neutts.repo)" "$SRC"; fi
git -C "$SRC" fetch -q origin "$NEUTTS_COMMIT" 2> /dev/null || true
git -C "$SRC" checkout -q --detach "$NEUTTS_COMMIT"
git -C "$SRC" submodule update -q --init --force
[[ "$(git -C "$SRC" rev-parse HEAD)" == "$NEUTTS_COMMIT" ]] || die "neutts is not at the pinned commit"
[[ "$(git -C "$SRC/runtime/third_party/ggml" rev-parse HEAD)" == "$GGML_COMMIT" ]] || die "ggml is not at the pinned commit"
[[ -z "$(git -C "$SRC" status --porcelain)" ]] || die "the neutts checkout has local changes: this run must build it unmodified"
{
    echo "neutts   $(git -C "$SRC" rev-parse HEAD)  runtime $(cat "$SRC/runtime/VERSION")"
    echo "ggml     $(git -C "$SRC/runtime/third_party/ggml" rev-parse HEAD)"
    echo "sha256   $(sha256 "$SRC/LICENSE")  LICENSE"
    echo "sha256   $(sha256 "$SRC/runtime/LICENSE")  runtime/LICENSE"
    echo "sha256   $(sha256 "$SRC/runtime/include/neutts.h")  runtime/include/neutts.h"
    echo "sha256   $(sha256 "$SRC/THIRD_PARTY_NOTICES.md")  THIRD_PARTY_NOTICES.md"
    echo "sha256   $(sha256 "$SRC/runtime/THIRD_PARTY_NOTICES.md")  runtime/THIRD_PARTY_NOTICES.md"
    for v in $(jq -r '.voices.sha256 | keys[]' "$PINS"); do
        got="$(sha256 "$SRC/neutts/voices/$v")"
        [[ "$got" == "$(jq -r --arg v "$v" '.voices.sha256[$v]' "$PINS")" ]] || die "voice $v does not match its pin"
        echo "sha256   $got  neutts/voices/$v (matches pin)"
    done
} > "$EVID/upstream-hashes.txt"

# 2. The machine.
CC_BIN="${CC:-$(command -v clang || command -v cc)}"; CXX_BIN="${CXX:-$(command -v clang++ || command -v c++)}"
{
    echo "date_utc     $(date -u +%FT%TZ)"
    echo "kernel       $(uname -srm | sed -E 's/^(Linux [0-9.]+)[^ ]*/\1/')"
    if [[ -r /etc/os-release ]]; then echo "os           $(. /etc/os-release; echo "$PRETTY_NAME")"; fi
    if [[ "$(uname -s)" == Darwin ]]; then
        echo "os           macOS $(sw_vers -productVersion)"
        echo "cpu_model    $(sysctl -n machdep.cpu.brand_string)"
        echo "cores        $(sysctl -n hw.physicalcpu) physical, $(sysctl -n hw.logicalcpu) logical"
        echo "memory       $(($(sysctl -n hw.memsize) / 1073741824)) GB"
        echo "cpu_flags    $(sysctl -n machdep.cpu.features machdep.cpu.leaf7_features 2> /dev/null | tr '\n' ' ')$(sysctl -a 2> /dev/null | awk -F'[.:]' '/hw.optional.arm.FEAT_(DotProd|FP16|I8MM|SME|BF16)/ && $NF+0==1 {printf "%s ", $4}')"
    else
        echo "cpu_model    $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | sed 's/^ //')"
        echo "cores        $(nproc) logical"
        echo "memory       $(awk '/MemTotal/ {printf "%.1f GB", $2/1048576}' /proc/meminfo)"
        echo "cpu_flags    $(grep -m1 -E '^(flags|Features)' /proc/cpuinfo | cut -d: -f2- | tr ' ' '\n' | grep -E '^(sse4_2|avx|avx2|fma|f16c|bmi2|avx_vnni|avx512[a-z0-9_]*|asimddp|fphp|asimdhp|i8mm|sve|sve2|sme)$' | sort -u | tr '\n' ' ')"
        echo "virtualised  $(grep -q hypervisor /proc/cpuinfo && echo yes || echo no)"
    fi
    echo "cc           $("$CC_BIN" --version | head -1)"
    echo "cxx          $("$CXX_BIN" --version | head -1)"
    echo "cmake        $(cmake --version | head -1)"
    echo "generator    $(command -v ninja > /dev/null && echo Ninja || echo 'Unix Makefiles')"
} > "$EVID/environment.txt"

# 3. Build, timed. Telemetry is compiled out (NEUTTS_TELEMETRY_DEFAULT=-1), so nothing can be sent.
GEN=(); command -v ninja > /dev/null && GEN=(-G Ninja)
COLD=yes; [[ ! -e "$BUILD/CMakeCache.txt" ]] || COLD=no
JOBS="$( (nproc || sysctl -n hw.logicalcpu) 2> /dev/null)"
t0="$(now_ms)"
cmake -S "$SRC/runtime" -B "$BUILD" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$CC_BIN" \
    -DCMAKE_CXX_COMPILER="$CXX_BIN" -DNEUTTS_TELEMETRY_DEFAULT=-1 -DNEUTTS_JAPANESE=OFF > "$LOGS/build-configure.log" 2>&1 ||
    { tail -20 "$LOGS/build-configure.log" >&2; die "configure failed: $LOGS/build-configure.log"; }
t1="$(now_ms)"
cmake --build "$BUILD" -j "$JOBS" > "$LOGS/build-compile.log" 2>&1 ||
    { tail -30 "$LOGS/build-compile.log" >&2; die "build failed: $LOGS/build-compile.log"; }
t2="$(now_ms)"
BIN="$BUILD/neutts"; [[ -x "$BIN" ]] || die "the build made no $BIN"
LIB="$(find "$BUILD" -maxdepth 2 -name 'libneutts.*' | head -1)"

# 4. The word-timing probe, linked against the same static libraries.
PROBE="$BUILD/words_probe"
LIBS="$(find "$BUILD" -name '*.a' | sort | tr '\n' ' ')"
if [[ "$(uname -s)" == Darwin ]]; then
    LINK=($LIBS -framework Accelerate -framework Foundation -framework CoreML)
else
    LINK=(-Wl,--start-group $LIBS -Wl,--end-group -lpthread -lm -ldl)
fi
# A probe that doesn't build stops the run: without it there are no captions to check.
"$CC_BIN" -O2 -std=c11 -Wall -Wextra -Werror -I"$SRC/runtime/include" -c "$HERE/probe/words_probe.c" -o "$BUILD/words_probe.o" 2> "$LOGS/probe-build.log" ||
    { tail -20 "$LOGS/probe-build.log" >&2; die "the word-timing probe doesn't compile: $LOGS/probe-build.log"; }
"$CXX_BIN" "$BUILD/words_probe.o" "${LINK[@]}" -o "$PROBE" 2>> "$LOGS/probe-build.log" ||
    { tail -20 "$LOGS/probe-build.log" >&2; die "the word-timing probe doesn't link: $LOGS/probe-build.log"; }
probe_info="$("$PROBE" --info)" || die "the word-timing probe doesn't run"
[[ "$probe_info" == *"neutts_telemetry_enabled=0"* ]] || die "telemetry is not off in this build: $probe_info"

# Ninja prints "[12/662] ...", Make prints "[ 12%] Building ...". Count whichever this build used.
STEPS="$(grep -cE '^\[[0-9]+/[0-9]+\]|^\[ *[0-9]+%\] (Building|Linking|Generating)' "$LOGS/build-compile.log" || true)"
{
    echo "configure_ms   $((t1 - t0))   (0 work if already configured; first run also fetches ICU 78.3's sources)"
    echo "compile_ms     $((t2 - t1))   (-j $JOBS; first run builds the trimmed ICU, ggml and the runtime; a re-run is incremental)"
    echo "build_steps    $STEPS"
    echo "build_kind     $([[ "$COLD" == yes ]] && echo 'cold (from an empty build folder)' || echo 'incremental: the timings above are NOT a full build; delete the build folder to measure one')"
    echo "warnings       $(grep -c 'warning:' "$LOGS/build-compile.log" || true) lines, $(grep 'warning:' "$LOGS/build-compile.log" | sed 's/.*warning: //' | sort -u | wc -l | tr -d ' ') distinct"
    echo "march_native   $(grep -c -- '-march=native' "$BUILD/build.ninja" 2> /dev/null || grep -rc -- '-march=native' "$BUILD/compile_commands.json" 2> /dev/null || echo '?') build rules use -march=native (ggml's GGML_NATIVE default off Apple): this binary is tuned to THIS CPU"
    echo "neutts_version $("$BIN" --version 2>&1 | head -1)"
    echo "binary_bytes   $(wc -c < "$BIN" | tr -d ' ')  $(basename "$BIN")"
    echo "binary_sha256  $(sha256 "$BIN")"
    [[ -z "$LIB" ]] || echo "library        $(basename "$LIB") $(wc -c < "$LIB" | tr -d ' ') bytes"
    echo "data_dir       $(find "$BUILD/neutts-data" -type f 2> /dev/null | wc -l | tr -d ' ') files, $(du -sk "$BUILD/neutts-data" 2> /dev/null | cut -f1) KB"
    echo "words_probe    built, linked against libneutts, and runs"
    echo "probe_info     $probe_info"
    echo "telemetry_url_string_in_binary  $(grep -c -a 'neutts-telemetry' "$BIN" || true)  (the endpoint text is compiled in either way; neutts_telemetry_enabled above is what decides)"
} > "$EVID/build-result.txt"
cat "$EVID/build-result.txt"

# 5. Speak, if the weights are here.
EN_TEXT="Every industry has problems worth solving. You know the industry. We build the software."
FR_TEXT="Chaque industrie a des problèmes qui méritent d'être résolus. Vous connaissez l'industrie. Nous construisons le logiciel."
voice_text() { jq -er --arg v "$1" '.[$v].transcript' "$SRC/neutts/voices/voices.json"; }
EN_VOICE="$(pin .voices.defaults.en)"; FR_VOICE="$(pin .voices.defaults.fr)"

if [[ -z "$MODELS" || ! -f "$MODELS/neutts-backbone-q8_0.gguf" || ! -f "$MODELS/neutts-decoder-q8_0.gguf" ]]; then
    {
        echo "status   BLOCKED: no authorised local weights"
        echo "date_utc $(date -u +%FT%TZ)"
        echo "why      NeuTTS Mini 1 is gated on Hugging Face (accept the terms with your own account). This run had"
        echo "         ${MODELS:+the folder '$MODELS' without both .gguf files}${MODELS:-no --models folder}."
        echo "proof    the tool without weights:"
        "$BIN" --backbone "$WORK/absent-backbone.gguf" --decoder "$WORK/absent-decoder.gguf" \
            --voice "$SRC/neutts/voices/$EN_VOICE.mtv" --voice-text "$(voice_text "$EN_VOICE")" \
            --text "$EN_TEXT" --data "$BUILD/neutts-data" --out "$WORK/never.wav" 2>&1 | sed "s|$WORK/||; s/^/         /" || true
        echo "next     scripts/repro-upstream.sh --models <folder with the two .gguf files>"
    } > "$EVID/synthesis-result.txt"
    cat "$EVID/synthesis-result.txt"
    exit 3
fi

MODELS="$(cd "$MODELS" && pwd)"
case "$MODELS/" in "$HERE"/*) die "the weights are inside the repository ($MODELS): move them out" ;; esac
{
    echo "# sha256 of the weights used (hashes only; the files stay on this machine)"
    for f in neutts-backbone-q8_0.gguf neutts-decoder-q8_0.gguf; do
        got="$(sha256 "$MODELS/$f")"
        want="$(jq -r --arg f "$f" '.models.sha256.files[$f] // empty' "$PINS")"
        [[ -n "$want" ]] || want="$(awk -v f="$f" '{p=$2; sub(/^\*/,"",p); if (p==f) print $1}' "$MODELS/SHA256SUMS" 2> /dev/null || true)"
        # No trusted checksum, no run: an unverified file could be anything.
        [[ -n "$want" ]] || die "$f has no trusted checksum: run scripts/pin-model-checksums.sh on a folder that still has upstream's SHA256SUMS, and commit the pins"
        [[ "$got" == "$want" ]] || die "$f does not match its checksum ($got, wanted $want)"
        echo "$got  $f  ok"
    done
} > "$EVID/model-hashes.txt"

mkdir -p "$OUT"
[[ -n "$THREADS" ]] || THREADS="1 $(( JOBS > 2 ? JOBS / 2 : 2 )) $JOBS"
THREADS="$(printf '%s\n' $THREADS | sort -un | tr '\n' ' ')"
run() {   # run <label> <lang> <voice> <text> <threads> [--stream]
    local label="$1" lang="$2" voice="$3" text="$4" th="$5" mode="${6:-}"
    local wav="$OUT/$label-t$th${mode:+-stream}.wav"
    DO_NOT_TRACK=1 NEUTTS_TELEMETRY=0 "$BIN" --backbone "$MODELS/neutts-backbone-q8_0.gguf" \
        --decoder "$MODELS/neutts-decoder-q8_0.gguf" --voice "$SRC/neutts/voices/$voice.mtv" \
        --voice-text "$(voice_text "$voice")" --voice-lang "$lang" --lang "$lang" --text "$text" --seed 1 \
        --threads "$th" --data "$BUILD/neutts-data" --out "$wav" $mode 2>&1 | sed "s|$OUT/||" |
        sed "s/^/$lang threads=$th ${mode:-plain   } /"
}
{
    echo "# date_utc $(date -u +%FT%TZ)   seed 1   voices: en=$EN_VOICE fr=$FR_VOICE   each line is the tool's own report"
    echo "# en: $EN_TEXT"
    echo "# fr: $FR_TEXT"
    for th in $THREADS; do
        run en en "$EN_VOICE" "$EN_TEXT" "$th"
        run en en "$EN_VOICE" "$EN_TEXT" "$th" --stream
        run fr fr "$FR_VOICE" "$FR_TEXT" "$th"
        run fr fr "$FR_VOICE" "$FR_TEXT" "$th" --stream
    done
} | tee "$EVID/timings.txt"

# Samples and captions: one call each, at a thread count that was just timed (the second if there are several).
mid="$(printf '%s\n' $THREADS | sed -n '2p')"; [[ -n "$mid" ]] || mid="$(printf '%s\n' $THREADS | sed -n '1p')"
for l in en fr; do
    v="$EN_VOICE"; t="$EN_TEXT"; [[ $l == en ]] || { v="$FR_VOICE"; t="$FR_TEXT"; }
    DO_NOT_TRACK=1 NEUTTS_TELEMETRY=0 "$PROBE" "$MODELS/neutts-backbone-q8_0.gguf" "$MODELS/neutts-decoder-q8_0.gguf" \
        "$BUILD/neutts-data" "$SRC/neutts/voices/$v.mtv" "$(voice_text "$v")" "$l" "$t" "$mid" "$EVID/$l.wav" \
        > "$EVID/$l.words.json" 2> "$LOGS/words-$l.log" || { cat "$LOGS/words-$l.log" >&2; die "no captions for $l"; }
done
python3 "$HERE/scripts/validate-words.py" --release "$EVID/en.words.json" "$EVID/fr.words.json" ||
    die "the captions don't pass the contract"
{
    echo "status   OK: spoken with authorised local weights"
    echo "date_utc $(date -u +%FT%TZ)"
    echo "samples  en.wav + en.words.json, fr.wav + fr.words.json: each pair from one call (threads=$mid, seed 1), contract checked"
} > "$EVID/synthesis-result.txt"
cat "$EVID/synthesis-result.txt"
