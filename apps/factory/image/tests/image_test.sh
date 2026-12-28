#!/usr/bin/env bash
set -euo pipefail
tag="${1:?usage: image_test.sh TAG SIGNS}"
signs="${2:?usage: image_test.sh TAG SIGNS}"
[ -x "$signs" ] || { echo "image_test: $signs is no program: b2 build //apps/factory/image:image-signs" >&2; exit 2; }
docker version > /dev/null 2>&1 || { echo "image_test: no docker here, so nothing was checked" >&2; exit 2; }
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/factory-image.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
[ "$(stat -f -c %T "$work")" != tmpfs ] || { echo "image_test: $work is in memory, one check needs a disk: set TMPDIR" >&2; exit 2; }
mkdir -p "$work/repo" "$work/cache" "$work/brief" "$work/empty"
printf '%s\n' 'OPENCODE_API_KEY=fake-key-for-tests' > "$work/key"
printf '%s\n' 'fake-key-for-tests' > "$work/raw-key"
cp "$here/stub_opencode.sh" "$work/opencode"
chmod 755 "$work/opencode"
chmod 644 "$work/key" "$work/raw-key"
inside() {
  docker run --rm --init --name "factory-image-test-$$" --user=1000:1000 --cap-drop=ALL --security-opt=no-new-privileges \
    --read-only --tmpfs=/tmp:rw,nosuid,nodev,size=1073741824 --network=none --env=HOME=/tmp/home \
    --memory=2147483648 --memory-swap=2147483648 --ulimit=core=0 --cpus=2.000 --pids-limit=512 \
    --volume="$work/repo:/work/repo" --volume="$work/cache:/cache" --volume="$work/brief:/work/brief:ro" "$@"
}
check() {
  local name="$1" want="$2" have="$3"
  [ "$have" = "$want" ] || { echo "image_test: $name is \"$have\", not \"$want\"" >&2; exit 1; }
  echo "image_test: $name ok"
}
status() {
  local code=0
  "$@" > "$work/out" 2> "$work/err" || code=$?
  echo "$code"
}

inside "$tag" bash -euc '
  cd /work/repo
  git init --quiet .
  git config user.name test
  git config user.email test@factory.invalid
  printf "%s\n" one > kept.txt
  printf "%s\n" gone > gone.txt
  printf "%s\n" rules > AGENTS.md
  git init --quiet gate
  printf "%s\n" inner > gate/inner.txt
  git -C gate add -A
  git -C gate -c user.name=test -c user.email=test@factory.invalid commit --quiet -m inner
  git -c advice.addEmbeddedRepo=false add -A
  git commit --quiet -m base
  git sparse-checkout set --no-cone "*" "!AGENTS.md"
  git rev-parse HEAD' > "$work/base"
base="$(cat "$work/base")"

check "OpenCode is the version the Dockerfile names" "opencode v$(inside "$tag" printenv FACTORY_OPENCODE_VERSION)" \
  "$(inside "$tag" opencode --version)"
agy_version="$(inside "$tag" printenv FACTORY_AGY_VERSION || true)"
check "the Dockerfile names a version of agy" 0 "$([[ "$agy_version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; echo $?)"
check "agy is that version" "$agy_version" "$(inside "$tag" agy --version)"
check "CHROME names the wrapper" /opt/google/chrome/factory-chrome "$(inside "$tag" printenv CHROME)"
check "Chrome starts through CHROME" 1 "$(inside "$tag" bash -c '"$CHROME" --headless=new --dump-dom "data:text/html,<p>drawn</p>" 2> /dev/null' | grep -c '<p>drawn</p>')"

check "a second argument is refused" 64 "$(status inside "$tag" factory-agent opencode-go/a b)"
check "another provider is refused" 64 "$(status inside "$tag" factory-agent other/model)"
check "no brief is refused" 66 "$(status inside "$tag" factory-agent)"
printf '# task\n\nBase: %s\n' "$base" > "$work/brief/brief.md"
check "no key is refused" 66 "$(status inside "$tag" factory-agent)"
: > "$work/empty/key"
check "an empty key is refused" 66 "$(status inside --volume="$work/empty/key:/run/factory/model.key:ro" "$tag" factory-agent)"

for keyfile in key raw-key; do
  code="$(status inside --volume="$work/$keyfile:/run/factory/model.key:ro" \
    --volume="$work/opencode:/usr/local/bin/opencode:ro" "$tag" factory-agent)"
  check "the exit code is OpenCode's ($keyfile)" 7 "$code"
  check "stdout is the event stream, untouched ($keyfile)" "$(cat "$here/events.jsonl")" "$(cat "$work/out")"
  check "stderr has one readable line per event ($keyfile)" "$(cat "$here/events.log")" "$(cat "$work/err")"
done
mkdir -p "$work/repo/gate/toolchains/prefetched" "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin" "$work/toolchains/jui-tools/esbuild-1.2.2" \
  "$work/toolchains/jui-tools/wide-1/bin"
printf '#!/bin/sh\n' > "$work/toolchains/jui-tools/wide-1/bin/wide"
printf '#!/bin/sh\necho 1.2.3\n' > "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin/esbuild"
chmod 755 "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin/esbuild" "$work/toolchains/jui-tools/wide-1/bin/wide"
with_tools=(--volume="$work/toolchains:/work/repo/gate/toolchains/prefetched:ro" --env=STUB_TOOLS=1.2.3)
tools_left() { (cd "$work/cache/jui-tools" && find . -mindepth 1 -maxdepth 1 -printf '%P %y %l\n' | sort); }
left="esbuild-1.2.3 l /work/repo/gate/toolchains/prefetched/jui-tools/esbuild-1.2.3
esbuild-9.9.9 d 
wide-1 l /work/repo/gate/toolchains/prefetched/jui-tools/wide-1"
check "OpenCode finds the tool that is there, makes another beside it and changes none" 7 "$(status inside "${with_tools[@]}" \
  --volume="$work/key:/run/factory/model.key:ro" --volume="$work/opencode:/usr/local/bin/opencode:ro" "$tag" factory-agent)"
check "every folder with a program is linked, and no other" "$left" "$(tools_left)"
rm -r "$work/cache/jui-tools"
printf '#!/bin/sh\nexit 69\n' > "$work/ends"
chmod 755 "$work/ends"
check "69 from OpenCode is passed on as 1" 1 "$(status inside --volume="$work/key:/run/factory/model.key:ro" \
  --volume="$work/ends:/usr/local/bin/opencode:ro" "$tag" factory-agent)"

mkdir -p "$work/login/antigravity-cli/cache"
chmod 700 "$work/login" "$work/login/antigravity-cli"
made_access="ya29.made-up-access-token-for-tests"
made_refresh="made-up-refresh-token-of-another-form"
token="$work/login/antigravity-cli/antigravity-oauth-token-unified"
printf '{"token":{"access_token":"%s","refresh_token":"%s","token_type":"Bearer"}}\n' "$made_access" "$made_refresh" > "$token"
printf '{}\n' > "$work/login/antigravity-cli/cache/onboarding.json"
chmod 600 "$token"
cp "$here/stub_agy.sh" "$work/agy"
chmod 755 "$work/agy"
login_state() { (cd "$work/login" && find . -printf '%P %m %s %T@\n' | sort && find . -type f -exec sha256sum {} + | sort); }
mkdir -p "$work/way/haproxy" "$work/way_dead/haproxy" "$work/way_shut/haproxy" "$work/way_late/haproxy" "$work/way_full/haproxy"
cat > "$work/way/haproxy/ld-linux-x86-64.so.2" << 'S'
#!/usr/bin/python3 -I
import os, socket, ssl, sys, time
way = "/run/factory/out/"
if sys.argv[1:] != ["--library-path", way + "haproxy", way + "haproxy/haproxy", "-db", "-f", way + "bridge.cfg"]:
    sys.exit(1)
door = socket.create_server(("127.0.0.1", 443))
opens = time.monotonic() + (4 if os.path.exists(way + "late") else 0)
turns = 0
proof = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
proof.load_cert_chain(way + "ca.crt", way + "made.key")
while True:
    caller = door.accept()[0]
    try:
        if not os.path.exists(way + "shut") and time.monotonic() >= opens:
            with proof.wrap_socket(caller, server_side=True) as line:
                asked = line.recv(4096).startswith(b"GET /own-check ")
                said = 429 if os.path.exists(way + "full") else 403
                told = b""
                if asked and os.path.exists(way + "signin"):
                    with open(way + "signin", "rb") as counts:
                        lines = counts.read().split(b"\n")
                    if lines[turns] == b"gone":
                        os._exit(0)
                    told = b"x-factory-signin: " + lines[turns] + b"\r\n"
                    turns += 1
                line.sendall(b"HTTP/1.1 %d Said\r\n%sContent-Length: 0\r\nConnection: close\r\n\r\n" % (said if asked else 404, told))
    except OSError:
        pass
    caller.close()
S
cp "$work/way/haproxy/ld-linux-x86-64.so.2" "$work/way_shut/haproxy/"
cp "$work/way/haproxy/ld-linux-x86-64.so.2" "$work/way_late/haproxy/"
cp "$work/way/haproxy/ld-linux-x86-64.so.2" "$work/way_full/haproxy/"
touch "$work/way_shut/shut" "$work/way_late/late" "$work/way_full/full"
openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=made-up -addext "subjectAltName=DNS:oauth2.googleapis.com,DNS:api.anthropic.com" \
  -keyout "$work/made.key" -out "$work/made.crt" 2> /dev/null
printf '127.0.0.1 localhost oauth2.googleapis.com api.anthropic.com\n' > "$work/hosts"
printf '#!/bin/sh\nexit 1\n' > "$work/way_dead/haproxy/ld-linux-x86-64.so.2"
for name in way way_dead way_shut way_late way_full; do
  chmod 755 "$work/$name/haproxy/ld-linux-x86-64.so.2"
  touch "$work/$name/bridge.cfg"
  cp "$work/made.crt" "$work/$name/ca.crt"
  cp "$work/made.key" "$work/$name/made.key"
  (cd "$work/$name" && python3 -I -c 'import socket; socket.socket(socket.AF_UNIX).bind("out.sock")')
done
disk="--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777"
mounted=(--volume="$work/login:/run/factory/agy-login:ro" --volume="$work/agy:/usr/local/bin/agy:ro" --volume="$work/hosts:/etc/hosts:ro")
offline=("${mounted[@]}" "$disk")
with_login=("${offline[@]}" --volume="$work/way:/run/factory/out:ro")

check "agy without a model is refused" 64 "$(status inside "${with_login[@]}" "$tag" factory-agent agy)"
check "agy with another kind of model is refused" 64 "$(status inside "${with_login[@]}" "$tag" factory-agent agy other/model)"
check "a third argument is refused" 64 "$(status inside "${with_login[@]}" "$tag" factory-agent agy gemini-test more)"
check "agy without a login is refused" 66 "$(status inside "$tag" factory-agent agy gemini-test)"
check "the model key is no login" 66 "$(status inside --volume="$work/key:/run/factory/model.key:ro" "$tag" factory-agent agy gemini-test)"
mkdir -p "$work/empty/login/antigravity-cli"
: > "$work/empty/login/antigravity-cli/antigravity-oauth-token-unified"
check "an empty login is refused" 66 "$(status inside --volume="$work/empty/login:/run/factory/agy-login:ro" "$tag" factory-agent agy gemini-test)"
refused() { # NAME DOCKER-OPTION...: ends with 66, and no copy of the login is in the home folder
  local name="$1"
  shift
  check "$name" "66 none" "$(inside "${mounted[@]}" --volume="$work/way:/run/factory/out:ro" "$@" "$tag" bash -c \
    'code=0; factory-agent agy gemini-test > /dev/null 2>&1 || code=$?; [ -e "$HOME/.gemini" ] || echo "$code none"')"
}
swap=/sys/fs/cgroup/memory.swap.max
check "a run without a login cannot swap" 0 "$(inside "$tag" cat "$swap")"
check "a run with a login cannot swap" 0 "$(inside "${with_login[@]}" "$tag" cat "$swap")"
check "a harvest cannot swap" 0 "$(inside --rm "$tag" cat "$swap")"
refused "a container that may swap gets no copy of the login" "$disk" --memory-swap=4294967296
refused "nor does one whose swap limit cannot be read" "$disk" --volume="$work/empty:/sys/fs/cgroup:ro"
crash='cd /work/repo; sh -c "kill -SEGV \$\$"; find . -maxdepth 1 -name "core*" | wc -l; ulimit -H -c'
check "a crash in the clone leaves no core file" "0 0" "$(inside "$tag" bash -c "$crash" 2> /dev/null | paste -sd " ")"
check "the limit on core files cannot be raised" refused "$(inside "$tag" bash -c 'ulimit -c unlimited 2> /dev/null && echo raised || echo refused')"
refused "a container that may write core files gets no copy of the login" "$disk" --ulimit=core=-1
refused "without its own disk agy does not start"
refused "a disk that starts nothing is refused" --tmpfs=/run/factory/tmp:rw,nosuid,nodev,size=2147483648,mode=1777
refused "a home folder that starts programs is refused" "$disk" --env=HOME=/run/factory/tmp/home
check "no way out: no start" 69 "$(status inside "${offline[@]}" "$tag" factory-agent agy gemini-test)"
check "a way out that dies: no start" 69 \
  "$(status inside "${offline[@]}" --volume="$work/way_dead:/run/factory/out:ro" "$tag" factory-agent agy gemini-test)"
check "its port opens but nobody answers behind it: no start" 69 \
  "$(status inside "${offline[@]}" --volume="$work/way_shut:/run/factory/out:ro" "$tag" factory-agent agy gemini-test)"
check "and agy did not run" "factory-agent: the way out does not answer" "$(cat "$work/out" "$work/err")"
check "a way out that answers after 4 seconds is waited for" 7 \
  "$(status inside "${offline[@]}" --volume="$work/way_late:/run/factory/out:ro" "$tag" factory-agent agy gemini-test)"
check "the hour's requests are used up: no start, with a code of its own" "75 none" \
  "$(inside "${offline[@]}" --volume="$work/way_full:/run/factory/out:ro" "$tag" bash -c \
    'code=0; factory-agent agy gemini-test > /tmp/said 2>&1 || code=$?; [ -e "$HOME/.gemini" ] || echo "$code none"; cat /tmp/said >&2' 2> "$work/err")"
check "and it says so" "factory-agent: the runs before used up this hour's requests; try again in an hour" "$(cat "$work/err")"
before="$(login_state)"
check "the exit code is agy's" 7 "$(status inside "${with_login[@]}" "$tag" factory-agent agy gemini-test)"
check "the original login is unchanged" "$before" "$(login_state)"
signin() { # NAME BEFORE AFTER [AGY'S END]: the way out's counts of sign-ins asked, waiting since the last answer and refused, at the start and after agy
  cp -R "$work/way" "$work/way_$1" 2> /dev/null || [ -S "$work/way_$1/out.sock" ] || [ -d "$work/way_$1" ]
  printf '%s\n%s\n' "$2" "$3" > "$work/way_$1/signin"
  status inside "${offline[@]}" --volume="$work/way_$1:/run/factory/out:ro" --env=STUB_ENDS="${4:-1}" "$tag" factory-agent agy gemini-test
}
check "a sign-in without an answer has an exit code of its own" 76 "$(signin unanswered '3 0 0' '4 1 0')"
check "and it says so" "factory-agent: the sign-in server gave no answer; the login is not to blame" "$(grep -v 'error output' "$work/err")"
check "a sign-in that was refused stays agy's" 1 "$(signin refused '3 0 0' '4 0 1')"
check "and so does one refused after another had no answer" 1 "$(signin both '0 0 0' '2 0 1')"
check "a sign-in that was answered stays agy's" 1 "$(signin answered '3 0 0' '4 0 0')"
check "and so does one answered after another had no answer" 1 "$(signin later '3 0 0' '5 0 0')"
check "no sign-in at all stays agy's" 1 "$(signin unasked '3 1 0' '3 1 0')"
check "the highest end that is agy's own is still looked at" 76 "$(signin high '3 0 0' '4 1 0' 127)"
check "and the lowest end by a signal is not" 128 "$(signin first '3 0 0' '4 1 0' 128)"
check "agy killed for memory stays killed" 137 "$(signin killed '3 0 0' '4 1 0' 137)"
check "and so does agy told to end" 143 "$(signin told '3 0 0' '4 1 0' 143)"
check "a way out that is gone after agy gave no answer either" 76 "$(signin gone '3 0 0' gone)"
check "a way out that does not count says nothing" 1 "$(signin nocount '' '')"
check "agy that succeeded keeps its end" 0 "$(signin fine '3 0 0' '4 1 0' 0)"
check "76 from agy itself is not the 76 of no answer" 1 \
  "$(status inside "${with_login[@]}" --env=STUB_ENDS=76 "$tag" factory-agent agy gemini-test)"
rm -r "$work/cache/jui-tools"
check "agy finds the tool that is there, makes another beside it and changes none" 7 \
  "$(status inside "${with_login[@]}" "${with_tools[@]}" "$tag" factory-agent agy gemini-test)"
check "and what is there for agy is the same" "$left" "$(tools_left)"
check "a second start in the same place changes nothing" "7 $left" \
  "$(status inside "${with_login[@]}" "${with_tools[@]}" "$tag" factory-agent agy gemini-test) $(tools_left)"
check "69 from agy itself is not the 69 of a missing way out" 1 \
  "$(status inside "${with_login[@]}" --env=STUB_ENDS=69 "$tag" factory-agent agy gemini-test)"
check "and the log keeps the true one" 1 "$(grep -c '^factory-agent: agy ended with 69;' "$work/err")"
check "75 from agy itself is not the 75 of a full count" 1 \
  "$(status inside "${with_login[@]}" --env=STUB_ENDS=75 "$tag" factory-agent agy gemini-test)"
check "its neighbours pass as they are" "68 70" "$(status inside "${with_login[@]}" --env=STUB_ENDS=68 "$tag" factory-agent agy gemini-test) \
$(status inside "${with_login[@]}" --env=STUB_ENDS=70 "$tag" factory-agent agy gemini-test)"
status inside "${with_login[@]}" "$tag" factory-agent agy gemini-test > /dev/null
check "the last message is in the log" 1 "$(grep -c '^agent: Said\.$' "$work/err")"
check "the event stream is whole" 5 "$(jq -c .event "$work/out" | grep -c .)"
check "no token is in the stream or the log" 0 "$(cat "$work/out" "$work/err" | grep -c 'made-up\|renewed\|eyJ' || true)"
check "a token split over two texts leaves the rest readable" "I say [login] and no more." \
  "$(jq -rj 'select(.step_update.step_index == 2) | .step_update.text_delta' "$work/out")"
check "a token without an end is not held for ever" "[login]" "$(inside "${with_login[@]}" "$tag" bash -c '
  { jq -ncr --arg part "$(printf "a%.0s" {1..100})" "range(200) | {event: \"step_update\", step_update: {step_index: 1, step_type: \"agent_response\",
    state: \"ACTIVE\", text_delta: (if . == 0 then \"ya29.\" else \$part end)}}"; sleep 40; } \
    | timeout 20 factory-log --agy-login /run/factory/agy-login/antigravity-cli/antigravity-oauth-token-unified 2> /dev/null &
  wait $!' | jq -rj .step_update.text_delta)"
check "the tokens' places are marked" 1 "$(grep -c '^run_command DONE: cat \[login\] \[login\] \[login\] \[login\] \[login\]$' "$work/err")"
check "no sign-in address is shown" 0 "$(cat "$work/out" "$work/err" | grep -c 'accounts\.invalid\|https:' || true)"
check "but that there was something is said" 1 "$(grep -c '^factory-agent: agy wrote to its error output' "$work/err")"
check "nothing of the login is in the cache or the clone" "" "$(grep -rl 'made-up\|renewed' "$work/cache" "$work/repo" || true)"
check "the copy is removed after the run" "7 gone" "$(inside "${with_login[@]}" "$tag" \
  bash -c 'code=0; factory-agent agy gemini-test > /dev/null 2>&1 || code=$?; [ -e "$HOME/.gemini" ] || echo "$code gone"')"
for renews in place rename; do
  inside "${with_login[@]}" --env=STUB_RENEWS="$renews" "$tag" bash -c \
    'for turn in 1 2 3 4 5 6 7 8 9 10 11 12; do factory-agent agy gemini-test 2>&1 || true; rm -rf /tmp/factory-agy; done' > "$work/renewed"
  check "a login renewed at the start is hidden ($renews)" 0 "$(grep -c 'made-up\|renewed\|eyJ' "$work/renewed" || true)"
  check "and no run loses its events ($renews)" 12 "$(grep -c '^agent: Said\.$' "$work/renewed" || true)"
done
check "a login folder on a disk is refused" 66 "$(status inside "${with_login[@]}" --env=HOME=/cache/home "$tag" factory-agent agy gemini-test)"
check "nothing of the login was written there" "" "$(grep -rl 'made-up\|renewed' "$work/cache" || true)"
for text in 'no document' '' '{}' '{"expiry":"2026-01-01T00:00:00Z","scope":"https://auth.invalid/all"}'; do
  printf '%s\n' "$text" > "$token"
  check "a login without a known token does not start: ${text:-one empty line}" 66 \
    "$(status inside "${with_login[@]}" "$tag" factory-agent agy gemini-test)"
  check "nothing of it is said" "factory-agent: the login holds no token that the log could hide" "$(cat "$work/err")"
done
login_log() {
  docker run --rm --interactive --user=1000:1000 --cap-drop=ALL --read-only --tmpfs=/tmp --network=none --volume="$token:/login:ro" \
    "$tag" factory-log --agy-login /login 2>&1
}
said() { jq -cn --arg text "$1" '{event: "result", result: {status: "SUCCESS", response: $text}}'; }
old=opaque-made-up-access-000000
other=opaque-made-up-refresh-1111111111
refresh=1//0made-up-refresh-1111111111
for text in "{\"token\":{\"access\":\"$old\",\"refresh\":\"$other\"}}" "{\"a\":{\"value\":\"$old\"},\"b\":\"{\\\"c\\\":\\\"$other\\\"}\"}" \
  "[\"$old\",\"$other\"]" "{\"a\":\"opaque-made-up-access\",\"b\":\"$old\",\"c\":\"$other\"}"; do
  printf '%s\n' "$text" > "$token"
  check "a token is hidden whatever its field is called: ${text:0:12}" 0 "$({ said "$old $other"; printf '{"%s":"x"}\n' "$old"; } | login_log | grep -c 'made-up\|000\|111' || true)"
done
for text in "$(said "{\"r\":\"${refresh//\//\\/}\"}")" "{\"event\":\"other\",\"text\":\"${refresh//\//\\/}\"}" "{\"event\":\"other\",\"text\":\"${refresh//\//\\u002f}\"}" \
  "no event ${refresh}" "$(said "x 1\\/\\/0renewed-by-someone")"; do
  check "a token with escaped slashes is hidden: ${text:0:20}" 0 "$(printf '%s\n' "$text" | login_log | grep -c 'made-up\|renewed' || true)"
done
long="$(head -c 20000 /dev/zero | tr '\0' q)"
check "a token without an end shows nothing" 0 "$({ for piece in "ya29.${long:0:9000}" "${long:0:9000}" "$long" q; do
  jq -cn --arg piece "$piece" '{event: "step_update", step_update: {step_index: 1, step_type: "agent_response", text_delta: $piece}}'; done; } | login_log | grep -c qqq || true)"
check "clean events are not touched" "$(cat "$here/agy.jsonl")" "$(login_log < "$here/agy.jsonl" 2> /dev/null | grep '^{')"

check "factory-log handles agy events" 0 "$(status inside --volume="$here/agy.jsonl:/work/agy.jsonl:ro" \
  "$tag" env OPENCODE_API_KEY=fake-key-for-tests bash -c 'factory-log < /work/agy.jsonl')"
check "stdout is the agy event stream, untouched" "$(cat "$here/agy.jsonl")" "$(cat "$work/out")"
check "stderr has one readable line per agy event" "$(cat "$here/agy.log")" "$(cat "$work/err")"

check "Claude Code is the version the Dockerfile names" "$(inside "$tag" printenv FACTORY_CLAUDE_VERSION) (Claude Code)" \
  "$(inside "$tag" claude --version)"
check "it is the program with the pinned sum" "$(inside "$tag" printenv FACTORY_CLAUDE_SHA256)" \
  "$(inside "$tag" sha256sum /usr/local/bin/claude | cut -c 1-64)"
real_program() {
  inside "$@" "$tag" bash -c 'mkdir -p "$HOME"; CLAUDE_CONFIG_DIR="$HOME/.claude" timeout 30 claude -p Hello --verbose --output-format stream-json \
    --permission-mode dontAsk --model claude-opus-5-6 --settings /etc/factory/claude.json < /dev/null' 2> /dev/null || true
}
made=sk-ant-oat01-made_up_for_tests-0123456789-0123456789
real_program > "$work/nobody"
real_program --env=CLAUDE_CODE_OAUTH_TOKEN="$made" --env=ANTHROPIC_BASE_URL=http://127.0.0.1:9 --env=CLAUDE_CODE_MAX_RETRIES=0 > "$work/somebody"
check "without a login and a network it says so" '["assistant","authentication_failed",null] ["result",null,true]' \
  "$(jq -c 'select(.type == "assistant" or .type == "result") | [.type, .error, .is_error]' "$work/nobody" | paste -sd ' ')"
check "and agentrow reads a missing login in it" "login failed " "$("$signs" claude < "$work/nobody")"
listed="$(sed -n 's/^Tools of Claude Code: //p' "$here/../README.md" | tr -d '`.,')"
check "the settings allow the tools of the README" "$listed" "$(jq -r '.permissions.allow | sort | join(" ")' "$here/../claude.json")"
for who in nobody somebody; do
  opened() { jq -r 'select(.subtype == "init") | '"$1" "$work/$who"; }
  check "it has these tools and no other ($who signed in)" "$listed" "$(opened '.tools | sort | join(" ")')"
  check "it keeps no memory of its own, has no helpers and no servers ($who signed in)" "null 0 0" \
    "$(opened '"\(.memory_paths) \(.agents | length) \(.mcp_servers | length)"')"
done
printf '%s\n' "$made" > "$work/claude-token"
cp "$here/stub_claude.sh" "$work/claude"
chmod 755 "$work/claude"
away=(--volume="$work/claude:/usr/local/bin/claude:ro" --volume="$work/hosts:/etc/hosts:ro" "$disk")
ready=("${away[@]}" --volume="$work/way:/run/factory/out:ro")
as_claude=("${ready[@]}" --volume="$work/claude-token:/run/factory/claude-token:ro")
check "Claude Code without a model is refused" 64 "$(status inside "${as_claude[@]}" "$tag" factory-agent claude)"
check "Claude Code with another kind of model is refused" 64 "$(status inside "${as_claude[@]}" "$tag" factory-agent claude gemini-test)"
check "Claude Code without a login is refused" "66 factory-agent: no login at /run/factory/claude-token" \
  "$(status inside "${ready[@]}" "$tag" factory-agent claude claude-test) $(cat "$work/err")"
for text in '' 'fake-key-for-tests' "$made more"; do
  printf '%s\n' "$text" > "$work/other-token"
  check "a login of another form is refused, and nothing of it is said" "66 0" "$(status inside "${ready[@]}" \
    --volume="$work/other-token:/run/factory/claude-token:ro" "$tag" factory-agent claude claude-test) $(grep -c 'fake\|made_up' "$work/err" || true)"
done
check "Claude Code without a way out does not start" 69 "$(status inside "${away[@]}" \
  --volume="$work/claude-token:/run/factory/claude-token:ro" "$tag" factory-agent claude claude-test)"
check "nor in a container that may swap" 66 "$(status inside "${as_claude[@]}" --memory-swap=4294967296 "$tag" factory-agent claude claude-test)"
check "nor where a core file may be written" 66 "$(status inside "${as_claude[@]}" --ulimit=core=-1 "$tag" factory-agent claude claude-test)"
check "nor with a home folder on a disk" 66 "$(status inside "${as_claude[@]}" --env=HOME=/cache/home "$tag" factory-agent claude claude-test)"
rm -rf "$work/cache/home"
check "nor without its own disk" 66 "$(status inside --volume="$work/claude:/usr/local/bin/claude:ro" --volume="$work/hosts:/etc/hosts:ro" \
  --volume="$work/way:/run/factory/out:ro" --volume="$work/claude-token:/run/factory/claude-token:ro" "$tag" factory-agent claude claude-test)"
check "the exit code is that of Claude Code" 7 "$(status inside "${as_claude[@]}" "$tag" factory-agent claude claude-test)"
check "its log has one readable line per event" "$(cat "$here/claude.log")" "$(cat "$work/err")"
check "its event stream is whole" 6 "$(jq -c .type "$work/out" | grep -c .)"
check "its login is in neither" 0 "$(cat "$work/out" "$work/err" | grep -c 'sk-ant\|made_up\|renewed' || true)"
check "nothing of the login stays in the cache or the clone" "" "$(grep -rl 'sk-ant' "$work/cache" "$work/repo" || true)"
check "a refused login has the code of no login" "66 1" \
  "$(status inside "${as_claude[@]}" --env=STUB_ENDS=login "$tag" factory-agent claude claude-test) $(grep -c '^factory-agent: the login was refused$' "$work/err")"
check "words about it in an answer do not" 0 "$(status inside "${as_claude[@]}" --env=STUB_ENDS=0 "$tag" factory-agent claude claude-test)"
check "69 from Claude Code is passed on as 1" 1 "$(status inside "${as_claude[@]}" --env=STUB_ENDS=69 "$tag" factory-agent claude claude-test)"

inside "$tag" bash -euc '
  cd /work/repo
  printf "%s\n" two >> kept.txt
  rm gone.txt
  printf "%s\n" new > new.txt
  printf "%s\n" planted > AGENTS.md
  mkdir -p .git/factory
  printf "%s\n" "{\"checks\":[]}" > .git/factory/result.json'
check "harvest exits 0" 0 "$(status inside "$tag" factory-harvest)"
check "harvest names the files" "AGENTS.md gone.txt kept.txt new.txt " \
  "$(sed -n 's/^diff --git a\/\([^ ]*\) .*/\1/p' "$work/out" | tr '\n' ' ')"
check "a rewritten hidden file is in the patch, not dropped" 1 "$(grep -c '^+planted$' "$work/out")"
check "stderr is the report" '{"checks":[]}' "$(cat "$work/err")"
cp "$work/out" "$work/patch"
check "the clone's own index is untouched" "" "$(inside "$tag" git -C /work/repo diff --cached --name-only)"

hands_out() {
  local name="$1" code
  shift
  code="$(docker_code "$@")"
  check "$name: the harvest exits 0" 0 "$code"
  cmp -s "$work/patch" "$work/harvested" || { echo "image_test: $name: the patch is another" >&2; exit 1; }
  cmp -s "$work/want" "$work/said" || { echo "image_test: $name: the report is \"$(head -c 200 "$work/said")\"" >&2; exit 1; }
  echo "image_test: $name: the patch and the report ok"
}
docker_code() {
  local code=0
  inside --volume="$work/told:/work/repo/.git/factory/result.json:ro" "$@" "$tag" factory-harvest > "$work/harvested" 2> "$work/said" || code=$?
  echo "$code"
}
same() { printf "$2" > "$work/told"; cp "$work/told" "$work/want"; hands_out "$1"; }
first() { printf "$2" > "$work/told"; printf '%s\n' "$3" > "$work/want"; hands_out "$1"; }
none() { printf "$2" > "$work/told"; : > "$work/want"; hands_out "$1"; }
row() { head -c "$1" /dev/zero | tr '\0' "$2"; }
behind="made-up-key-behind-the-report"
same "a report with odd white space, other letters and any number" '\r\n\t {"a" :\t"\xd0\xb6 \\u00e9 \xe6\x97\xa5",\n\n"b":[ 1.50,1E400 ] , "b":2 }  \n\n'
same "a report without a last newline" '{"checks":[]}'
same "a report of the largest size" "{\"a\":\"$(row 16376 b)\"}"
first "a report with a stray word behind it" '{\n "note": "\xd0\xb6"\n}\nEOF' '{"note":"ж"}'
first "a report with NUL bytes behind it" '{"a":1}\0\0' '{"a":1}'
first "a report with a brace too many" '{"a":[{}]}}\n' '{"a":[{}]}'
first "two reports" "{\"a\":1}\n{\"b\":\"$behind\"}\n" '{"a":1}'
first "a report with a key behind it" "{\"a\":1}\n$behind {\n" '{"a":1}'
first "a key in JSON escapes is written plain" '{"a":"\\u006dade-up\\u002dkey"}EOF' '{"a":"made-up-key"}'
first "a name that is there twice" '{"a":1,"a":2}EOF' '{"a":2}'
first "bytes that are no UTF-8" '{"a":"\xff"}EOF' '{"a":"�"}'
first "a long fraction keeps its digits" '{"a":0.1234567890123456789012345}EOF' '{"a":0.1234567890123456789012345}'
none "an empty report" ''
none "white space" ' \n\n'
none "a report of words" 'all is done\n'
none "a cut report" '{"checks":[{"item":"it"}'
none "a cut report before a whole one" '{"a":[1, {"b":2}\n'
none "words before the report" 'done {"a":1}\n'
none "a list" '[{"a":1}]\n'
none "a list before the report" '[] {"a":1}\n'
none "a number before the report" '1 {"a":1}\n'
none "a text" '"done"\n'
none "a NUL byte in the report" '{"a":"b\0c"}\n'
none "a number too large, with a word behind the report" '{"a":[{"b":1e999}]}EOF'
none "a number of 30 digits, with a word behind the report" '{"a":-123456789012345678901234567890}EOF'
none "no number at all, with a word behind the report" '{"a":nan}EOF'
none "a deep report" "{\"a\":$(row 8000 '[')$(row 8000 ']')}"
none "a deep report with a word behind it" "{\"a\":$(row 8000 '[')$(row 8000 ']')}EOF"
none "a report one byte over the limit" "{\"a\":\"$(row 16377 b)\"}"
first "a report that is as large as the limit when it is written anew" "{\"a\":\"$(row 2000 '\177')$(row 4375 b)\"}EOF" \
  "{\"a\":\"$(printf '\\u007f%.0s' $(seq 2000))$(row 4375 b)\"}"
none "a report that is one byte over it then" "{\"a\":\"$(row 2000 '\177')$(row 4376 b)\"}EOF"
none "a report that grows far over it" "{\"a\":\"$(row 4000 '\177')\"}EOF"
printf '{"a":1}\n' > "$work/told"
chmod 000 "$work/told"
: > "$work/want"
hands_out "a report that cannot be read"
chmod 644 "$work/told"
for ends in 'exit 1' 'kill -SEGV $$' 'exec sleep 100'; do
  printf '#!/bin/sh\nprintf "{\\"half\\":"\necho told >&2\n%s\n' "$ends" > "$work/jq"
  chmod 755 "$work/jq"
  hands_out "a jq that does \"$ends\"" --volume="$work/jq:/usr/bin/jq:ro"
done
printf '#!/bin/sh\necho ran >> /cache/ran\n' > "$work/cache/jq"
chmod 755 "$work/cache/jq"
cp "$work/cache/jq" "$work/cache/timeout"
printf 'def first(any): {"a":"another"};\n' > "$work/cache/.jq"
printf '{"a":1}EOF' > "$work/told"
printf '{"a":1}\n' > "$work/want"
hands_out "programs and settings of the agent" --env=PATH=/cache:/usr/local/bin:/usr/bin:/bin --env=HOME=/cache
check "none of them ran" "" "$(cat "$work/cache/ran" 2> /dev/null || true)"
rm -f "$work/cache/jq" "$work/cache/timeout" "$work/cache/.jq"
check "nothing of a report stays in the cache" "" "$(find "$work/cache" -maxdepth 1 -name "harvest.*")"

inside "$tag" bash -euc '
  cd /work/repo
  printf "%s\n" "#!/bin/sh" "echo ran >> /cache/ran" "exec cat" > /cache/program
  chmod 755 /cache/program
  for where in . gate; do
    git -C "$where" config filter.own.clean /cache/program
    git -C "$where" config filter.own.process /cache/program
    git -C "$where" config diff.own.textconv /cache/program
    git -C "$where" config core.fsmonitor /cache/program
    printf "%s\n" "* filter=own diff=own" > "$where/.git/info/attributes"
  done
  printf "%s\n" changed > gate/inner.txt
  git update-index --assume-unchanged kept.txt
  rm -f /cache/ran'
check "a clone with programs in its settings is harvested" 0 "$(status inside "$tag" factory-harvest)"
check "no program of the clone's settings ran" "" "$(cat "$work/cache/ran" 2> /dev/null || true)"
check "the patch is the same with those settings" "$(sha256sum < "$work/patch")" "$(sha256sum < "$work/out")"
check "nothing of the harvest stays in the cache" "" "$(find "$work/cache" -maxdepth 1 -name "harvest.*")"
inside "$tag" bash -euc '
  cd /work/repo/gate
  git -c core.fsmonitor=false -c filter.own.process= -c filter.own.clean= -c user.name=test -c user.email=test@factory.invalid \
    commit --quiet --allow-empty -m moved
  rm -f /cache/ran'
check "a moved submodule is harvested" 0 "$(status inside "$tag" factory-harvest)"
check "a moved submodule is in the patch" 1 "$(grep -c '^diff --git a/gate b/gate$' "$work/out")"
check "still no program ran" "" "$(cat "$work/cache/ran" 2> /dev/null || true)"

cp "$work/out" "$work/patch"
inside "$tag" bash -euc '
  cd /work/repo
  mv .git/objects /cache/lent
  mkdir -p .git/objects/info .git/objects/pack
  echo /cache/lent > .git/objects/info/alternates'
check "a clone that borrows its objects is harvested" 0 "$(status inside "$tag" factory-harvest)"
check "the patch is the same with borrowed objects" "$(sha256sum < "$work/patch")" "$(sha256sum < "$work/out")"
inside "$tag" bash -euc 'cd /work/repo; mv /cache/lent /cache/away'
check "objects that are not in the box: refused, nothing is fetched" 70 "$(status inside "$tag" factory-harvest)"
inside "$tag" bash -euc 'cd /work/repo; rm -r .git/objects; mv /cache/away .git/objects'

inside "$tag" bash -euc 'cd /work/repo; mv .git/index .git/kept; ln -s /dev/zero .git/index'
check "an index that links to /dev/zero is refused" 70 "$(status inside "$tag" factory-harvest)"
inside "$tag" bash -euc 'cd /work/repo; rm .git/index; mkfifo .git/index'
check "an index that is no file is refused" 70 "$(status timeout 20 docker run --rm --init --user=1000:1000 --cap-drop=ALL \
  --read-only --tmpfs=/tmp --network=none --env=HOME=/tmp/home --volume="$work/repo:/work/repo" --volume="$work/cache:/cache" \
  --volume="$work/brief:/work/brief:ro" "$tag" timeout 10 factory-harvest)"
inside "$tag" bash -euc 'cd /work/repo; rm .git/index; truncate -s 67108865 .git/index'
check "an index over the limit is refused" 70 "$(status inside "$tag" factory-harvest)"
check "a refused index leaves nothing in the cache" "" "$(find "$work/cache" -maxdepth 1 -name "harvest.*")"
inside "$tag" bash -euc 'cd /work/repo; mv .git/kept .git/index'

inside "$tag" bash -euc 'cd /work/repo; ln -sf /etc/hostname .git/factory/result.json; head -c 600000 /dev/zero | tr "\0" a > big.txt'
check "a large harvest exits 0" 0 "$(status inside "$tag" factory-harvest)"
check "a large patch is cut one byte over the limit" 262145 "$(stat -c %s "$work/out")"
check "a linked report is not read" "" "$(cat "$work/err")"

inside "$tag" bash -euc 'cd /work/repo; git checkout -q -- .; git clean -qfd; head -c 1000 /dev/zero | tr "\0" a > big.txt'
check "a small harvest exits 0" 0 "$(status inside "$tag" factory-harvest)"
fill=$((262144 - $(stat -c %s "$work/out") + 1000))
inside "$tag" bash -euc "cd /work/repo; head -c $fill /dev/zero | tr '\0' a > big.txt"
check "the largest allowed patch is harvested under 2 GiB" 0 "$(status inside "$tag" factory-harvest)"
check "the largest allowed patch is whole" 262144 "$(stat -c %s "$work/out")"

: > "$work/brief/brief.md"
check "a brief without a base is refused" 65 "$(status inside "$tag" factory-harvest)"
stays="factory-image-stays-$$"
docker run --init --name "$stays" --network=none --user=1000:1000 --cap-drop=ALL "$tag" \
  bash -c 'trap "" TERM; sleep 300' > /dev/null 2>&1 &
client=$!
for _ in $(seq 60); do
  [ -z "$(docker ps -q --filter "name=^$stays\$")" ] || break
  sleep 1
done
kill -KILL "$client"
wait "$client" 2> /dev/null || true
check "a container outlives its killed client" 1 "$(docker ps -q --filter "name=^$stays\$" | grep -c .)"
check "it is removed by name" 0 "$(status docker rm -f "$stays")"
check "and it is gone" "" "$(docker ps -aq --filter "name=^$stays\$")"
check "removing it again is no failure" 0 "$(status docker rm -f "$stays")"
echo "image_test: ok"
