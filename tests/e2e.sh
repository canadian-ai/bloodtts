#!/usr/bin/env bash
# e2e.sh - the built program, from the outside. scripts/build.sh runs it.
#
#   BLOODTTS_WORK=<work folder> tests/e2e.sh
#
# With the stand-in engine every case runs. With Neuphonic's library, the cases that need weights run only when
# BLOODTTS_MODELS names them; the rest (usage, missing models, malformed input, what the program links) always run.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${BLOODTTS_WORK:-$HERE/../bloodtts-work}"; WORK="$(cd "$WORK" && pwd)"
BIN="$HERE/dist/bloodtts"; ENGINE="$(cat "$HERE/dist/ENGINE")"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
VOICES="$WORK/neutts/neutts/voices"
pass=0; fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$*" >&2; }
# expect <exit status> <text that must be in the output, or ''> <command...>
expect() {
    local want="$1" text="$2"; shift 2
    local got=0 output
    output="$("$@" 2>&1)" || got=$?
    if [[ "$got" != "$want" ]]; then bad "exit $got, wanted $want: $* -> ${output:0:200}"; return; fi
    if [[ -n "$text" && "$output" != *"$text"* ]]; then bad "no '$text' in: ${output:0:300}"; return; fi
    ok
}
sha() { if command -v sha256sum > /dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64; }

echo "engine: $ENGINE"
unset BLOODTTS_MODELS_SAVED; MODELS="${BLOODTTS_MODELS:-}"
[[ "$ENGINE" == stub ]] && MODELS="$WORK/stub-models"
unset BLOODTTS_MODELS BLOODTTS_VOICES BLOODTTS_DATA

# Usage and input errors: a reason on stderr, status 2 for usage and 1 for failures, and no files left behind.
expect 2 "say what to do" "$BIN"
expect 0 "bloodtts speak" "$BIN" --help
expect 2 "unknown option --nope" "$BIN" speak --nope 1
expect 2 "needs a value" "$BIN" speak --text
expect 2 "one of them" "$BIN" speak
expect 2 "one of them" "$BIN" speak --text a --file b
expect 2 "unknown command" "$BIN" sing
expect 2 "whole number" "$BIN" speak --text hi --seed x --models "$OUT"
expect 0 '"word_timings": true' "$BIN" info
expect 1 "no model files" "$BIN" speak --text "Hello." --out "$OUT/a"
expect 1 "no neutts-backbone-q8_0.gguf in" "$BIN" speak --text "Hello." --out "$OUT/a" --models "$OUT/none" --voices "$VOICES"
printf 'not a model' > "$OUT/neutts-backbone-q8_0.gguf"; cp "$OUT/neutts-backbone-q8_0.gguf" "$OUT/neutts-decoder-q8_0.gguf"
expect 1 "" "$BIN" speak --text "Hello." --out "$OUT/a" --models "$OUT" --voices "$VOICES"
[[ -z "$(ls "$OUT" | grep -v gguf || true)" ]] && ok || bad "a failed run left files: $(ls "$OUT")"

# What the program is made of: no Python, no network library.
if command -v ldd > /dev/null; then
    deps="$(ldd "$BIN" 2>&1 || true)"
    [[ "$deps" != *libpython* && "$deps" != *libcurl* && "$deps" != *libssl* ]] && ok || bad "unexpected libraries: $deps"
fi

if [[ -z "$MODELS" || ! -f "$MODELS/neutts-backbone-q8_0.gguf" ]]; then
    echo "$pass passed, $fail failed; the cases that speak were SKIPPED: no weights (set BLOODTTS_MODELS)"
    exit $((fail > 0))
fi
export BLOODTTS_MODELS="$MODELS" BLOODTTS_VOICES="$VOICES"
[[ "$ENGINE" == real ]] && export BLOODTTS_DATA="$WORK/engine-build/neutts-data" DO_NOT_TRACK=1 NEUTTS_TELEMETRY=0
validate() { python3 "$HERE/scripts/validate-words.py" $([[ "$ENGINE" == real ]] && echo --release) "$@"; }

expect 0 "ready:" "$BIN" check
expect 0 "voice camille" "$BIN" check --lang fr
expect 0 "voice javier" "$BIN" check --lang es
expect 1 "doesn't speak" "$BIN" check --lang xx
expect 1 "no voice at" "$BIN" speak --text "Hello." --voice nobody --out "$OUT/a"
cp "$VOICES/arthur.mtv" "$OUT/solo.mtv"   # a voice with no voices.json beside it
expect 1 "voice-text" "$BIN" speak --text "Hello." --voice "$OUT/solo.mtv" --out "$OUT/a"
expect 0 "" "$BIN" speak --text "Hello." --voice "$OUT/solo.mtv" --voice-text "$(jq -r .arthur.transcript "$VOICES/voices.json")" --out "$OUT/solo"
printf '\xff\xfe broken' > "$OUT/bad.txt"; : > "$OUT/empty.txt"; printf '  \n\n ' > "$OUT/blank.txt"
expect 1 "not UTF-8" "$BIN" speak --file "$OUT/bad.txt" --out "$OUT/a"
expect 1 "no words" "$BIN" speak --file "$OUT/empty.txt" --out "$OUT/a"
expect 1 "no words" "$BIN" speak --file "$OUT/blank.txt" --out "$OUT/a"
expect 1 "can't read" "$BIN" speak --file "$OUT/absent.txt" --out "$OUT/a"

# A voice made from a recording, and what is refused.
"$BIN" speak --text "You know the industry. We build the software." --out "$OUT/clip" 2> /dev/null
said="You know the industry. We build the software."
if [[ -f "$MODELS/neutts-voice-encoder-q8_0.gguf" ]]; then
    expect 0 "made from" "$BIN" clone --recording "$OUT/clip.wav" --voice-text "$said" --out "$OUT/me.mtv"
    expect 0 "" "$BIN" speak --text "Hello there." --voice "$OUT/me.mtv" --voice-text "$said" --out "$OUT/as-me"
    expect 0 "" "$BIN" speak --lang es --text "Hola, buenos días." --voice "$OUT/me.mtv" --voice-text "$said" --voice-lang en --out "$OUT/as-me-es"
    expect 1 "not a WAV" "$BIN" clone --recording "$OUT/bad.txt" --voice-text "$said" --out "$OUT/no.mtv"
    expect 1 "can't read" "$BIN" clone --recording "$OUT/absent.wav" --voice-text "$said" --out "$OUT/no.mtv"
    [[ ! -e "$OUT/no.mtv" ]] && ok || bad "a refused recording left a voice"
else
    echo "note: no voice encoder in $MODELS, so cloning was not run"
fi
expect 2 "clone needs" "$BIN" clone --recording "$OUT/clip.wav" --out "$OUT/no.mtv"
mkdir -p "$OUT/part"; ln -sf "$MODELS"/neutts-{backbone,decoder}-q8_0.gguf "$OUT/part/"
expect 1 "cloning needs it" "$BIN" clone --recording "$OUT/clip.wav" --voice-text "$said" --out "$OUT/no.mtv" --models "$OUT/part"
expect 1 "Turkish needs a model of its own" "$BIN" speak --lang tr --text "Merhaba." --out "$OUT/a" --models "$OUT/part"

# One pass writes all three files, and they agree with each other.
expect 0 "" "$BIN" speak --text 'Every industry has problems worth solving. It costs $5 on 3 May, in Montréal!' --out "$OUT/en"
expect 0 "" "$BIN" speak --lang fr --text "Vous connaissez l'industrie ! Ça coûte 5 \$ à Montréal, le 3 mai." --out "$OUT/fr"
expect 0 "" "$BIN" speak --lang es --text 'La Sra. Gómez pagó 12,50 € el 3 de mayo. ¿Cuánto cuesta ahora?' --out "$OUT/es"
LANGS=(en fr es)
if [[ "$ENGINE" == stub ]]; then expect 0 "" "$BIN" speak --lang tr --voice "$OUT/solo.mtv" --voice-text "x" --voice-lang en --text "Yarın saat 9'da, 3. katta görüşürüz. Hâlâ bekliyor musun?" --out "$OUT/tr"; LANGS+=(tr)
elif [[ -f "$MODELS/turkish/voices/elif.mtv" ]]; then expect 0 "" "$BIN" speak --lang tr --text "Yarın saat 9'da, 3. katta görüşürüz. Hâlâ bekliyor musun?" --out "$OUT/tr"; LANGS+=(tr); fi
for l in "${LANGS[@]}"; do
    [[ -s "$OUT/$l.wav" && -s "$OUT/$l.words.json" && -s "$OUT/$l.srt" ]] && ok || bad "$l: a file is missing"
    validate "$OUT/$l.words.json" > /dev/null && ok || bad "$l: $(validate "$OUT/$l.words.json" | tail -3)"
    [[ "$(grep -c -- '-->' "$OUT/$l.srt")" -ge 2 ]] && ok || bad "$l: SRT has fewer than 2 cues"
done
[[ "$(jq -r .stub "$OUT/en.words.json")" == "$([[ "$ENGINE" == stub ]] && echo true || echo false)" ]] && ok || bad "the stub flag doesn't match the engine"
grep -q 'Montréal!' "$OUT/en.srt" && ok || bad "the SRT lost the text as written"

# The same seed gives the same bytes; another seed is allowed to differ.
"$BIN" speak --text "You know the industry. We build the software." --out "$OUT/r1" 2> /dev/null
"$BIN" speak --text "You know the industry. We build the software." --out "$OUT/r2" 2> /dev/null
[[ "$(sha "$OUT/r1.wav")" == "$(sha "$OUT/r2.wav")" ]] && ok || bad "the same seed gave different audio"
cmp -s <(jq 'del(.first_audio_ms, .total_ms, .rtf)' "$OUT/r1.words.json") <(jq 'del(.first_audio_ms, .total_ms, .rtf)' "$OUT/r2.words.json") && ok || bad "the same seed gave different words"

# The 60 to 90 second scripts: several pieces, stitched with no gap or overlap, every word placed, nothing clipped.
for l in en fr; do
    expect 0 "" "$BIN" render --script "$HERE/examples/script.$l.txt" --lang "$l" --out-dir "$OUT/film-$l"
    j="$OUT/film-$l/narration.words.json"
    validate "$j" > /dev/null && ok || bad "film-$l: $(validate "$j" | tail -3)"
    jq -e '(.chunks | length) >= 3
           and ([.chunks[].samples] | add) == (.seconds * .sample_rate | round)
           and ([range(1; .chunks | length) as $i | .chunks[$i].sample_offset == (.chunks[$i-1].sample_offset + .chunks[$i-1].samples)] | all)
           and ([range(1; .chunks | length) as $i | .chunks[$i].begin >= .chunks[$i-1].end] | all)
           and .samples_at_full_scale == 0 and .peak > 0.01
           and (.words | length) > 100' "$j" > /dev/null && ok || bad "film-$l: the pieces don't add up: $(jq -c '{n: (.chunks|length), s: .seconds, w: (.words|length)}' "$j")"
    # Every word of the script is covered by some word's place in the text (no missing endings).
    last="$(jq -r '.text | rtrimstr("\n") | split(" ") | last | rtrimstr(".")' "$j")"
    [[ "$(jq -r '.words | last | .text' "$j")" == *"${last: -3}"* || "$ENGINE" == real ]] && ok || bad "film-$l: the last word is '$(jq -r '.words|last|.text' "$j")', the script ends with '$last'"
done

# {shown|spoken}: the French script has the voice spell out "AI"; the text, words and captions show it as written.
jq -e '(.text | contains("Canadian AI est") and (contains("|") | not)) and ([.words[] | select(.text == "Canadian")] | length == 3)' "$OUT/film-fr/narration.words.json" > /dev/null \
    && grep -q "Canadian AI" "$OUT/film-fr/narration.srt" && ! grep -q "[|{}]" "$OUT/film-fr/narration.srt" && ok || bad "{shown|spoken} leaked into the French captions"

# The captions for Bloodshot are Blood source: they must compile. (Checked with this compiler against a stand-in
# for Bloodshot's two caption types; Bloodshot's own compiler, 0.0.23, is not available here.)
if command -v blood > /dev/null; then
    mkdir -p "$OUT/cuecheck/src"
    printf 'Package { name: "cuecheck" }\n' > "$OUT/cuecheck/package.blood"
    printf 'namespace bloodshot\npub struct CaptionWord { pub text: str = "", pub start_ns: u64 = 0, pub end_ns: u64 = 0, pub from: u64 = 0, pub to: u64 = 0 }\npub struct CaptionCue { pub start_ns: u64 = 0, pub end_ns: u64 = 0, pub words: Vec<CaptionWord> = [], pub text: str = "" }\n' > "$OUT/cuecheck/src/types.blood"
    cp "$OUT/film-en/narration.cues.blood" "$OUT/cuecheck/src/en.blood"; cp "$OUT/film-fr/narration.cues.blood" "$OUT/cuecheck/src/fr.blood"
    printf 'namespace cuecheck\ntest "cues load" {\n    let en = bloodshot.narration_en.cues()\n    let fr = bloodshot.narration_fr.cues()\n    assert en.len() > 20 && fr.len() > 20\n    assert en[0].words.len() > 0 && en[0].start_ns < en[0].end_ns\n    assert bloodshot.narration_fr.DURATION_NS > 60000000000\n}\n' > "$OUT/cuecheck/src/cue_tests.blood"
    (cd "$OUT/cuecheck" && blood test 2>&1 | tail -1 | grep -q "passed=1 failed=0") && ok || bad "the generated Bloodshot cues don't compile or load: $(cd "$OUT/cuecheck" && blood test 2>&1 | tail -5)"
fi

# A sentence too long for one call is split and spoken in parts, not cut off.
long="$(printf 'word%.0s ' $(seq 1 130))"
expect 0 "piece(s)" "$BIN" speak --text "${long% }." --max-chars 4000 --out "$OUT/long"
[[ "$ENGINE" == real ]] || { [[ "$(jq '.chunks | length' "$OUT/long.words.json")" -ge 2 && "$(jq '.words | length' "$OUT/long.words.json")" == 130 ]] && ok || bad "the long sentence wasn't split whole: $(jq -c '{c: (.chunks|length), w: (.words|length)}' "$OUT/long.words.json")"; }

# Streaming: the PCM on standard output is the WAV's audio; a listener who leaves stops the work and nothing is written.
"$BIN" speak --text "You know the industry. We build the software." --stream --out "$OUT/s" 2> /dev/null > "$OUT/s.pcm"
[[ "$(wc -c < "$OUT/s.pcm")" == "$(($(wc -c < "$OUT/s.wav") - 44))" ]] && cmp -s "$OUT/s.pcm" <(tail -c +45 "$OUT/s.wav") && ok || bad "streamed PCM differs from the WAV"
status=0; (BLOODTTS_STUB_RTF=0.2 "$BIN" speak --file "$HERE/examples/script.en.txt" --stream --out "$OUT/gone" 2> "$OUT/gone.err" || echo $? > "$OUT/gone.status") | head -c 20000 > /dev/null || status=$?
[[ "$(cat "$OUT/gone.status" 2> /dev/null)" == 1 && ! -e "$OUT/gone.wav" ]] && grep -q "stopped before the end" "$OUT/gone.err" && ok || bad "a closed pipe: status '$(cat "$OUT/gone.status" 2> /dev/null)', $(cat "$OUT/gone.err")"

# Offline: the same run with no network at all, where the system lets us remove it.
if unshare -rn true 2> /dev/null; then
    expect 0 "" unshare -rn "$BIN" speak --text "Offline works." --out "$OUT/offline"
else
    echo "note: can't remove the network here (unshare), so the offline case was not run"
fi

# The open-model pipe, as a voice agent drives it.
if [[ -n "$MODELS" ]]; then
    TMPDIR="$OUT" BLOODTTS_STUB_RTF=0.2 python3 "$HERE/tests/pipe_test.py" "$BIN" > "$OUT/pipe" 2>&1 && ok || bad "bloodtts pipe: $(cat "$OUT/pipe")"
fi

echo "$pass passed, $fail failed"
exit $((fail > 0))
