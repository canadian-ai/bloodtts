#!/usr/bin/env bash
# build-engine.sh - build the engine BloodTTS links: Neuphonic's runtime with Turkish text added (scripts/engine-source.sh).
#
#   scripts/build-engine.sh [--work <folder>]
#
# Run scripts/repro-upstream.sh first: it fetches the pinned sources and proves the unmodified build. This writes
# <work>/engine-build/ and checks the Turkish reader. Telemetry is compiled out.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; WORK="$HERE/../bloodtts-work"
while (($#)); do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        *) echo "build-engine.sh: unknown option: $1" >&2; exit 1 ;;
    esac
done
WORK="$(cd "$WORK" && pwd)"; BUILD="$WORK/engine-build"; mkdir -p "$WORK/logs"
"$HERE/scripts/engine-source.sh" "$WORK"
CC_BIN="${CC:-$(command -v clang || command -v cc)}"; CXX_BIN="${CXX:-$(command -v clang++ || command -v c++)}"
cmake -S "$WORK/engine/runtime" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$CC_BIN" -DCMAKE_CXX_COMPILER="$CXX_BIN" \
    -DNEUTTS_TELEMETRY_DEFAULT=-1 -DNEUTTS_JAPANESE=OFF > "$WORK/logs/engine-configure.log" 2>&1 || { tail -20 "$WORK/logs/engine-configure.log" >&2; exit 1; }
cmake --build "$BUILD" -j "${JOBS:-8}" > "$WORK/logs/engine-compile.log" 2>&1 || { tail -30 "$WORK/logs/engine-compile.log" >&2; exit 1; }
N="$WORK/engine/runtime/src/runtime/text"; LINK=(-lpthread -ldl)
LIBS=("$BUILD/libneutts_norm_light.a" "$BUILD/libneutts_norm_num2words.a" "$BUILD/libneutts_norm_frontend.a" "$BUILD/libneutts_norm_base.a")
mapfile -t ICU < <(find "$BUILD/icu" -name '*.a')
[[ "$(uname -s)" == Darwin ]] || LIBS=(-Wl,--start-group "${LIBS[@]}" "${ICU[@]}" -Wl,--end-group)
[[ "$(uname -s)" == Darwin ]] && LIBS+=("${ICU[@]}")
ICU_SRC="$BUILD/_deps/neutts_icu-src/source"
"$CXX_BIN" -std=c++20 -O1 -DU_STATIC_IMPLEMENTATION -I"$N/include" -I"$N/src" -I"$ICU_SRC/common" -I"$ICU_SRC/i18n" "$HERE/tests/turkish_test.cpp" "${LIBS[@]}" "${LINK[@]}" -o "$BUILD/turkish_test"
"$BUILD/turkish_test"
