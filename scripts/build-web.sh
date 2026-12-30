#!/usr/bin/env bash
# build-web.sh - build the page that runs BloodTTS in the visitor's own browser, in dist/web/.
#
#   scripts/build-web.sh [--work <folder>] [--model-url <url ending in />]
#
# bloodtts.wasm is the same Blood sources as the program, minus the command line, with web/blood/ as the way in. The
# engine beside it comes from scripts/build-wasm.sh. Needs Blood 0.0.28 and an LLVM that targets WebAssembly: emsdk's in
# the work folder, or LLVM=<folder>.
#
# No weights are copied. Without --model-url the page asks each visitor to choose the two files they downloaded from
# Neuphonic. With it, the page downloads them from that address (docs/09-browser.md says what to settle first).
# Try it with: node scripts/serve-web.mjs [--models <folder>]
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; PKG="$HERE/dist/web-package"; WORK="$HERE/../bloodtts-work"; MODEL=null
while (($#)); do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --model-url) MODEL="\"$2\""; shift 2 ;;
        *) echo "build-web.sh: unknown option: $1" >&2; exit 1 ;;
    esac
done
WORK="$(cd "$WORK" && pwd)"; WEB="$HERE/dist/web"
LLVM="${LLVM:-$WORK/emsdk/upstream/bin}"   # emsdk's own Clang and wasm-ld
[[ -x "$LLVM/clang" && -x "$LLVM/wasm-ld" ]] || { echo "build-web.sh: needs clang and wasm-ld: set LLVM=<folder>" >&2; exit 1; }
export BLOOD_CC="$LLVM/clang" BLOOD_WASM_LD="$LLVM/wasm-ld"
rm -rf "$WEB"   # so nothing from an earlier build is published
mkdir -p "$WEB/voices" "$WEB/data" "$PKG/src"
cp "$HERE/web/blood/package.blood" "$PKG/"; cp "$HERE/web/blood/web.blood" "$HERE/bloodtts/backends/neutts/neutts.blood" "$PKG/src/"
for m in audio captions engine streaming text; do cp "$HERE/bloodtts/src/$m/$m.blood" "$PKG/src/"; done
(cd "$PKG" && blood build bloodtts.web --target wasm32-unknown-unknown --emit cdylib --release -o "$HERE/dist/web/bloodtts.wasm")

cp -r "$HERE/web/page/." "$WEB/"; cp "$WORK/wasm/engine.js" "$WORK/wasm/engine.wasm" "$WEB/"
UP="$WORK/neutts"; VOICES=(arthur camille)   # VCTK and FLEURS, both CC BY 4.0
for v in "${VOICES[@]}"; do cp "$UP/neutts/voices/$v.mtv" "$WEB/voices/"; done
for d in base english french; do mkdir -p "$WEB/data/$d"; cp "$WORK/wasm/neutts-data/$d/"* "$WEB/data/$d/"; done
jq --argjson model "$MODEL" --args '{model: $model, data: ["base/acronyms.txt", "english/acronyms.txt", "french/acronyms.txt"],
    voices: (with_entries(select(.key as $k | $ARGS.positional | index($k))) | map_values({language, transcript}))}' "${VOICES[@]}" < "$UP/neutts/voices/voices.json" > "$WEB/assets.json"
{ cat "$HERE/NOTICE.md"; for f in "$HERE/LICENSE" "$UP/LICENSE" "$UP/THIRD_PARTY_NOTICES.md" "$UP/runtime/THIRD_PARTY_NOTICES.md" "$UP"/runtime/licenses/* "$UP/neutts/voices/VOICES.md"; do
    [[ -f "$f" ]] && printf '\n\n======== %s\n\n' "$(basename "$f")" && cat "$f"; done; } > "$WEB/licences.txt"
(cd "$WEB" && find . -type f -printf '%s %P\n' | sort -rn | head -8; du -sh . | cut -f1)
if find "$WEB" -name '*.gguf' | grep -q .; then echo "build-web.sh: weights in $WEB" >&2; exit 1; fi
