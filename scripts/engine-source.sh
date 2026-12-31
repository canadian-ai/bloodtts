#!/usr/bin/env bash
# engine-source.sh - the engine BloodTTS links: Neuphonic's runtime at the pinned commit, with Turkish added.
#
#   scripts/engine-source.sh <work folder>
#
# It copies <work>/neutts/runtime, which stays as Neuphonic published it, to <work>/engine/runtime and changes the copy:
# our Turkish text reader goes in (bloodtts/backends/neutts/turkish/) and three files learn its name (register.patch).
# Files whose contents don't change keep their dates, so a build only redoes what it must.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"; WORK="$(cd "$1" && pwd)"; TR="$HERE/bloodtts/backends/neutts/turkish"
die() { printf 'engine-source.sh: %s\n' "$*" >&2; exit 1; }
[[ "$(git -C "$WORK/neutts" rev-parse HEAD)" == "$(jq -r .neutts.commit "$HERE/pins/pins.lock.json")" ]] || die "neutts is not at the pinned commit: run scripts/repro-upstream.sh"
[[ -z "$(git -C "$WORK/neutts" status --porcelain)" ]] || die "the neutts checkout has local changes"
NEW="$(mktemp -d "$WORK/engine.XXXXXX")"; trap 'rm -rf "$NEW"' EXIT
cp -a "$WORK/neutts/runtime" "$NEW/runtime"
patch --quiet --strip=1 --directory="$NEW" < "$TR/register.patch" || die "register.patch no longer applies"
N="$NEW/runtime/src/runtime/text"
mkdir -p "$N/src/turkish" "$N/include/normaliser/turkish"
cp "$TR/normalise.cpp" "$N/src/turkish/"; cp "$TR/normalise.h" "$N/include/normaliser/turkish/"
mkdir -p "$WORK/engine"
rsync --recursive --links --perms --checksum --delete "$NEW/runtime/" "$WORK/engine/runtime/"
