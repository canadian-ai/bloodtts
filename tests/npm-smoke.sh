#!/usr/bin/env bash
# npm-smoke.sh - the npm launcher from a fresh install to an uninstall. Nothing is published.
#
#   BLOODTTS_WORK=<work folder> tests/npm-smoke.sh
#
# Packs npm/ with the built program inside, installs the pack into an empty folder with the network off in npm,
# then checks: setup (explicit model folder), speak, an offline repeat, the localhost endpoint (limits, refusals,
# a caller who leaves), the MCP server (tools, a cancelled call), and uninstall. Needs dist/bloodtts (build.sh).
# With the stand-in engine it uses the stand-in model files; with Neuphonic's library it needs BLOODTTS_MODELS.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${BLOODTTS_WORK:-$HERE/../bloodtts-work}"; WORK="$(cd "$WORK" && pwd)"
ENGINE="$(cat "$HERE/dist/ENGINE")"; MODELS="${BLOODTTS_MODELS:-}"; [[ "$ENGINE" == stub ]] && MODELS="$WORK/stub-models"
[[ -f "$MODELS/neutts-backbone-q8_0.gguf" ]] || { echo "npm-smoke: no weights (set BLOODTTS_MODELS)"; exit 3; }
VOICES="$WORK/neutts/neutts/voices"; DATA="$MODELS"; [[ "$ENGINE" == real ]] && DATA="$WORK/build/neutts-data"
T="$(mktemp -d)"; server=""
trap '[[ -n "$server" ]] && kill "$server" 2> /dev/null; rm -rf "$T" "$HERE/npm/vendor" "$HERE/npm/LICENSE" "$HERE/npm/NOTICE.md"' EXIT
unset BLOODTTS_MODELS BLOODTTS_VOICES BLOODTTS_DATA BLOODTTS_BIN
export BLOODTTS_CONFIG_DIR="$T/config" npm_config_cache="$T/npm-cache" npm_config_update_notifier=false
pass=0; fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$*" >&2; }
check() { if "${@:2}" > /dev/null; then ok; else bad "$1"; fi; }

# Pack and install into an empty prefix, without the network.
platform="$(node -p 'process.platform + "-" + process.arch')"
mkdir -p "$HERE/npm/vendor/$platform"; cp "$HERE/dist/bloodtts" "$HERE/npm/vendor/$platform/"; cp "$HERE/LICENSE" "$HERE/NOTICE.md" "$HERE/npm/"
tgz="$(cd "$T" && npm pack --silent "$HERE/npm")"
mkdir "$T/app" && (cd "$T/app" && npm init -y > /dev/null && npm install --offline --no-audit --no-fund --silent "$T/$tgz")
B="$T/app/node_modules/.bin/bloodtts"
echo "pack: $tgz, $(wc -c < "$T/$tgz" | tr -d ' ') bytes; unpacked: $(du -sk "$T/app/node_modules/@canadian-ai/bloodtts" | cut -f1) KB; dependencies: $(ls "$T/app/node_modules" | grep -vc '^@canadian-ai$' || true)"

check "version" bash -c "'$B' version | grep -q 'bloodtts 0.1.0'"
check "help lists the launcher's commands" bash -c "'$B' --help | grep -q 'bloodtts mcp'"
out="$("$B" speak --text "Hello." --out "$T/x" 2>&1 || true)"; check "before setup, speak says what is missing" grep -q "no model files" <<< "$out"
out="$("$B" setup 2>&1 || true)"; check "setup without folders explains the licence steps" grep -q "accepts its terms themselves" <<< "$out"
out="$("$B" setup --models "$T" --voices "$VOICES" 2>&1 || true)"; check "setup refuses a folder without models" grep -q "no neutts-backbone" <<< "$out"
check "nothing saved after a refused setup" test ! -e "$T/config/config.json"
check "setup" bash -c "'$B' setup --models '$MODELS' --voices '$VOICES' --data '$DATA' | grep -q 'saved:'"
check "check after setup" bash -c "'$B' check --lang fr | grep -q 'ready:'"
check "speak" bash -c "'$B' speak --text 'You know the industry. We build the software.' --out '$T/a' 2> /dev/null && test -s '$T/a.wav' -a -s '$T/a.words.json' -a -s '$T/a.srt' -a -s '$T/a.cues.blood'"
if unshare -rn true 2> /dev/null; then
    check "offline repeat" bash -c "unshare -rn '$B' speak --text 'You know the industry. We build the software.' --out '$T/b' 2> /dev/null && cmp -s '$T/a.wav' '$T/b.wav'"
else
    check "repeat" bash -c "'$B' speak --text 'You know the industry. We build the software.' --out '$T/b' 2> /dev/null && cmp -s '$T/a.wav' '$T/b.wav'"
    echo "note: can't remove the network here (unshare): the repeat ran, but not offline"
fi

# The localhost endpoint.
port=$((20000 + RANDOM % 20000)); U="http://127.0.0.1:$port"
BLOODTTS_STUB_RTF=0.3 "$B" serve --port "$port" 2> "$T/serve.log" & server=$!
for _ in $(seq 1 50); do curl -s -o /dev/null "$U/healthz" && break; sleep 0.1; done
post() { curl -s -o "$T/r.json" -w '%{http_code}' -H 'content-type: application/json' "${@:2}" --data-binary "$1" "$U/v1/speech"; }
check "healthz" bash -c "curl -s '$U/healthz' | grep -q '\"ok\":true'"
check "info" bash -c "curl -s '$U/v1/info' | grep -q word_timings"
check "speech" test "$(post '{"text":"Bonjour à Montréal.","lang":"fr"}')" == 200
check "speech returns words and captions" jq -e '(.words | length) == 3 and (.srt | test("Montréal")) and .language == "fr" and (.licence | length) > 0' "$T/r.json"
check "audio is a WAV" bash -c "curl -s '$U$(jq -r .audio "$T/r.json")' | head -c 4 | grep -q RIFF"
check "not JSON is 400" test "$(post 'nope')" == 400
check "no text is 400" test "$(post '{"lang":"en"}')" == 400
check "bad language is 400" test "$(post '{"text":"hi","lang":"../x"}')" == 400
check "wrong content type is 415" test "$(curl -s -o /dev/null -w '%{http_code}' -H 'content-type: text/plain' --data-binary '{"text":"hi"}' "$U/v1/speech")" == 415
check "too much text is 413" test "$(post "{\"text\":\"$(head -c 21000 /dev/zero | tr '\0' a)\"}")" == 413
check "a web page (Origin header) is refused" test "$(post '{"text":"hi"}' -H 'origin: https://example.com')" == 403
check "another host name is refused" test "$(post '{"text":"hi"}' -H 'host: evil.example')" == 403
check "unknown path is 404" test "$(curl -s -o /dev/null -w '%{http_code}' "$U/v1/nothing")" == 404
long="$(tr '\n' ' ' < "$HERE/examples/script.en.txt" | sed 's/"/\\"/g')"
post "{\"text\":\"$long\"}" --max-time 1 > /dev/null 2>&1 || true        # the caller leaves after a second
start=$(date +%s); code="$(post '{"text":"Still here."}')"; took=$(($(date +%s) - start))
check "after a caller leaves, the next request is served promptly (${took}s)" test "$code" == 200 -a "$took" -le 5
check "no synthesis is left running" bash -c "! pgrep -f 'vendor/$platform/[b]loodtts render'"
kill "$server"; wait "$server" 2> /dev/null || true; server=""

# The MCP server.
mcp() { BLOODTTS_STUB_RTF="${RTF:-0}" "$B" mcp; }
{
    echo '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"smoke","version":"0"}}}'
    echo '{"jsonrpc":"2.0","method":"notifications/initialized"}'
    echo '{"jsonrpc":"2.0","id":2,"method":"tools/list"}'
    echo "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"speak\",\"arguments\":{\"text\":\"Vous connaissez l'industrie.\",\"lang\":\"fr\",\"out_dir\":\"$T/mcp-out\"}}}"
    echo '{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"info","arguments":{}}}'
    echo '{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"name":"speak","arguments":{"text":"hi","out_dir":"relative"}}}'
    echo '{"jsonrpc":"2.0","id":6,"method":"nope"}'
} | mcp > "$T/mcp.jsonl"
r() { jq -c "select(.id == $1)" "$T/mcp.jsonl"; }
check "mcp initialize" jq -e '.result.serverInfo.name == "bloodtts" and .result.capabilities.tools' <<< "$(r 1)"
check "mcp lists speak and info" jq -e '[.result.tools[].name] == ["speak", "info"]' <<< "$(r 2)"
check "mcp speak writes the files" bash -c "jq -e '.result.isError == false and (.result.content[0].text | fromjson | .word_count == 3 and .language == \"fr\")' <<< '$(r 3 | sed "s/'/'\\\\''/g")' > /dev/null && test -s '$T/mcp-out/narration.wav' -a -s '$T/mcp-out/narration.srt'"
check "mcp info" jq -e '.result.content[0].text | fromjson | .word_timings == true' <<< "$(r 4)"
check "mcp refuses a relative folder" jq -e '.result.isError == true' <<< "$(r 5)"
check "mcp unknown method" jq -e '.error.code == -32601' <<< "$(r 6)"
{
    echo "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"speak\",\"arguments\":{\"text\":\"$long\",\"out_dir\":\"$T/mcp-cancel\"}}}"
    sleep 1
    echo '{"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":7}}'
} | RTF=0.3 mcp > "$T/mcp2.jsonl"
check "mcp cancel stops the call" jq -e 'select(.id == 7) | .result.isError == true and (.result.content[0].text | test("cancelled"))' "$T/mcp2.jsonl"
check "a cancelled call leaves no audio" test ! -e "$T/mcp-cancel/narration.wav"

# Uninstall: the saved setup goes, the model files stay, the program goes.
check "uninstall forgets the setup" bash -c "'$B' uninstall | grep -q 'were not touched' && test ! -e '$T/config'"
check "model files are untouched" test -f "$MODELS/neutts-backbone-q8_0.gguf"
(cd "$T/app" && npm uninstall --silent @canadian-ai/bloodtts)
check "npm uninstall removes the program" test ! -e "$B"

echo "$pass passed, $fail failed"
exit $((fail > 0))
