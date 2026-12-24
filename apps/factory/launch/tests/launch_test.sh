#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
launch="$here/../launch"
call="$here/../factory-call"
work="$(mktemp -d "${TMPDIR:-/tmp}/launch-test.XXXXXX")"
started=()
cleanup() {
  local pid file
  for file in "$work/fetch.pid" "$work/fetch.helper.pid"; do
    [ ! -s "$file" ] || kill -KILL "$(cat "$file")" 2> /dev/null || true
  done
  for pid in "${started[@]}"; do kill -KILL "$pid" 2> /dev/null || true; done
  rm -rf -- "$work"
}
trap cleanup EXIT
mkdir -p "$work/bin" "$work/toolchains" "$work/gh"
cp "$here/stand_in" "$work/bin/stand_in"
for name in docker git factory jui factory-said; do ln -s stand_in "$work/bin/$name"; done
for name in gh curl; do ln -s stand_in "$work/bin/$name"; done
export PATH="$work/bin:$PATH" STAND_IN="$work" STAND_IN_FORMS="$here/../../leaks/factory-scan"
printf '%s\n' planted-model-key-0123456789 > "$work/key"
chmod 600 "$work/key"
digest="sha256:$(printf 'a%.0s' {1..64})"
cat > "$work/settings" <<SETTINGS
FACTORY_AGENT_IMAGE=factory-run@$digest
FACTORY_MODEL_KEY_FILE=$work/key
FACTORY_SCAN_FILE=$work/bin/stand_in
FACTORY_TOOLCHAINS=$work/toolchains
FACTORY_GH_CONFIG_DIR=$work/gh
FACTORY_JUI_URL=https://example.invalid/jui a b "quoted" \$(touch $work/injected)
FACTORY_GATE_URL=https://example.invalid/gate
SETTINGS
cp "$work/settings" "$work/good"

fail() {
  echo "launch_test: $*" >&2
  exit 1
}
check() {
  local name="$1" want="$2" have="$3"
  [ "$have" = "$want" ] || fail "$name is \"$have\", not \"$want\""
  echo "launch_test: $name ok"
}
await() {
  local left=200
  until "$@" 2> /dev/null; do
    left=$((left - 1))
    [ "$left" -gt 0 ] || fail "waited too long for: $*"
    sleep 0.1
  done
}
gone() { ! kill -0 "$(cat "$work/$1.pid")" 2> /dev/null; }
run() {
  rm -f "$work/factory.pid" "$work/jui.pid"
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --jui "$work/bin/jui" --settings "$work/settings" "$@" \
    > "$work/out" 2>&1 &
  runner=$!
  started+=("$runner")
}
ended() {
  code=0
  wait "$runner" || code=$?
}

run
await test -s "$work/jui.pid"
check "the directory mode" 700 "$(stat -c %a "$work/dir")"
check "the scan shows first that it finds a token, also for opencode" "--self-test" "$(cat "$work/scan.words")"
check "the credentials mode" 600 "$(stat -c %a "$work/dir/credentials")"
check "the socket mode" 600 "$(stat -c %a "$work/dir/ui.sock")"
check "an older window connects to the socket and gets no title" "--connect unix:$work/dir/ui.sock" "$(cat "$work/jui.words")"
check "the URL is text" "FACTORY_JUI_URL=https://example.invalid/jui a b \"quoted\" \$(touch $work/injected)" \
  "$(grep '^FACTORY_JUI_URL=' "$work/dir/credentials")"
check "no label is made up" 0 "$(grep -c '^FACTORY_ISSUE_LABEL=' "$work/dir/credentials" || true)"
[ ! -e "$work/injected" ] || fail "a setting was run as a command"
second=0
"$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window > "$work/second" 2>&1 || second=$?
check "a second launch is refused" 2 "$second"
grep -q 'another launch' "$work/second" || fail "the refusal does not say why"

printf '%s\n' '{"jsonrpc":"2.0","id":1,"result":{"content":[{"type":"text","text":"two runs"}],"isError":false}}' > "$work/answer"
check "factory-call prints the text" "two runs" "$("$call" --dir "$work/dir" status '{"issue":7}')"
token="$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
grep -q "Cf-Access-Jwt-Assertion: $token" "$work/curl.config" || fail "the token is not in curl's config"
if grep -q "$token" "$work/curl.words"; then fail "the token is in curl's arguments"; fi
grep -q '"name":"factory","arguments":{"action":"status","issue":7}' "$work/curl.words" || fail "the body is not the call"
printf '%s\n' '{"jsonrpc":"2.0","id":1,"result":{"content":[{"type":"text","text":"refused"}],"isError":true}}' > "$work/answer"
check "a tool error exits 1" 1 "$(set +e; "$call" --dir "$work/dir" add > /dev/null 2>&1; echo $?)"
rm "$work/answer"
check "no answer exits 2" 2 "$(set +e; "$call" --dir "$work/dir" status > /dev/null 2>&1; echo $?)"

kill -TERM "$(cat "$work/jui.pid")"
ended
check "a closed window ends the factory with 0" 0 "$code"
gone factory || fail "the factory is still running"
for secret in "$token" planted-model-key; do
  if grep -r -q "$secret" "$work/out" "$work/dir/factory.log"; then fail "a secret was printed"; fi
done
echo "launch_test: no secret in the output ok"

run
await test -s "$work/jui.pid"
check "the token is kept" "$token" "$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
kill -TERM "$runner"
ended
check "SIGTERM ends the launcher with the factory's code" 0 "$code"
gone factory || fail "the factory is still running"
gone jui || fail "the window is still running"

rm "$work/bin/jui"
{ cat "$here/stand_in"; echo ': "[--title TEXT]"'; } > "$work/bin/jui"
chmod +x "$work/bin/jui"
run
await test -s "$work/jui.pid"
check "a window that takes a title is called Factory" "--connect unix:$work/dir/ui.sock --title Factory" "$(cat "$work/jui.words")"
kill -TERM "$(cat "$work/factory.pid")"
ended
check "a factory that ends first is an error" 1 "$code"
gone jui || fail "the window is still running"

export STAND_IN_FACTORY=dies
run
ended
check "a factory that dies before its socket is an error" 1 "$code"
grep -q 'ended before' "$work/out" || fail "it does not say that the factory ended"
grep -q 'stand-in factory: broken' "$work/out" || fail "the log's last lines are not shown"
unset STAND_IN_FACTORY

rm -f "$work/fetch.count" "$work/fetch.pid" "$work/fetch.helper.pid" "$work/fetch.held_lock"
export STAND_IN_FETCH=hang STAND_IN_FETCH_LOCK_FD=1
run --refresh 1 --fetch-timeout 1
await test -s "$work/jui.pid"
grep -q 'took longer than 1 s' "$work/out" || fail "the warning does not name the fetch timeout"
[ ! -e "$work/fetch.held_lock" ] || fail "a fetch child inherited lock descriptor 9"
gone fetch || fail "the hung fetch is still running"
gone fetch.helper || fail "the hung fetch's helper is still running"
await bash -c "[ \"\$(cat '$work/fetch.count' 2>/dev/null || echo 0)\" -ge 3 ]"
kill -TERM "$runner"
ended
echo "launch_test: hung fetch timed out and refreshed ok"

rm -f "$work/fetch.count" "$work/fetch.pid" "$work/fetch.helper.pid" "$work/fetch.held_lock"
export STAND_IN_FETCH=hang_always
run --refresh 1 --fetch-timeout 30
await test -s "$work/fetch.helper.pid"
kill -TERM "$runner"
ended
gone fetch || fail "the startup fetch is still running after SIGTERM"
gone fetch.helper || fail "the startup fetch's helper is still running after SIGTERM"
[ ! -e "$work/fetch.held_lock" ] || fail "a fetch child inherited lock descriptor 9"
echo "launch_test: stop during startup fetch ok"

rm -f "$work/fetch.count" "$work/fetch.pid" "$work/fetch.helper.pid" "$work/fetch.held_lock"
export STAND_IN_FETCH=hang_after_two
run --refresh 1 --fetch-timeout 30
await test -s "$work/jui.pid"
await test -s "$work/fetch.helper.pid"
kill -TERM "$runner"
ended
gone fetch || fail "the refresh fetch is still running after SIGTERM"
gone fetch.helper || fail "the refresh fetch's helper is still running after SIGTERM"
echo "launch_test: stop during refresh fetch ok"
unset STAND_IN_FETCH STAND_IN_FETCH_LOCK_FD

mkdir -p -m 700 "$work/login" "$work/login/antigravity-cli"
token_file="$work/login/antigravity-cli/antigravity-oauth-token-unified"
printf '%s\n' '{"refresh_token":"planted-agy-login-0123456789"}' > "$token_file"
chmod 600 "$token_file"
agy_case() {
  grep -v '^FACTORY_MODEL_KEY_FILE=' "$work/good" > "$work/settings"
  printf '%s\n' "$@" >> "$work/settings"
  rm -f "$work/scan.words"
  run --no-window
}
agy_refused() {
  local want="$1"
  shift
  agy_case "$@"
  await stopped
  ended
  check "refused: $want" 2 "$code"
  grep -q -F "$want" "$work/out" || fail "it does not say: $want"
}
mkdir -p "$work/way"
touch "$work/way/hosts" "$work/way/ca.crt" "$work/way/bridge.cfg"
printf 403 > "$work/answer"
agy_ready=(FACTORY_ENGINE=agy "FACTORY_AGY_LOGIN_DIR=$work/login" "FACTORY_AGY_OUT_DIR=$work/way")
agy_case "${agy_ready[@]}" FACTORY_MODEL=gemini-helium-low
await test -s "$work/factory.pid"
check "the scan shows first that it finds a token" "--self-test" "$(cat "$work/scan.words")"
check "the engine, its login, its way out and its model are handed on" 4 \
  "$(grep -c -E '^FACTORY_(ENGINE=agy|AGY_LOGIN_DIR=.*/login|AGY_OUT_DIR=.*/way|MODEL=gemini-helium-low)$' "$work/dir/credentials")"
kill -TERM "$runner"
ended
printf 429 > "$work/answer"
agy_case "${agy_ready[@]}" FACTORY_MODEL=gemini-helium-low
await test -s "$work/factory.pid"
check "a way out whose count is full still answers: the factory starts" 1 "$(grep -c '^FACTORY_ENGINE=agy$' "$work/dir/credentials")"
kill -TERM "$runner"
ended
printf 403 > "$work/answer"
stopped() { ! kill -0 "$runner"; }
for number in 1 2; do
  export STAND_IN_SCAN="$number"
  agy_refused "FACTORY_SCAN_FILE is not a scan that finds tokens: both engines need" "${agy_ready[@]}"
  cp "$work/good" "$work/settings"
  run --no-window
  await stopped
  ended
  check "refused: a scan for the model key alone, opencode" 2 "$code"
  grep -q -F 'goes beside it as factory-scan-key' "$work/out" || fail "it does not say where the program for the key goes"
done
unset STAND_IN_SCAN
plain_refused() {
  await stopped
  ended
  check "refused: a scan that answers a plain file with $STAND_IN_PLAIN, $1" 2 "$code"
  grep -q -F 'FACTORY_SCAN_FILE is a scan that cannot read a plain file: build it again' "$work/out" || fail "it does not name the plain file"
  ! grep -q -r -F made-up "$work/out" "$work/dir" || fail "a made-up line was printed or left behind"
  [ ! -e "$work/dir/scan-check" ] || fail "the made-up files were left behind"
}
for number in 0 1 2; do
  export STAND_IN_PLAIN="$number"
  agy_case "${agy_ready[@]}"
  plain_refused agy
  cp "$work/good" "$work/settings"
  run --no-window
  plain_refused opencode
done
unset STAND_IN_PLAIN
forms="$STAND_IN_FORMS"
export STAND_IN_FORMS=/bin/false STAND_IN_PLAIN=""
cp "$work/good" "$work/settings"
run --no-window
plain_refused "one that does not know --kind"
export STAND_IN_FORMS="$forms"
unset STAND_IN_PLAIN
export STAND_IN_NO_KEY=1
cp "$work/good" "$work/settings"
run --no-window
await stopped
ended
check "refused: a scan that cannot look for a model key" 2 "$code"
grep -q -F 'cannot look for a model key: build apps/factory/scan and put it beside it as factory-scan-key' "$work/out" || fail "the key is not named"
unset STAND_IN_NO_KEY
rm "$work/plain.words"
mkdir "$work/dir/scan-check"
touch "$work/dir/scan-check/left-by-a-kill"
run --no-window
await test -s "$work/factory.pid"
check "the scan shows with made-up files that it reads a plain one" "$(printf '%s\n' with without with without | sed "s|.*|$work/dir/scan-check/key --plain $work/dir/scan-check/&|")" \
  "$(cat "$work/plain.words")"
[ ! -e "$work/dir/scan-check" ] || fail "the made-up files were left behind"
kill -TERM "$runner"
ended
if grep -q -e planted-agy-login -e 'says too much' "$work/out" "$work/dir/factory.log" "$work/dir/credentials"; then fail "the login or the scan's words were printed"; fi
cp "$token_file" "$work/token.kept"
{ printf '\n '; cat "$work/token.kept"; } > "$token_file"
agy_case "${agy_ready[@]}"
await test -s "$work/factory.pid"
echo "launch_test: a login file that begins with an empty line and a space is a login ok"
kill -TERM "$runner"
ended
head -c 40 "$work/token.kept" > "$token_file"
agy_refused "agy's login file is not one JSON document: sign in with agy again" "${agy_ready[@]}"
printf '%s\n' planted-model-key-0123456789 > "$token_file"
agy_refused "agy's login file is not one JSON document: sign in with agy again" "${agy_ready[@]}"
cp "$token_file" "$work/key.kept"
cp "$work/token.kept" "$token_file"
for form in '"%s"\n' '\n%s\n' '%s\n\n' '# the key\n%s\n' ' %s\n' '{"key":"%s"}\n'; do
  # shellcheck disable=SC2059
  printf "$form" planted-model-key-0123456789 > "$work/key"
  cp "$work/good" "$work/settings"
  run --no-window
  await stopped
  ended
  check "refused: a key file in the form $form" 2 "$code"
  grep -q -F 'the model key file must hold one line, the bare key or OPENCODE_API_KEY=KEY, without quotes or spaces' "$work/out" || fail "the form is not named"
  ! grep -q planted "$work/out" || fail "the key was printed"
done
cp "$work/key.kept" "$work/key"
chmod 750 "$work/login"
agy_refused 'chmod 700 it' "${agy_ready[@]}"
chmod 700 "$work/login"
chmod 640 "$token_file"
agy_refused "agy's login file can be read by others" "${agy_ready[@]}"
chmod 600 "$token_file"
: > "$token_file"
agy_refused "agy's login file is empty" "${agy_ready[@]}"
rm "$token_file"
agy_refused "no login of agy in the folder" "${agy_ready[@]}"
agy_refused "FACTORY_AGY_LOGIN_DIR is missing" FACTORY_ENGINE=agy
printf '%s\n' '{"refresh_token":"planted-agy-login-0123456789"}' > "$token_file"
chmod 600 "$token_file"
agy_refused "FACTORY_AGY_OUT_DIR is missing" "${agy_ready[@]:0:2}"
printf 200 > "$work/answer"
agy_refused "the way out of FACTORY_AGY_OUT_DIR does not answer" "${agy_ready[@]}"
rm "$work/answer"
agy_refused "the way out of FACTORY_AGY_OUT_DIR does not answer" "${agy_ready[@]}"
rm "$work/way/hosts"
agy_refused "no way out in the folder of FACTORY_AGY_OUT_DIR" "${agy_ready[@]}"
agy_refused "FACTORY_MODEL_KEY_FILE is missing" FACTORY_ENGINE=opencode
agy_refused "FACTORY_ENGINE=agy works on one run at a time" "${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=2
agy_refused "FACTORY_ENGINE must be opencode or agy" FACTORY_ENGINE=codex
cp "$work/good" "$work/settings"
echo "launch_test: agy's login is checked before the start ok"

for bad_limit in 0 -5 abc; do
  bad=0
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window \
    --fetch-timeout "$bad_limit" > "$work/bad" 2>&1 || bad=$?
  check "bad fetch-timeout ($bad_limit) is refused" 2 "$bad"
done

printf '%s\n' 'not a program' > "$work/bin/plain_scan"
sed "s|^FACTORY_SCAN_FILE=.*|FACTORY_SCAN_FILE=$work/bin/plain_scan|" "$work/settings" > "$work/settings.plain"
bad=0
timeout 5 "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings.plain" --no-window \
  > "$work/bad" 2>&1 || bad=$?
check "a scan program that cannot be run is refused" 2 "$bad"
grep -q 'no factory-scan program at the FACTORY_SCAN_FILE path' "$work/bad" || fail "the refusal does not name the scan program"

rm "$work/bin/factory-said"
run
ended
check "a missing factory-said is refused" 2 "$code"
grep -q 'no factory-said program beside' "$work/out" || fail "factory-said is not named"
ln -s stand_in "$work/bin/factory-said"

cp "$work/settings" "$work/settings.kept"
echo 'FACTORY_DISK_ROOTS=/srv/disk:50:1' >> "$work/settings"
run
ended
check "disk roots without factory-disk are refused" 2 "$code"
grep -q 'FACTORY_DISK_ROOTS needs the factory-disk program beside' "$work/out" || fail "factory-disk is not named"
mv "$work/settings.kept" "$work/settings"
ln -s stand_in "$work/bin/factory-disk"

: > "$work/settings"
rm -rf "$work/dir"
run
ended
check "missing settings are refused" 2 "$code"
for name in FACTORY_AGENT_IMAGE FACTORY_MODEL_KEY_FILE FACTORY_SCAN_FILE FACTORY_TOOLCHAINS FACTORY_GH_CONFIG_DIR FACTORY_JUI_URL FACTORY_GATE_URL; do
  grep -q "$name is missing" "$work/out" || fail "$name is not named"
done
mkdir "$work/little"
printf '#!/bin/sh\nprintf "Avail\\n25G\\n"\n' > "$work/little/df"
printf '#!/bin/sh\necho "Mem: 63000 40000 1000 100 9000 12288"\n' > "$work/little/free"
chmod 755 "$work/little/df" "$work/little/free"
runs_case() {
  printf '%s\n' "$2" | cat "$work/good" - > "$work/settings"
  rm -rf "$work/dir"
  PATH="$work/little:$PATH" "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" \
    --no-window > "$work/out" 2>&1 &
  runner=$!
  started+=("$runner")
  await grep -q "$1" "$work/out"
  [ -z "${3:-}" ] || await test -f "$work/dir/credentials"
  kill -TERM "$runner" 2> /dev/null || true
  wait "$runner" || true
}
runs_case 'FACTORY_RUNS_AT_ONCE must be 1 or 2' FACTORY_RUNS_AT_ONCE=3
runs_case 'less than 30 GB free' FACTORY_RUNS_AT_ONCE=2
grep -q 'only 12 GB of memory available' "$work/out" || fail "two runs with little memory are not warned of"
runs_case 'only 25 GB free' FACTORY_RUNS_AT_ONCE=1 written
if grep -q 'of memory available' "$work/out"; then fail "one run is warned of memory"; fi
grep -q '^FACTORY_RUNS_AT_ONCE=1$' "$work/dir/credentials" || fail "the number of runs is not in the credentials"
runs_case 'only 25 GB free' '# no number of runs' written
if grep -q '^FACTORY_RUNS_AT_ONCE' "$work/dir/credentials"; then fail "a number of runs was made up"; fi
echo "launch_test: the number of runs and the disk it needs ok"
mkdir "$work/no-timeout"
ln -s /usr/bin/* "$work/no-timeout/"
rm "$work/no-timeout/timeout"
rm -rf "$work/dir"
PATH="$work/bin:$work/no-timeout" "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" \
  --no-window > "$work/out" 2>&1 || true
grep -q 'timeout is not on PATH' "$work/out" || fail "a missing timeout is not named"
echo "launch_test: a missing timeout is named ok"

made() {
  git -C "$1" -c user.name=t -c user.email=t@example.invalid -c commit.gpgsign=false "${@:2}"
}
commit_file() {
  printf '%s\n' "$2" > "$1/$2"
  made "$1" add "$2"
  made "$1" commit -q -m "$2"
  made "$1" rev-parse HEAD
}
absent() {
  local repo="$1" object
  shift
  for object in "$@"; do
    ! git -C "$repo" cat-file -e "$object" 2> /dev/null || fail "$repo holds $object"
  done
}
tip_is() { [ "$(git -C "$1" rev-parse refs/heads/main)" = "$2" ]; }
asides() { find "$work/dir/work" -maxdepth 1 -name '*.aside-*' | wc -l; }

rm "$work/bin/git"
source="$work/source"
mirror="$work/dir/work/mirror"
for name in source gate; do
  git init -q --initial-branch=main "$work/$name"
  commit_file "$work/$name" "$name-main" > /dev/null
done
first="$(made "$source" rev-parse HEAD)"
made "$source" switch -q -c side
side="$(commit_file "$source" side-file)"
made "$source" tag side-tag
made "$source" switch -q -c proposed main
pull="$(commit_file "$source" pull-file)"
made "$source" update-ref refs/pull/1/head "$pull"
made "$source" switch -q main
made "$source" branch -q -D proposed
unmerged=("$side" "$pull" "$(made "$source" rev-parse "$side:side-file")" "$(made "$source" rev-parse "$pull:pull-file")")
cat > "$work/settings" <<SETTINGS
FACTORY_AGENT_IMAGE=factory-run@$digest
FACTORY_MODEL_KEY_FILE=$work/key
FACTORY_SCAN_FILE=$work/bin/stand_in
FACTORY_TOOLCHAINS=$work/toolchains
FACTORY_GH_CONFIG_DIR=$work/gh
FACTORY_JUI_URL=$source
FACTORY_ISSUE_LABEL=night_shift
FACTORY_DISK_ROOTS=/srv/disk:50:1
FACTORY_GATE_URL=$work/gate
SETTINGS
mkdir -p "$work/dir/work"
git clone -q --mirror "$source" "$mirror"
git -C "$mirror" cat-file -e "$pull" || fail "the old mirror does not hold the pull request"

run --no-window --refresh 1
await test -s "$work/factory.pid"
check "the label is handed on" FACTORY_ISSUE_LABEL=night_shift "$(grep '^FACTORY_ISSUE_LABEL=' "$work/dir/credentials")"
check "the disk roots are handed on" FACTORY_DISK_ROOTS=/srv/disk:50:1 "$(grep '^FACTORY_DISK_ROOTS=' "$work/dir/credentials")"
check "the mirror holds main alone" refs/heads/main "$(git -C "$mirror" for-each-ref --format='%(refname)')"
check "the gate mirror holds main alone" refs/heads/main "$(git -C "$work/dir/work/gate-mirror" for-each-ref --format='%(refname)')"
absent "$mirror" "${unmerged[@]}"
check "the old mirror is set aside" 1 "$(asides)"
mkdir "$work/clone"
(cd "$work/clone" && git clone --quiet --no-checkout --no-hardlinks --template= "--config=core.hooksPath=$work/dir/work/hooks" -- "$mirror" .)
git -C "$work/clone" cat-file -e "$first" || fail "the clone does not hold main"
absent "$work/clone" "${unmerged[@]}"
echo "launch_test: nothing outside main reaches the mirror or a clone ok"

later="$(commit_file "$source" later-file)"
await tip_is "$mirror" "$later"
absent "$mirror" "${unmerged[@]}"
echo "launch_test: a new commit on main reaches the mirror ok"
kill -TERM "$runner"
ended
run --no-window
await test -s "$work/factory.pid"
check "a mirror of main is kept" 1 "$(asides)"
kill -TERM "$runner"
ended

pinned() {
  mkdir -p "$source/tools/web"
  printf '#!/bin/sh\nversion="%s"\n' "$1" > "$source/tools/web/minify.sh"
  made "$source" add tools
  made "$source" commit -q -m "esbuild $1"
}
lines() { grep -c -F "$1" "$work/out" || true; }
last_line() { tail -n 1 "$work/out" | cut -c 1-"$1"; }
compared() {
  run --no-window --refresh 1
  await grep -q '^agents: ' "$work/out"
}
leaves() {
  kill -TERM "$runner"
  ended
  check "$1" 0 "$code"
}
unknown="launch: esbuild could not be compared"
wanted="launch: warning: JUI's main wants esbuild"
compared
await grep -q "$unknown" "$work/out"
check "a main without a version cannot be compared, said last" "$unknown" "$(last_line "${#unknown}")"
pinned 1.2.3
await grep -q "$wanted 1.2.3" "$work/out"
await tip_is "$mirror" "$(commit_file "$source" one-more)"
sleep 2
check "a version that is not in the folder is said once" 1 "$(lines "$wanted 1.2.3")"
leaves "and the factory goes on"
compared
await grep -q "$wanted 1.2.3" "$work/out"
check "at the start it is the last line" "$wanted 1.2.3" "$(last_line "$((${#wanted} + 6))")"
leaves "and the factory starts"
mkdir -p "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin"
printf '#!/bin/sh\n' > "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin/esbuild"
chmod 755 "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin/esbuild"
compared
sleep 2
check "the version that is in the folder is no line" 0 "$(lines esbuild)"
pinned 1.2.4
await grep -q "$wanted 1.2.4" "$work/out"
leaves "a new version while it runs is said"
pinned "../../1.2.3"
rm "$work/out"
mv "$source" "$work/gone"
compared
await grep -q "$wanted 1.2.4" "$work/out"
leaves "without the source the local copy is compared"
mv "$work/gone" "$source"
compared
await grep -q "$unknown" "$work/out"
check "a version that is a path is none" 0 "$(lines "$wanted")"
leaves "and it is no refusal"
echo "launch_test: ok"
"$here/tools_folder_test.sh"
