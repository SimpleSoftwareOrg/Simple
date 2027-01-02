#!/usr/bin/env bash
set -euo pipefail
# launch_test.sh [PART]: one part, or all of them; the launch_*_test.c run those of `parts`, the `real_parts` need the machine's jq (mirrors: git too)
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export TESTTIME_UNTIL="${TESTTIME_UNTIL:-$here/../../../../tools/testtime/until.sh}"
# shellcheck source=tools/testtime/until.sh
. "$TESTTIME_UNTIL"
parts=(window second_launch token stop title dying hung_fetch stop_at_start stop_at_refresh agy full_way_out scan_1_agy scan_2_agy
  scan_1_opencode scan_2_opencode plain_0_agy plain_0_opencode plain_1_agy plain_1_opencode plain_2_agy plain_2_opencode old_scan no_key made_up_files
  login_folder_mode login_file_mode login_empty no_login no_login_folder no_way_out other_way_out silent_way_out no_place old_place named_place no_key_file opencode_no_folder opencode_no_place opencode_real_key opencode_silent opencode_full_place no_second_place
  full_second_place same_certificate same_place two_places four_places full_third_place other_engine zero_limit negative_limit word_limit plain_scan no_said no_disk_program
  no_settings no_timeout five_runs four_runs_disk four_runs_memory fewer_runs little_disk little_memory unknown_memory one_run given_run no_number)
real_parts=(call call_error login_start cut_login key_as_login key_in_quotes key_second_line key_empty_line key_comment key_blank key_json mirrors)
part="${1:-all}"
if [ "$part" = all ]; then
  for part in "${parts[@]}" "${real_parts[@]}"; do "$here/launch_test.sh" "$part"; done
  echo "launch_test: ok"
  "$here/tools_folder_test.sh"
  exit 0
fi
[[ " ${parts[*]} ${real_parts[*]} " == *" $part "* ]] || { echo "launch_test: no part is called $part" >&2; exit 2; }
real=0
[[ " ${real_parts[*]} " != *" $part "* ]] || real=1
needs=()
[ "$real" = 0 ] || needs+=(/usr/bin/jq)
[ "$part" != mirrors ] || needs+=(/usr/bin/git)
for need in "${needs[@]}"; do
  [ -x "$need" ] || { echo "launch_test: the part $part needs $need, and this machine has none" >&2; exit 3; }
done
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
tee "$work"/bin/{docker,git,factory,jui,factory-said,gh,curl} < "$here/stand_in" > "$work/bin/stand_in"
printf '#!/bin/sh\n[ "$1 $2" = "--output=avail -BG" ] && [ -d "$3" ] || exit 1\nprintf "Avail\\n90G\\n"\n' > "$work/bin/df"
printf '#!/bin/sh\necho "Mem: 64000 30000 1000 100 9000 30000"\n' > "$work/bin/free"
chmod 755 "$work"/bin/*
export PATH="$work/bin:$PATH" STAND_IN="$work" STAND_IN_FORMS=""
if [ "$real" = 1 ]; then STAND_IN_FORMS="$here/../../leaks/factory-scan"; else cp "$here/stand_in" "$work/bin/jq"; fi
export STAND_IN_SOCKET="$here/stand_in.sock"
if [ ! -S "$STAND_IN_SOCKET" ]; then
  STAND_IN_SOCKET="$work/stand_in.sock"
  (cd "$work" && umask 177 && node -e 'require("net").createServer().listen("stand_in.sock", () => process.exit(0))')
fi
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
FACTORY_OPENCODE_OUT_DIR=$work/go/way
SETTINGS
cp "$work/settings" "$work/good"
for place in 1 2 3 4; do
  mkdir -p "$work/go/way/$place/box"
  touch "$work/go/way/$place/box/hosts" "$work/go/way/$place/box/bridge.cfg"
  echo "certificate of opencode $place" > "$work/go/way/$place/box/ca.crt"
  echo stand-in-for-a-key > "$work/go/way/$place/box/model.key"
done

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
  local early=0
  testtime_check() {
    "$@" 2> /dev/null && return 0
    if [ -n "${runner:-}" ] && stopped; then
      "$@" 2> /dev/null && return 0
      early=1
      return 0
    fi
    return 1
  }
  TESTTIME_UNTIL_TRIES=200 TESTTIME_UNTIL_STEP=0.1 testtime_until testtime_check "$@" || fail "waited too long for: $*"
  [ "$early" = 0 ] || fail "the launch ended before: $*: $(head -n 3 "$work/out")"
}
fetched() { [ "$(cat "$work/fetch.count" 2> /dev/null || echo 0)" -ge "$1" ]; }
gone() { ! kill -0 "$(cat "$work/$1.pid")" 2> /dev/null; }
run() {
  rm -f "$work/factory.pid" "$work/jui.pid" "$work/out"
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --jui "$work/bin/jui" --settings "$work/settings" "$@" \
    > "$work/out" 2>&1 &
  runner=$!
  started+=("$runner")
}
ended() {
  code=0
  wait "$runner" || code=$?
}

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
make_way() {
  mkdir -p "$work/way/$1/box"
  touch "$work/way/$1/box/hosts" "$work/way/$1/box/bridge.cfg"
  echo "certificate $1" > "$work/way/$1/box/ca.crt"
}
stopped() { ! kill -0 "$runner"; }
mirrors_are_there() {
  mkdir -p "$work/dir/work/mirror" "$work/dir/work/gate-mirror"
  printf '%s\n' +refs/heads/main:refs/heads/main | tee "$work/dir/work/mirror/stand_in.line" > "$work/dir/work/gate-mirror/stand_in.line"
}
little_room() {
  mkdir "$work/little"
  printf '#!/bin/sh\nprintf "Avail\\n25G\\n"\n' > "$work/little/df"
  chmod 755 "$work/little/df"
  free_says "$1"
}
much_room() {
  mkdir -p "$work/little"
  cp "$work/bin/df" "$work/little/df"
  free_says "$1"
}
plain_refused() {
  await stopped
  ended
  check "refused: a scan that answers a plain file with $STAND_IN_PLAIN, $1" 2 "$code"
  grep -q -F 'FACTORY_SCAN_FILE is a scan that cannot read a plain file: build it again' "$work/out" || fail "it does not name the plain file"
  ! grep -q -r -F made-up "$work/out" "$work/dir" || fail "a made-up line was printed or left behind"
  [ ! -e "$work/dir/scan-check" ] || fail "the made-up files were left behind"
}
free_says() {
  printf '#!/bin/sh\necho "Mem: %s"\n' "$1" > "$work/little/free"
  chmod 755 "$work/little/free"
}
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
agy_ready_here() {
  mkdir -p -m 700 "$work/login" "$work/login/antigravity-cli"
  token_file="$work/login/antigravity-cli/antigravity-oauth-token-unified"
  printf '%s\n' '{"refresh_token":"planted-agy-login-0123456789"}' > "$token_file"
  chmod 600 "$token_file"
  make_way 1
  printf 403 > "$work/answer"
  agy_ready=(FACTORY_ENGINE=agy "FACTORY_AGY_LOGIN_DIR=$work/login" "FACTORY_AGY_OUT_DIR=$work/way")
}
key_form_refused() {
  local form="$1"
  # shellcheck disable=SC2059
  printf "$form" planted-model-key-0123456789 > "$work/key"
  cp "$work/good" "$work/settings"
  run --no-window
  await stopped
  ended
  check "refused: a key file in the form $form" 2 "$code"
  grep -q -F 'the model key file must hold one line, the bare key or OPENCODE_API_KEY=KEY, without quotes or spaces' "$work/out" || fail "the form is not named"
  ! grep -q planted "$work/out" || fail "the key was printed"
}

window_part() {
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
  token="$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
  kill -TERM "$(cat "$work/jui.pid")"
  ended
  check "a closed window ends the factory with 0" 0 "$code"
  gone factory || fail "the factory is still running"
  for secret in "$token" planted-model-key; do
    if grep -r -q "$secret" "$work/out" "$work/dir/factory.log"; then fail "a secret was printed"; fi
  done
  echo "launch_test: no secret in the output ok"
}

second_launch_part() {
  run
  await test -s "$work/jui.pid"
  second=0
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window > "$work/second" 2>&1 || second=$?
  check "a second launch is refused" 2 "$second"
  grep -q 'another launch' "$work/second" || fail "the refusal does not say why"
  kill -TERM "$(cat "$work/jui.pid")"
  ended
  check "the first launch goes on" 0 "$code"
}

call_part() {
  run --no-window
  await test -s "$work/dir/port"
  printf '%s\n' '{"jsonrpc":"2.0","id":1,"result":{"content":[{"type":"text","text":"two runs"}],"isError":false}}' > "$work/answer"
  check "factory-call prints the text" "two runs" "$("$call" --dir "$work/dir" status '{"issue":7}')"
  token="$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
  grep -q "Cf-Access-Jwt-Assertion: $token" "$work/curl.config" || fail "the token is not in curl's config"
  if grep -q "$token" "$work/curl.words"; then fail "the token is in curl's arguments"; fi
  grep -q '"name":"factory","arguments":{"action":"status","issue":7}' "$work/curl.words" || fail "the body is not the call"
  kill -TERM "$runner"
  ended
}

call_error_part() {
  run --no-window
  await test -s "$work/dir/port"
  printf '%s\n' '{"jsonrpc":"2.0","id":1,"result":{"content":[{"type":"text","text":"refused"}],"isError":true}}' > "$work/answer"
  check "a call that the tool refuses exits 1" 1 "$(set +e; "$call" --dir "$work/dir" add > /dev/null 2>&1; echo $?)"
  rm "$work/answer"
  check "no answer exits 2" 2 "$(set +e; "$call" --dir "$work/dir" status > /dev/null 2>&1; echo $?)"
  kill -TERM "$runner"
  ended
}

token_part() {
  run --no-window
  await test -S "$work/dir/ui.sock"
  token="$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
  run
  await test -s "$work/jui.pid"
  check "the token is kept" "$token" "$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
  [ "$code" = 0 ] || fail "the second start did not end with 0"
}

stop_part() {
  run
  await test -s "$work/jui.pid"
  kill -TERM "$runner"
  ended
  check "SIGTERM ends the launcher with the factory's code" 0 "$code"
  gone factory || fail "the factory is still running"
  gone jui || fail "the window is still running"
}

title_part() {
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
}

dying_part() {
  export STAND_IN_FACTORY=dies
  run
  ended
  check "a factory that dies before its socket is an error" 1 "$code"
  grep -q 'ended before' "$work/out" || fail "it does not say that the factory ended"
  grep -q 'stand-in factory: broken' "$work/out" || fail "the log's last lines are not shown"
}

hung_fetch_part() {
  mirrors_are_there
  export STAND_IN_FETCH=hang STAND_IN_FETCH_LOCK_FD=1
  run --refresh 1 --fetch-timeout 1
  await test -s "$work/jui.pid"
  grep -q 'took longer than 1 s' "$work/out" || fail "the warning does not name the fetch timeout"
  [ ! -e "$work/fetch.held_lock" ] || fail "a fetch child inherited lock descriptor 9"
  testtime_until gone fetch || fail "the hung fetch is still running"
  testtime_until gone fetch.helper || fail "the hung fetch's helper is still running"
  await fetched 3
  kill -TERM "$runner"
  ended
  echo "launch_test: hung fetch timed out and refreshed ok"
}

stop_at_start_part() {
  mirrors_are_there
  export STAND_IN_FETCH=hang_always STAND_IN_FETCH_LOCK_FD=1
  run --refresh 1 --fetch-timeout 30
  await test -s "$work/fetch.helper.pid"
  kill -TERM "$runner"
  ended
  testtime_until gone fetch || fail "the startup fetch is still running after SIGTERM"
  testtime_until gone fetch.helper || fail "the startup fetch's helper is still running after SIGTERM"
  [ ! -e "$work/fetch.held_lock" ] || fail "a fetch child inherited lock descriptor 9"
  echo "launch_test: stop during startup fetch ok"
}

stop_at_refresh_part() {
  mirrors_are_there
  export STAND_IN_FETCH=hang_after_two STAND_IN_FETCH_LOCK_FD=1
  run --refresh 1 --fetch-timeout 30
  await test -s "$work/jui.pid"
  await test -s "$work/fetch.helper.pid"
  kill -TERM "$runner"
  ended
  testtime_until gone fetch || fail "the refresh fetch is still running after SIGTERM"
  testtime_until gone fetch.helper || fail "the refresh fetch's helper is still running after SIGTERM"
  echo "launch_test: stop during refresh fetch ok"
}

agy_part() {
  agy_ready_here
  agy_case "${agy_ready[@]}" FACTORY_MODEL=gemini-helium-low
  await test -s "$work/factory.pid"
  check "the scan shows first that it finds a token" "--self-test" "$(cat "$work/scan.words")"
  check "the engine, its login, its way out and its model are handed on" 4 \
    "$(grep -c -E '^FACTORY_(ENGINE=agy|AGY_LOGIN_DIR=.*/login|AGY_OUT_DIR=.*/way|MODEL=gemini-helium-low)$' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
  if grep -q -e planted-agy-login -e 'says too much' "$work/out" "$work/dir/factory.log" "$work/dir/credentials"; then fail "the login or the scan's words were printed"; fi
}

full_way_out_part() {
  agy_ready_here
  printf 429 > "$work/answer"
  agy_case "${agy_ready[@]}" FACTORY_MODEL=gemini-helium-low
  await test -s "$work/factory.pid"
  check "a way out whose count is full still answers: the factory starts" 1 "$(grep -c '^FACTORY_ENGINE=agy$' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
  if grep -q -e planted-agy-login -e 'says too much' "$work/out" "$work/dir/factory.log" "$work/dir/credentials"; then fail "the login or the scan's words were printed"; fi
}

scan_1_agy_part() {
  agy_ready_here
  export STAND_IN_SCAN=1
  agy_refused "FACTORY_SCAN_FILE is not a scan that finds tokens: both engines need" "${agy_ready[@]}"
}

scan_2_agy_part() {
  agy_ready_here
  export STAND_IN_SCAN=2
  agy_refused "FACTORY_SCAN_FILE is not a scan that finds tokens: both engines need" "${agy_ready[@]}"
}

scan_1_opencode_part() {
  export STAND_IN_SCAN=1
  run --no-window
  await stopped
  ended
  check "refused: a scan for the model key alone, opencode" 2 "$code"
  grep -q -F 'goes beside it as factory-scan-key' "$work/out" || fail "it does not say where the program for the key goes"
}

scan_2_opencode_part() {
  export STAND_IN_SCAN=2
  run --no-window
  await stopped
  ended
  check "refused: a scan for the model key alone, opencode" 2 "$code"
  grep -q -F 'goes beside it as factory-scan-key' "$work/out" || fail "it does not say where the program for the key goes"
}

plain_0_agy_part() {
  agy_ready_here
  export STAND_IN_PLAIN=0
  agy_case "${agy_ready[@]}"
  plain_refused agy
}

plain_0_opencode_part() {
  export STAND_IN_PLAIN=0
  run --no-window
  plain_refused opencode
}

plain_1_agy_part() {
  agy_ready_here
  export STAND_IN_PLAIN=1
  agy_case "${agy_ready[@]}"
  plain_refused agy
}

plain_1_opencode_part() {
  export STAND_IN_PLAIN=1
  run --no-window
  plain_refused opencode
}

plain_2_agy_part() {
  agy_ready_here
  export STAND_IN_PLAIN=2
  agy_case "${agy_ready[@]}"
  plain_refused agy
}

plain_2_opencode_part() {
  export STAND_IN_PLAIN=2
  run --no-window
  plain_refused opencode
}

old_scan_part() {
  export STAND_IN_FORMS=/bin/false STAND_IN_PLAIN=""
  cp "$work/good" "$work/settings"
  run --no-window
  plain_refused "one that does not know --kind"
}

no_key_part() {
  export STAND_IN_NO_KEY=1
  cp "$work/good" "$work/settings"
  run --no-window
  await stopped
  ended
  check "refused: a scan that cannot look for a model key" 2 "$code"
  grep -q -F 'cannot look for a model key: build apps/factory/scan and put it beside it as factory-scan-key' "$work/out" || fail "the key is not named"
}

made_up_files_part() {
  mkdir -p -m 700 "$work/dir"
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
}

login_start_part() {
  agy_ready_here
  cp "$token_file" "$work/token.kept"
  { printf '\n '; cat "$work/token.kept"; } > "$token_file"
  agy_case "${agy_ready[@]}"
  await test -s "$work/factory.pid"
  echo "launch_test: a login file that begins with an empty line and a space is a login ok"
  kill -TERM "$runner"
  ended
}

cut_login_part() {
  agy_ready_here
  cp "$token_file" "$work/token.kept"
  head -c 40 "$work/token.kept" > "$token_file"
  agy_refused "agy's login file is not one JSON document: sign in with agy again" "${agy_ready[@]}"
}

key_as_login_part() {
  agy_ready_here
  printf '%s\n' planted-model-key-0123456789 > "$token_file"
  agy_refused "agy's login file is not one JSON document: sign in with agy again" "${agy_ready[@]}"
}

key_in_quotes_part() {
  key_form_refused '"%s"\n'
}

key_second_line_part() {
  key_form_refused '\n%s\n'
}

key_empty_line_part() {
  key_form_refused '%s\n\n'
}

key_comment_part() {
  key_form_refused '# the key\n%s\n'
}

key_blank_part() {
  key_form_refused ' %s\n'
}

key_json_part() {
  key_form_refused '{"key":"%s"}\n'
}

login_folder_mode_part() {
  agy_ready_here
  chmod 750 "$work/login"
  agy_refused 'chmod 700 it' "${agy_ready[@]}"
}

login_file_mode_part() {
  agy_ready_here
  chmod 640 "$token_file"
  agy_refused "agy's login file can be read by others" "${agy_ready[@]}"
}

login_empty_part() {
  agy_ready_here
  : > "$token_file"
  agy_refused "agy's login file is empty" "${agy_ready[@]}"
}

no_login_part() {
  agy_ready_here
  rm "$token_file"
  agy_refused "no login of agy in the folder" "${agy_ready[@]}"
}

no_login_folder_part() {
  agy_refused "FACTORY_AGY_LOGIN_DIR is missing" FACTORY_ENGINE=agy
}

no_way_out_part() {
  agy_ready_here
  agy_refused "FACTORY_AGY_OUT_DIR is missing" "${agy_ready[@]:0:2}"
}

other_way_out_part() {
  agy_ready_here
  printf 200 > "$work/answer"
  agy_refused "the way out of place 1 in FACTORY_AGY_OUT_DIR does not answer" "${agy_ready[@]}"
}

silent_way_out_part() {
  agy_ready_here
  rm "$work/answer"
  agy_refused "the way out of place 1 in FACTORY_AGY_OUT_DIR does not answer" "${agy_ready[@]}"
}

no_place_part() {
  agy_ready_here
  rm "$work/way/1/box/hosts"
  agy_refused "no way out of place 1 in the folder of FACTORY_AGY_OUT_DIR" "${agy_ready[@]}"
}

old_place_part() {
  agy_ready_here
  touch "$work/way/hosts"
  agy_refused "FACTORY_AGY_OUT_DIR names the folder of one place" "${agy_ready[@]}"
}

named_place_part() {
  agy_ready_here
  agy_refused "FACTORY_AGY_OUT_DIR names the folder of one place" "${agy_ready[@]:0:2}" "FACTORY_AGY_OUT_DIR=$work/way/1/box"
}

no_key_file_part() {
  agy_refused "FACTORY_MODEL_KEY_FILE is missing" FACTORY_ENGINE=opencode
}

opencode_refused() {
  run --no-window
  await stopped
  ended
  check "refused: $1" 2 "$code"
  grep -q -F "$1" "$work/out" || fail "it does not say: $1"
  ! grep -q planted "$work/out" || fail "the key was printed"
}

opencode_no_folder_part() {
  sed -i '/^FACTORY_OPENCODE_OUT_DIR=/d' "$work/settings"
  opencode_refused "FACTORY_OPENCODE_OUT_DIR is missing: FACTORY_ENGINE=opencode needs"
}

opencode_no_place_part() {
  rm "$work/go/way/1/box/model.key"
  opencode_refused "start apps/factory/out/factory-out --dir FACTORY_OPENCODE_OUT_DIR/1 --program opencode --login FACTORY_MODEL_KEY_FILE"
}

opencode_real_key_part() {
  cp "$work/key" "$work/go/way/1/box/model.key"
  opencode_refused "no way out of place 1 in the folder of FACTORY_OPENCODE_OUT_DIR"
}

opencode_silent_part() {
  : > "$work/go-answer.1"
  opencode_refused "the way out of place 1 in FACTORY_OPENCODE_OUT_DIR does not answer"
}

opencode_full_place_part() {
  much_room "64000 50000 1000 100 9000 50000"
  mv "$work/little/free" "$work/bin/free"
  echo FACTORY_RUNS_AT_ONCE=2 >> "$work/settings"
  printf 429 > "$work/go-answer.2"
  opencode_refused "the way out of place 2 has used up this hour's requests"
}

no_second_place_part() {
  agy_ready_here
  two=("${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=2)
  agy_refused "no way out of place 2" "${two[@]}"
}

full_second_place_part() {
  agy_ready_here
  two=("${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=2)
  make_way 2
  printf 429 > "$work/answer"
  agy_refused "the way out of place 2 has used up this hour's requests" "${two[@]}"
}

same_certificate_part() {
  agy_ready_here
  two=("${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=2)
  make_way 2
  cp "$work/way/1/box/ca.crt" "$work/way/2/box/ca.crt"
  agy_refused "have the same certificate" "${two[@]}"
}

same_place_part() {
  agy_ready_here
  two=("${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=2)
  ln -s 1 "$work/way/2"
  agy_refused "the two places of FACTORY_AGY_OUT_DIR are one folder" "${two[@]}"
}

two_places_part() {
  agy_ready_here
  two=("${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=2)
  make_way 2
  agy_case "${two[@]}"
  await test -s "$work/factory.pid"
  check "two ways out, each answering, start two runs" 1 "$(grep -c '^FACTORY_RUNS_AT_ONCE=2$' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
}

four_places_part() {
  agy_ready_here
  four=("${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=4)
  much_room "64000 50000 1000 100 9000 50000"
  mv "$work/little/free" "$work/bin/free"
  for place in 2 3; do make_way "$place"; done
  agy_refused "no way out of place 4" "${four[@]}"
  ln -s 2 "$work/way/4"
  agy_refused "the places 2 and 4 of FACTORY_AGY_OUT_DIR are one folder" "${four[@]}"
  rm "$work/way/4"
  make_way 4
  cp "$work/way/3/box/ca.crt" "$work/way/4/box/ca.crt"
  agy_refused "the places 3 and 4 of FACTORY_AGY_OUT_DIR have the same certificate" "${four[@]}"
  make_way 4
  agy_case "${four[@]}"
  await test -s "$work/factory.pid"
  check "four ways out, each answering, start four runs" 1 "$(grep -c '^FACTORY_RUNS_AT_ONCE=4$' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
}

full_third_place_part() {
  agy_ready_here
  much_room "64000 50000 1000 100 9000 50000"
  mv "$work/little/free" "$work/bin/free"
  for place in 2 3 4; do make_way "$place"; done
  printf 429 > "$work/answer.3"
  agy_refused "the way out of place 3 has used up this hour's requests: four runs need all four ways out free" "${agy_ready[@]}" FACTORY_RUNS_AT_ONCE=4
  check "only place 3 is named" 1 "$(grep -c "the way out of place" "$work/out")"
}

other_engine_part() {
  agy_refused "FACTORY_ENGINE must be opencode or agy" FACTORY_ENGINE=codex
}

zero_limit_part() {
  bad=0
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window \
    --fetch-timeout 0 > "$work/bad" 2>&1 || bad=$?
  check "bad fetch-timeout (0) is refused" 2 "$bad"
}

negative_limit_part() {
  bad=0
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window \
    --fetch-timeout -5 > "$work/bad" 2>&1 || bad=$?
  check "bad fetch-timeout (-5) is refused" 2 "$bad"
}

word_limit_part() {
  bad=0
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window \
    --fetch-timeout abc > "$work/bad" 2>&1 || bad=$?
  check "bad fetch-timeout (abc) is refused" 2 "$bad"
}

plain_scan_part() {
  printf '%s\n' 'not a program' > "$work/bin/plain_scan"
  sed "s|^FACTORY_SCAN_FILE=.*|FACTORY_SCAN_FILE=$work/bin/plain_scan|" "$work/settings" > "$work/settings.plain"
  bad=0
  timeout 20 "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings.plain" --no-window \
    > "$work/bad" 2>&1 || bad=$?
  check "a scan program that cannot be run is refused" 2 "$bad"
  grep -q 'no factory-scan program at the FACTORY_SCAN_FILE path' "$work/bad" || fail "the refusal does not name the scan program"
}

no_said_part() {
  rm "$work/bin/factory-said"
  run
  ended
  check "a missing factory-said is refused" 2 "$code"
  grep -q 'no factory-said program beside' "$work/out" || fail "factory-said is not named"
}

no_disk_program_part() {
  echo 'FACTORY_DISK_ROOTS=/srv/disk:50:1' >> "$work/settings"
  run
  ended
  check "disk roots without factory-disk are refused" 2 "$code"
  grep -q 'FACTORY_DISK_ROOTS needs the factory-disk program beside' "$work/out" || fail "factory-disk is not named"
}

no_settings_part() {
  : > "$work/settings"
  run
  ended
  check "missing settings are refused" 2 "$code"
  for name in FACTORY_AGENT_IMAGE FACTORY_MODEL_KEY_FILE FACTORY_SCAN_FILE FACTORY_TOOLCHAINS FACTORY_GH_CONFIG_DIR FACTORY_JUI_URL FACTORY_GATE_URL FACTORY_OPENCODE_OUT_DIR; do
    grep -q "$name is missing" "$work/out" || fail "$name is not named"
  done
}

no_timeout_part() {
  : > "$work/settings"
  mkdir "$work/no-timeout"
  ln -s /usr/bin/* "$work/no-timeout/"
  rm "$work/no-timeout/timeout"
  PATH="$work/bin:$work/no-timeout" "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" \
    --no-window > "$work/out" 2>&1 || true
  grep -q 'timeout is not on PATH' "$work/out" || fail "a missing timeout is not named"
  echo "launch_test: a missing timeout is named ok"
}

five_runs_part() {
  little_room "64000 40000 1000 100 9000 30000"
  runs_case 'FACTORY_RUNS_AT_ONCE must be 1, 2, 3 or 4' FACTORY_RUNS_AT_ONCE=5
  echo "launch_test: five runs are refused ok"
}

four_runs_disk_part() {
  little_room "64000 40000 1000 100 9000 60000"
  runs_case 'less than 54 GB free' FACTORY_RUNS_AT_ONCE=4
  runs_case 'less than 42 GB free' FACTORY_RUNS_AT_ONCE=3
  echo "launch_test: three runs need 42 GB of disk, four 54 ok"
}

four_runs_memory_part() {
  little_room "53000 9000 1000 100 9000 60000"
  runs_case 'four runs at once want a machine with 52 GB, and this one has 51: take out' FACTORY_RUNS_AT_ONCE=4
  echo "launch_test: four runs need a machine with 52 GB ok"
}

fewer_runs_part() {
  local left
  for left in "43007 41 three" "32767 31 two" "22527 21 one"; do
    read -r available gigabytes runs <<< "$left"
    much_room "64000 40000 1000 100 9000 $available"
    runs_case "only $gigabytes GB of memory available: starting with $runs run" FACTORY_RUNS_AT_ONCE=4 written
  done
  grep -q '^FACTORY_RUNS_AT_ONCE=1$' "$work/dir/credentials" || fail "it did not start with one run"
  echo "launch_test: little memory starts with as many runs as fit ok"
}

little_disk_part() {
  little_room "64000 40000 1000 100 9000 30000"
  runs_case 'less than 30 GB free' FACTORY_RUNS_AT_ONCE=2
  echo "launch_test: two runs need 30 GB of disk ok"
}

little_memory_part() {
  little_room "31900 9000 1000 100 9000 30000"
  runs_case 'this one has 31: take out FACTORY_RUNS_AT_ONCE' FACTORY_RUNS_AT_ONCE=2
  echo "launch_test: two runs need a machine with 32 GB ok"
}

unknown_memory_part() {
  little_room ""
  runs_case 'free does not say it: take out FACTORY_RUNS_AT_ONCE' FACTORY_RUNS_AT_ONCE=2
  echo "launch_test: two runs need a known memory ok"
}

one_run_part() {
  little_room "64000 40000 1000 100 9000 22527"
  runs_case 'only 21 GB of memory available: starting with one run' FACTORY_RUNS_AT_ONCE=2 written
  grep -q '^FACTORY_RUNS_AT_ONCE=1$' "$work/dir/credentials" || fail "it did not start with one run"
  echo "launch_test: little memory starts with one run ok"
}

given_run_part() {
  little_room "64000 40000 1000 100 9000 30000"
  runs_case 'only 25 GB free' FACTORY_RUNS_AT_ONCE=1 written
  if grep -q 'of memory available' "$work/out"; then fail "one run is warned of memory"; fi
  grep -q '^FACTORY_RUNS_AT_ONCE=1$' "$work/dir/credentials" || fail "the number of runs is not in the credentials"
  echo "launch_test: one run is handed on, and little disk is said ok"
}

no_number_part() {
  little_room "64000 40000 1000 100 9000 30000"
  runs_case 'only 25 GB free' '# no number of runs' written
  if grep -q '^FACTORY_RUNS_AT_ONCE' "$work/dir/credentials"; then fail "a number of runs was made up"; fi
  echo "launch_test: no number of runs is made up ok"
}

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

mirrors_part() {
  rm "$work/bin/git"
  ln -s stand_in "$work/bin/factory-disk"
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
FACTORY_OPENCODE_OUT_DIR=$work/go/way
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

  source "$here/projects_cases.sh"
  source "$here/tools_cases.sh"
}

"${part}_part"
echo "launch_test: the part $part ok"
