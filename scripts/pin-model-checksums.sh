#!/usr/bin/env bash
# pin-model-checksums.sh - record the SHA-256 of authorised local NeuTTS Mini 1 weights in pins/pins.lock.json.
#
#   scripts/pin-model-checksums.sh <models-folder>
#
# Run it on the machine that holds the weights (downloaded with your own Hugging Face account by upstream's
# runtime/scripts/get_models.sh). It writes hashes and sizes only. It copies no weight file and reads no token.
# If the folder has upstream's SHA256SUMS, each file must match it first.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
PINS="$HERE/pins/pins.lock.json"
DIR="${1:-}"
die() { printf 'pin-model-checksums.sh: %s\n' "$*" >&2; exit 1; }
[[ -n "$DIR" && -d "$DIR" ]] || die "say which folder holds the .gguf files"
DIR="$(cd "$DIR" && pwd)"
case "$DIR/" in "$HERE"/*) die "the weights are inside the repository ($DIR): move them out first" ;; esac
command -v jq > /dev/null || die "needs jq"
sha256() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64; }

files='{}'
for f in neutts-backbone-q8_0.gguf neutts-decoder-q8_0.gguf neutts-voice-encoder-q8_0.gguf; do
    [[ -f "$DIR/$f" ]] || { [[ "$f" == neutts-voice-encoder-q8_0.gguf ]] && continue || die "$DIR has no $f"; }
    got="$(sha256 "$DIR/$f")"
    if [[ -f "$DIR/SHA256SUMS" ]]; then
        want="$(awk -v f="$f" '{p=$2; sub(/^\*/,"",p); if (p==f) print $1}' "$DIR/SHA256SUMS")"
        [[ -z "$want" || "$want" == "$got" ]] || die "$f does not match upstream's SHA256SUMS"
    fi
    files="$(jq --arg f "$f" --arg h "$got" --argjson n "$(wc -c < "$DIR/$f" | tr -d ' ')" \
        '. + {($f): {sha256: $h, bytes: $n}}' <<< "$files")"
    echo "$got  $f"
done
tmp="$(mktemp)"
jq --argjson files "$files" --arg day "$(date -u +%F)" --arg checked "$([[ -f "$DIR/SHA256SUMS" ]] && echo yes || echo no)" '
    .models.sha256 = {status: "PINNED", pinned_at: $day, checked_against_upstream_sha256sums: $checked,
                      files: ($files | map_values(.sha256)), bytes: ($files | map_values(.bytes))}' "$PINS" > "$tmp"
mv "$tmp" "$PINS"
echo "pins/pins.lock.json updated: commit it (hashes only)."
