#!/usr/bin/env bash
# build-wasm.sh - build Neuphonic's engine, with Turkish added, and our adapter for the browser, and test them in Node.
#
#   scripts/build-wasm.sh [--work <folder>] [--no-test]
#
# Needs emsdk in <work>/emsdk (or emcc on PATH), and scripts/build-engine.sh to have run: it reuses
# those sources. The tests need the weights: BLOODTTS_MODELS=<folder>. Telemetry is compiled out.
# It writes <work>/wasm/: the libraries, engine.js and engine.wasm (for a browser worker) and the Node tests.
#
# Chinese (a 14 MB table) and Japanese are left out.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; WORK="$HERE/../bloodtts-work"; TEST=1
die() { printf 'build-wasm.sh: %s\n' "$*" >&2; exit 1; }
while (($#)); do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --no-test) TEST=0; shift ;;
        -h | --help) sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $1" ;;
    esac
done
WORK="$(cd "$WORK" && pwd)"; OUT="$WORK/wasm"; JOBS="${JOBS:-6}"
command -v emcc > /dev/null || { [[ -f "$WORK/emsdk/emsdk_env.sh" ]] && source "$WORK/emsdk/emsdk_env.sh" > /dev/null 2>&1; }
command -v emcc > /dev/null || die "needs emcc: install emsdk in $WORK/emsdk"
[[ -f "$WORK/engine/runtime/CMakeLists.txt" ]] || die "run scripts/repro-upstream.sh, then scripts/build-engine.sh"

# SIMD is in every current browser; relaxed SIMD is not, so it stays off. Threads need a cross-origin isolated page.
CODE="-O3 -msimd128 -pthread -fwasm-exceptions"
TOOL="-sNODERAWFS=1 -sSTACK_SIZE=8MB -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=67108864"   # for ICU's own data tool
grep -qs "HOME_DIRECTORY:INTERNAL=$WORK/engine/runtime$" "$OUT/CMakeCache.txt" || rm -rf "$OUT/CMakeCache.txt" "$OUT/CMakeFiles"   # made from another folder
emcmake cmake -S "$WORK/engine/runtime" -B "$OUT" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
    -DEMSCRIPTEN_SYSTEM_PROCESSOR=wasm32 -DNEUTTS_CLI=OFF -DNEUTTS_CHINESE=OFF -DNEUTTS_JAPANESE=OFF \
    -DNEUTTS_TELEMETRY_DEFAULT=-1 -DNEUTTS_TELEMETRY_URL= -DGGML_NATIVE=OFF \
    -DCMAKE_C_FLAGS="$CODE" -DCMAKE_CXX_FLAGS="$CODE -include vector" -DCMAKE_EXE_LINKER_FLAGS="$TOOL" > "$WORK/wasm-configure.log" 2>&1 ||
    die "configure failed: $WORK/wasm-configure.log"
grep -q "Wasm detected" "$WORK/wasm-configure.log" || die "ggml did not pick its WASM kernels: $WORK/wasm-configure.log"
# Upstream embeds ICU's data with .incbin, which WASM objects don't have. C23's #embed gives the same symbol.
cat > "$OUT/icu/data.c" <<'C'
__attribute__((aligned(16))) const unsigned char icudt78_dat[] = {
#embed "icudt78l.dat"
};
C
emmake make -C "$OUT" -j"$JOBS" neutts > "$WORK/wasm-compile.log" 2>&1 || die "compile failed: $WORK/wasm-compile.log"

cd "$OUT"
# The engine's matrix kernel falls back to a loop over fmaf() here, which WASM only has as a slow software routine: speech
# took six times longer. Emscripten compiles upstream's own AVX2 kernel to WASM SIMD. It checks itself bit for bit against
# the plain loop before it is used, so both must multiply and then add.
cat > fma.h <<'C'
#include <vector> /* missing upstream */
#define __builtin_fmaf(a, b, c) ((float) (a) * (float) (b) + (float) (c))
C
flags() { sed -n "s/^CXX_$1 = //p" CMakeFiles/neutts_engine.dir/flags.make; }
eval "em++ $(flags DEFINES) $(flags INCLUDES) $(flags FLAGS) -include $OUT/fma.h -mavx2 -mfma -c $WORK/engine/runtime/src/runtime/src/matmul_chain.cpp -o matmul_chain.cpp.o"
emar r libneutts_engine.a matmul_chain.cpp.o

ADAPTER="$HERE/bloodtts/backends/neutts/adapter"
mapfile -t NORM < <(find . -name 'libneutts_norm*.a' | sort)
LIBS=(-Wl,--start-group libneutts.a libneutts_engine.a "${NORM[@]}" icu/libneutts_icu_i18n.a icu/libneutts_icu_common.a
    icu/libneutts_icu_data.a third_party/ggml/src/libggml.a third_party/ggml/src/libggml-cpu.a third_party/ggml/src/libggml-base.a -Wl,--end-group)
INC=(-I"$ADAPTER" -I"$WORK/engine/runtime/include")
MEM=(-sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sSTACK_SIZE=2MB -sDEFAULT_PTHREAD_STACK_SIZE=2MB -Wno-pthreads-mem-growth)
# shellcheck disable=SC2086
emcc $CODE -std=c11 "${INC[@]}" -c "$ADAPTER/bloodtts_adapter.c" -o adapter.o

# For the page: a module a worker loads. The page writes the model and voice into its in-memory file system.
EXPORTS="$(grep -oE '\bbtts_[a-z_]+\(' "$ADAPTER/bloodtts_adapter.h" | tr -d '(' | sort -u | sed 's/^/_/' | paste -sd, -)"
# shellcheck disable=SC2086
em++ $CODE adapter.o "${LIBS[@]}" "${MEM[@]}" -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createEngine -sENVIRONMENT=worker \
    -sPTHREAD_POOL_SIZE=8 -sFORCE_FILESYSTEM=1 -sEXPORTED_FUNCTIONS="$EXPORTS,_malloc,_free" \
    -sEXPORTED_RUNTIME_METHODS=FS,wasmMemory -o engine.js
ls -l engine.js engine.wasm | awk '{print $5 " bytes  " $NF}'

((TEST)) || exit 0
[[ -n "${BLOODTTS_MODELS:-}" ]] || { echo "tests skipped: set BLOODTTS_MODELS"; exit 0; }
NODE=(-sNODERAWFS=1 -sPROXY_TO_PTHREAD=1 -sEXIT_RUNTIME=1 -sPTHREAD_POOL_SIZE=12)
VOICES="$WORK/neutts/neutts/voices"; words() { jq -r ".$1.transcript" "$VOICES/voices.json"; }
for t in adapter_test wasm_bench; do
    # shellcheck disable=SC2086
    emcc $CODE -std=c11 "${INC[@]}" -c "$HERE/tests/$t.c" -o "$t.o"
    # shellcheck disable=SC2086
    em++ $CODE adapter.o "$t.o" "${LIBS[@]}" "${MEM[@]}" "${NODE[@]}" -o "$t.js"
done
echo "== adapter test (WASM)"
node adapter_test.js "$BLOODTTS_MODELS" "$OUT/neutts-data" "$VOICES/arthur.mtv" "$(words arthur)"
echo "== speed (WASM, Node $(node --version))"
for th in 1 2 4; do node wasm_bench.js "$BLOODTTS_MODELS" "$OUT/neutts-data" "$VOICES/arthur.mtv" "$(words arthur)" en $th "Hello. This voice was made on a laptop." en-$th.f32 3; done
node wasm_bench.js "$BLOODTTS_MODELS" "$OUT/neutts-data" "$VOICES/camille.mtv" "$(words camille)" fr 4 "Et je parle français. On se voit à Montréal, le 12 janvier." fr-4.f32 3
