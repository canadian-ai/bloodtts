#!/usr/bin/env bash
# build-web.sh - build the page that runs BloodTTS in the visitor's own browser, in dist/web/.
#
#   scripts/build-web.sh [--work <folder>] [--models <folder with the weights>]
#
# bloodtts.wasm is the same Blood sources as the program, minus the command line, with web/blood/ as the way in. The
# engine beside it comes from scripts/build-wasm.sh. Needs Blood 0.0.28 and an LLVM that targets WebAssembly: emsdk's in
# the work folder, or LLVM=<folder>.
#
# Without --models no weights are copied, and the page asks each visitor to choose the two files they downloaded from
# Neuphonic. With it, the page serves them itself, in parts under Cloudflare's 25 MiB limit for a free static file; the
# browser joins them and checks the whole against Neuphonic's SHA256SUMS. This is the live build (docs/09-browser.md).
# Try it with: node scripts/serve-web.mjs [--models <folder>]
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; PKG="$HERE/dist/web-package"; WORK="$HERE/../bloodtts-work"; MODELS=''
while (($#)); do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --models) MODELS="$(cd "$2" && pwd)"; shift 2 ;;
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
UP="$WORK/neutts"; VOICES=(arthur camille javier valeria)   # VCTK and FLEURS, both CC BY 4.0
for v in "${VOICES[@]}"; do cp "$UP/neutts/voices/$v.mtv" "$WEB/voices/"; done
for d in base english french spanish; do mkdir -p "$WEB/data/$d"; cp "$WORK/wasm/neutts-data/$d/"* "$WEB/data/$d/"; done
MODEL=null FILES='{}' TR="$MODELS/turkish"; echo '{}' > "$PKG/turkish.json"
# part <file under the models folder> <sha256>: checks a weights file and puts it on the page, in parts.
part() {
    echo "$2  $MODELS/$1" | sha256sum --check --quiet || { echo "build-web.sh: $1 isn't the pinned file" >&2; exit 1; }
    mkdir -p "$(dirname "$WEB/model/$ID/$1")"; split --bytes=24M --numeric-suffixes --suffix-length=1 "$MODELS/$1" "$WEB/model/$ID/$1.part"
    FILES="$(jq -c --arg f "$1" --arg sha "$2" --argjson bytes "$(stat -c %s "$MODELS/$1")" --argjson parts "$(ls "$WEB/model/$ID/$1".part* | wc -l)" '.[$f] = {bytes: $bytes, parts: $parts, sha256: $sha}' <<< "$FILES")"
}
pin() { jq -er "$1" "$HERE/pins/pins.lock.json"; }
if [[ -n "$MODELS" ]]; then
    (cd "$MODELS" && grep '\.gguf$' SHA256SUMS | sha256sum --check --quiet) || { echo "build-web.sh: the weights don't match SHA256SUMS" >&2; exit 1; }
    ID="$(sha256sum < "$MODELS/SHA256SUMS" | cut -c1-8)"; MODEL="\"model/$ID/\""; mkdir -p "$WEB/model/$ID"   # a new model gets a new address
    for f in neutts-backbone-q8_0.gguf neutts-decoder-q8_0.gguf; do part "$f" "$(awk -v f="$f" '$2 == f {print $1}' "$MODELS/SHA256SUMS")"; done
    # Only downloaded when a visitor clones a voice, or picks Turkish.
    [[ ! -f "$MODELS/neutts-voice-encoder-q8_0.gguf" ]] || part neutts-voice-encoder-q8_0.gguf "$(pin .voice_encoder.sha256)"
    if [[ -f "$TR/neutts-backbone-q8_0.gguf" && -f "$TR/voices/voices.json" ]]; then
        part turkish/neutts-backbone-q8_0.gguf "$(pin '.turkish.files["neutts-backbone-q8_0.gguf"].sha256')"
        for v in elif emre; do cp "$TR/voices/$v.mtv" "$WEB/voices/"; done; cp "$TR/voices/voices.json" "$PKG/turkish.json"
        cp "$UP/LICENSE" "$WEB/model/$ID/turkish/LICENSE.txt"; { pin .turkish.modification_notice; echo; pin '.turkish.repo + " at " + .turkish.revision'; } > "$WEB/model/$ID/turkish/NOTICE.txt"
    fi
    cp "$UP/LICENSE" "$WEB/model/$ID/LICENSE.txt"; cp "$UP/THIRD_PARTY_NOTICES.md" "$WEB/model/$ID/THIRD_PARTY_NOTICES.txt"   # section 4: the licence and notices go with every copy
fi
cp "$UP/LICENSE" "$WEB/neutts-licence.txt"
jq --slurpfile tr "$PKG/turkish.json" --argjson model "$MODEL" --argjson files "$FILES" --args '{model: $model, files: $files, data: ["base/acronyms.txt", "english/acronyms.txt", "french/acronyms.txt", "spanish/acronyms.txt"],
    voices: (with_entries(select(.key as $k | $ARGS.positional | index($k))) | map_values({language, transcript}) + $tr[0])}' "${VOICES[@]}" < "$UP/neutts/voices/voices.json" > "$WEB/assets.json"
{ cat "$HERE/NOTICE.md"; for f in "$HERE/LICENSE" "$UP/LICENSE" "$UP/THIRD_PARTY_NOTICES.md" "$UP/runtime/THIRD_PARTY_NOTICES.md" "$UP"/runtime/licenses/* "$UP/neutts/voices/VOICES.md"; do
    [[ -f "$f" ]] && printf '\n\n======== %s\n\n' "$(basename "$f")" && cat "$f"; done; } > "$WEB/licences.txt"
# The copy that works with no internet (web/page/sw.js): every file the page needs, with its hash. Not the voice, which the
# page keeps itself, nor what only link previews read.
KEEP="$(cd "$WEB" && find . -type f ! -path './model/*' ! -name '_headers' ! -name 'og-*' ! -name sw.js -printf '%P\n' | sort | while read -r f; do
    printf '%s sha256-%s\n' "$f" "$(openssl dgst -sha256 -binary "$f" | base64)"; done | jq -Rnc '[inputs | split(" ") | {key: (if .[0] == "index.html" then "./" else .[0] end), value: .[1]}] | from_entries')"
FILES="$KEEP" ID="$(sha256sum <<< "$KEEP" | cut -c1-8)" perl -pi -e 's/^const FILES = \{\};/const FILES = $ENV{FILES};/; s/\$\{NAME\}VERSION/\$\{NAME\}$ENV{ID}/' "$WEB/sw.js"
grep -q '^const FILES = {.*"\./":"sha256-' "$WEB/sw.js" && ! grep -q VERSION "$WEB/sw.js" || { echo "build-web.sh: the list in sw.js wasn't filled in" >&2; exit 1; }
(cd "$WEB" && find . -type f -printf '%s %P\n' | sort -rn | head -8; du -sh . | cut -f1)
if find "$WEB" -name '*.gguf' | grep -q .; then echo "build-web.sh: whole weights in $WEB" >&2; exit 1; fi
