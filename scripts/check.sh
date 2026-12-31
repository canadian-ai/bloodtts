#!/usr/bin/env bash
# check.sh - everything that can be checked without weights or a network. Run before each commit.
#
#   scripts/check.sh
#
# 1. No gated assets, tokens or large files in the repository.
# 2. pins/pins.lock.json parses and every pinned commit is a full 40-character hash.
# 3. The stub fixtures regenerate to the same bytes and pass the words contract.
# 4. The contract checker itself: a release check must refuse the stubs, and a broken file must fail.
# 5. Shell scripts parse; the npm package is still private; the probe compiles if a neutts.h is at hand
#    (NEUTTS_INCLUDE=<folder>).
# The program itself is built and tested by scripts/build.sh, and the launcher by tests/npm-smoke.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
step() { printf '\n== %s\n' "$*"; }

step "no gated assets"
scripts/check-no-gated-assets.sh

step "pins"
jq -e '[.blood.commit, .bloodshot.commit, .neutts.commit, .neutts.build_deps.ggml.commit, .models.revision, .turkish.revision]
       | all(test("^[0-9a-f]{40}$"))' pins/pins.lock.json > /dev/null || { echo "a pin is not a full commit hash" >&2; exit 1; }
jq -r '"blood \(.blood.tag) \(.blood.commit[0:10])  bloodshot \(.bloodshot.tag) \(.bloodshot.commit[0:10]) (Blood \(.bloodshot.compiler.blood_toolchain))  neutts \(.neutts.tag) \(.neutts.commit[0:10])  models: \(.models.sha256.status)"' pins/pins.lock.json

step "stub fixtures are reproducible"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
python3 scripts/make-stub-fixtures.py "$tmp" > /dev/null
for f in en.wav fr.wav en.words.json fr.words.json; do
    cmp -s "$tmp/$f" "fixtures/stub/$f" || { echo "fixtures/stub/$f is not what make-stub-fixtures.py writes" >&2; exit 1; }
done
echo "4 files identical"

step "words contract"
python3 scripts/validate-words.py fixtures/stub/en.words.json fixtures/stub/fr.words.json
if python3 scripts/validate-words.py --release fixtures/stub/en.words.json > /dev/null; then
    echo "a release check accepted a stub" >&2; exit 1
fi
echo "release check refuses stubs: ok"
jq '.words[3].src_end = 99999' fixtures/stub/en.words.json > "$tmp/broken.words.json"; cp fixtures/stub/en.wav "$tmp/broken.wav"
if python3 scripts/validate-words.py "$tmp/broken.words.json" > /dev/null; then
    echo "the checker accepted a broken file" >&2; exit 1
fi
echo "broken file is refused: ok"

step "scripts parse"
for s in scripts/*.sh tests/*.sh benchmarks/*.sh; do bash -n "$s"; done
python3 -m py_compile scripts/*.py benchmarks/*.py && rm -rf scripts/__pycache__ benchmarks/__pycache__
echo "ok"
grep -q '"private": true' npm/package.json || { echo "npm/package.json must stay private until a release is approved" >&2; exit 1; }
node -e "require('./npm/lib/launcher.js')" && echo "launcher loads; npm package is private"
if [[ -n "${NEUTTS_INCLUDE:-}" ]]; then
    step "probe compiles against $NEUTTS_INCLUDE/neutts.h"
    for f in probe/words_probe.c stub/neutts_stub.c benchmarks/bench_c.c; do "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fsyntax-only -I"$NEUTTS_INCLUDE" "$f"; done
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fsyntax-only -I"$NEUTTS_INCLUDE" -Ibloodtts/backends/neutts/adapter bloodtts/backends/neutts/adapter/bloodtts_adapter.c tests/adapter_test.c && echo "ok"
fi
printf '\nall checks passed\n'
