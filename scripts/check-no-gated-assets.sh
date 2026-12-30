#!/usr/bin/env bash
# check-no-gated-assets.sh - fail if the repository holds anything it must never ship.
#
#   scripts/check-no-gated-assets.sh            # checks tracked and staged files
#
# Refuses: model weights and compiled models (.gguf, .mlmodelc, .onnx, .safetensors, .bin weights), upstream voice
# files (.mtv), anything that looks like a Hugging Face or GitHub token, and any file over 5 MB.
# Run it before every commit; CI runs it too.
set -euo pipefail
cd "$(dirname "$0")/.."
bad=0
say() { printf 'check-no-gated-assets: %s\n' "$*" >&2; bad=1; }
files="$( { git ls-files; git diff --cached --name-only --diff-filter=AM; } | sort -u)"
while IFS= read -r f; do
    [[ -n "$f" && -f "$f" ]] || continue
    case "$f" in
        *.gguf | *.mlmodelc/* | *.mlpackage/* | *.onnx | *.safetensors | *.pt | *.pth | */weight.bin | */sys.dic)
            say "$f is a model file: weights never go in the repository" ;;
        *.mtv) say "$f is a voice file: use upstream's at the pinned commit, don't copy it here" ;;
    esac
    size="$(wc -c < "$f" | tr -d ' ')"
    ((size <= 5242880)) || say "$f is $size bytes (over 5 MB)"
    if grep -I -q -E 'hf_[A-Za-z0-9]{30,}|gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}' "$f" 2> /dev/null; then
        say "$f contains something shaped like an access token"
    fi
done <<< "$files"
((bad == 0)) && echo "check-no-gated-assets: clean ($(printf '%s\n' "$files" | grep -c . ) files)"
exit "$bad"
