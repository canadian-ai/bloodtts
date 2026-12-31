#!/usr/bin/env bash
# build.sh - build the bloodtts program and run its tests.
#
#   scripts/build.sh [--engine stub|real] [--work <folder>] [--no-test]
#
# --engine stub (default): links the stand-in engine (stub/neutts_stub.c). No weights needed. Output is tones.
# --engine real: links Neuphonic's library with Turkish added, which scripts/build-engine.sh must have built.
#
# Needs Blood 0.0.28 on PATH (pins/pins.lock.json), a C compiler, git and jq. It writes:
#   bloodtts/vendor/        the engine library and upstream's header for this build (not committed)
#   dist/bloodtts           the program
#   dist/ENGINE             "stub" or "real"
#   <work>/stub-models/     stand-in model files, for the stub engine only
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$HERE/../bloodtts-work"; ENGINE=stub; TEST=1
die() { printf 'build.sh: %s\n' "$*" >&2; exit 1; }
while (($#)); do
    case "$1" in
        --engine) ENGINE="$2"; shift 2 ;;
        --work) WORK="$2"; shift 2 ;;
        --no-test) TEST=0; shift ;;
        -h | --help) sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
done
[[ "$ENGINE" == stub || "$ENGINE" == real ]] || die "--engine is stub or real"
for tool in git jq blood; do command -v "$tool" > /dev/null || die "needs $tool on PATH"; done
want="$(jq -r .blood.tag "$HERE/pins/pins.lock.json")"
[[ "$(blood --version | awk '{print "v"$2}')" == "$want" ]] || die "needs Blood ${want#v}, found: $(blood --version)"
mkdir -p "$WORK"; WORK="$(cd "$WORK" && pwd)"
SRC="$WORK/neutts"; CC_BIN="${CC:-$(command -v clang || command -v cc)}"
PKG="$HERE/bloodtts"; VENDOR="$PKG/vendor"

# Upstream's header, at the pinned commit. The stub is compiled against it too, so the two can't drift apart.
PIN="$(jq -r .neutts.commit "$HERE/pins/pins.lock.json")"
if [[ ! -d "$SRC/.git" ]]; then git clone -q "$(jq -r .neutts.repo "$HERE/pins/pins.lock.json")" "$SRC"; fi
[[ "$(git -C "$SRC" rev-parse HEAD)" == "$PIN" ]] || git -C "$SRC" checkout -q --detach "$PIN"
rm -rf "$VENDOR"; mkdir -p "$VENDOR/include" "$VENDOR/lib" "$HERE/dist"
cp "$SRC/runtime/include/neutts.h" "$VENDOR/include/neutts.h"

if [[ "$ENGINE" == stub ]]; then
    "$CC_BIN" -O2 -std=c11 -Wall -Wextra -Werror -fPIC -I"$VENDOR/include" -c "$HERE/stub/neutts_stub.c" -o "$VENDOR/neutts_stub.o"
    ar rcs "$VENDOR/lib/libneutts_all.a" "$VENDOR/neutts_stub.o"
    MODELS="$WORK/stub-models"; mkdir -p "$MODELS"
    mkdir -p "$MODELS/turkish"
    for f in neutts-backbone-q8_0.gguf neutts-decoder-q8_0.gguf neutts-voice-encoder-q8_0.gguf turkish/neutts-backbone-q8_0.gguf; do
        printf 'BLOODTTS-STUB-MODEL\nNot a model. A stand-in file for the BloodTTS stub engine.\n' > "$MODELS/$f"
    done
    DATA="$WORK/stub-models"
else
    BUILD="$WORK/engine-build"
    [[ -f "$BUILD/libneutts.a" ]] || die "no $BUILD/libneutts.a: run scripts/repro-upstream.sh, then scripts/build-engine.sh"
    # Blood links with the system's cc unless told otherwise, and an old GCC's C++ library can't link NeuTTS.
    export BLOOD_CC="${BLOOD_CC:-$CC_BIN}"
    # One archive from upstream's static libraries (libneutts, ggml, ICU), so the program links a single name.
    if [[ "$(uname -s)" == Darwin ]]; then
        libtool -static -o "$VENDOR/lib/libneutts_all.a" $(find "$BUILD" -name '*.a' | sort)
    else
        { echo "create $VENDOR/lib/libneutts_all.a"; find "$BUILD" -name '*.a' | sort | sed 's/^/addlib /'; echo save; echo end; } | ar -M
    fi
    MODELS="${BLOODTTS_MODELS:-}"; DATA="$BUILD/neutts-data"
fi
echo "$ENGINE" > "$HERE/dist/ENGINE"

if ((TEST)); then
    echo "== adapter test ($ENGINE engine)"
    EXTRA=(-lm -lpthread); [[ "$ENGINE" == real ]] && EXTRA+=(-lstdc++ -ldl)
    [[ "$(uname -s)" == Darwin && "$ENGINE" == real ]] && EXTRA=(-lc++ -framework Accelerate -framework Foundation -framework CoreML)
    "$CC_BIN" -O1 -g -std=c11 -Wall -Wextra -Werror -I"$PKG/backends/neutts/adapter" -I"$VENDOR/include" \
        "$HERE/tests/adapter_test.c" "$PKG/backends/neutts/adapter/bloodtts_adapter.c" "$VENDOR/lib/libneutts_all.a" "${EXTRA[@]}" -o "$WORK/adapter_test"
    VOICE="$SRC/neutts/voices/arthur.mtv"; TRANSCRIPT="$(jq -r .arthur.transcript "$SRC/neutts/voices/voices.json")"
    if [[ -n "$MODELS" && -f "$MODELS/neutts-backbone-q8_0.gguf" ]]; then
        BLOODTTS_STUB_RTF=0.05 "$WORK/adapter_test" "$MODELS" "$DATA" "$VOICE" "$TRANSCRIPT"
    else
        echo "skipped: no weights (set BLOODTTS_MODELS=<folder>)"
    fi
fi

echo "== blood build ($ENGINE engine)"
(cd "$PKG" && blood build bloodtts.main --release -o "$HERE/dist/bloodtts")
ls -l "$HERE/dist/bloodtts" | awk '{print $5 " bytes  " $NF}'
if ((TEST)); then
    echo "== blood test"
    (cd "$PKG" && blood test)
    echo "== end-to-end"
    BLOODTTS_WORK="$WORK" "$HERE/tests/e2e.sh"
fi
