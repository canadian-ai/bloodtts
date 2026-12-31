#!/usr/bin/env bash
# make-turkish-voices.sh - make BloodTTS's two Turkish voices, elif and emre, in <models>/turkish/voices/.
#
#   scripts/make-turkish-voices.sh --models <folder with the weights>
#
# Neuphonic ships no Turkish voice. These are made from two recordings the Turkish model's own page uses, which a computer
# made: no real person speaks in them (atasoglu/turkish-emotional-speech-100h, Apache 2.0). Put the recordings in
# <models>/turkish/clips/ first; their addresses and hashes are in pins/pins.lock.json. Needs dist/bloodtts with the real engine.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; WORK="$HERE/../bloodtts-work"
[[ "${1:-}" == --models && -d "${2:-}" ]] || { echo "make-turkish-voices.sh: needs --models <folder>" >&2; exit 1; }
MODELS="$(cd "$2" && pwd)"; OUT="$MODELS/turkish/voices"; mkdir -p "$OUT"
[[ "$(cat "$HERE/dist/ENGINE" 2> /dev/null)" == real ]] || { echo "make-turkish-voices.sh: run scripts/build.sh --engine real first" >&2; exit 1; }
PIN="$HERE/pins/pins.lock.json"; LIST='{}'
for v in elif emre; do
    q() { jq -r ".turkish.voices.$v.$1" "$PIN"; }
    clip="$MODELS/turkish/clips/$(q file)"
    [[ -f "$clip" ]] || { echo "make-turkish-voices.sh: no $clip: download it from $(q url)" >&2; exit 1; }
    echo "$(q sha256)  $clip" | sha256sum --check --quiet
    "$HERE/dist/bloodtts" clone --lang tr --models "$MODELS" --data "$WORK/engine-build/neutts-data" --recording "$clip" --voice-text "$(q transcript)" --out "$OUT/$v.mtv"
    LIST="$(jq --arg v "$v" --arg t "$(q transcript)" '.[$v] = {language: "tr", transcript: $t}' <<< "$LIST")"
done
echo "$LIST" > "$OUT/voices.json"
