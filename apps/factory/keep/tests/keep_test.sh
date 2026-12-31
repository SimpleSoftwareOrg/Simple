#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
# shellcheck source=tools/testtime/until.sh
. "$here/../../../../tools/testtime/until.sh"
work="$(mktemp -d "${TMPDIR:-/tmp}/keep-test.XXXXXX")"
version="$work/version" dir="$work/dir" keeper=""

stop_keeper() {
  [ -n "$keeper" ] || return 0
  kill -TERM "$keeper" 2> /dev/null || true
  if ! TESTTIME_UNTIL_TRIES=100 TESTTIME_UNTIL_STEP=0.05 testtime_until testtime_pid_gone "$keeper"; then
    echo "keep_test: keeper $keeper did not stop after TERM" >&2
    kill -KILL "$keeper" 2> /dev/null || true
    TESTTIME_UNTIL_TRIES=40 TESTTIME_UNTIL_STEP=0.05 testtime_until testtime_pid_gone "$keeper" \
      || echo "keep_test: keeper $keeper still alive after KILL" >&2
  fi
  wait "$keeper" 2> /dev/null || true
}

cleanup() {
  stop_keeper
  rm -rf -- "$work"
}
trap cleanup EXIT

fail() {
  echo "keep_test: $*" >&2
  [ ! -s "$work/said" ] || cat "$work/said" >&2
  exit 1
}

await() {
  TESTTIME_UNTIL_TRIES=100 TESTTIME_UNTIL_STEP=0.1 testtime_until "$@" || fail "waited too long for: $*"
}

stand_in() {
  mkdir -p "$(dirname "$1")"
  { echo '#!/usr/bin/env bash'; cat; } > "$1"
  chmod 755 "$1"
}

set_up() {
  mkdir -p "$version" "$dir" "$work/bin" "$work/way"
  cp "$here/../keep" "$version/keep"
  export WORK="$work" PATH="$work/bin:$PATH" TESTTIME_UNTIL="$here/../../../../tools/testtime/until.sh"
  printf 'FACTORY_ENGINE=agy\nFACTORY_AGY_OUT_DIR=%s\nFACTORY_RUNS_AT_ONCE=4\n' "$work/way" > "$work/settings"
  cp "$work/settings" "$work/settings.agy"
  printf 'FACTORY_OPENCODE_OUT_DIR=%s\nFACTORY_RUNS_AT_ONCE=2\nFACTORY_MODEL_KEY_FILE=%s\n' "$work/way" "$work/model-key" > "$work/settings.opencode"
  stand_in "$work/bin/docker" <<< ': > "$WORK/docker.called"; if [ -e "$WORK/docker-hangs" ]; then . "$TESTTIME_UNTIL"; testtime_hang; fi; [ ! -e "$WORK/no-docker" ]'
  stand_in "$work/bin/curl" << 'SCRIPT'
[[ "$*" =~ /way/([1-4])/box/out.sock ]] || exit 7
[ -e "$WORK/out.${BASH_REMATCH[1]}" ] || exit 7
name=oauth2.googleapis.com
! grep -q -- '--program opencode' "$WORK/out.words" || name=opencode.ai
[[ "$*" == *" https://$name/own-check" ]] || exit 7
printf 403
SCRIPT
  stand_in "$version/factory-call" <<< '[ -e "$WORK/answers" ]'
  stand_in "$version/out/factory-out" << 'SCRIPT'
place="${2##*/}"
[ ! -e /proc/self/fd/3 ] || touch "$WORK/pipe-leaks"
echo "$$" > "$WORK/out.$place"
echo "out $place" >> "$WORK/order"
echo "$*" >> "$WORK/out.words"
[ ! -e "$WORK/out-ends" ] || { sleep 0.3; exit 2; }
mkdir -p "$2/private"
echo "$$" > "$2/private/out.cfg"
. "$TESTTIME_UNTIL"
testtime_hang
SCRIPT
  stand_in "$version/launch" << 'SCRIPT'
[ ! -e /proc/self/fd/3 ] || touch "$WORK/pipe-leaks"
. "$TESTTIME_UNTIL"
echo "$$" > "$WORK/launch.pid"
echo launch >> "$WORK/order"
printf '%s\n' "$@" > "$WORK/launch.words"
trap 'exit 0' TERM
launch_done() { [ -e "$WORK/launch-ends" ] || testtime_parent_gone "$1"; }
testtime_ppid || exit 0
parent="$TESTTIME_PPID"
TESTTIME_UNTIL_TRIES=1200 TESTTIME_UNTIL_STEP=0.05 testtime_until launch_done "$parent" || true
[ ! -e "$WORK/launch-ends" ] || exit "$(cat "$WORK/launch-ends")"
SCRIPT
}

begin() {
  rm -f "$work/order" "$work/pipe" "$work/said" "$work/answers" "$work/docker.called" "$work/launch-ends" "$work/launch-ends.tmp" "$work"/out.[1-4] "$work/out.words" "$work/launch.pid" "$dir/port"
  : > "$work/pipe"
  "$version/keep" --haproxy "$work/tree" --dir "$dir" --settings "$work/settings" --no-window 3>> "$work/pipe" 2> "${1:-$work/said}" &
  keeper=$!
}

ended() {
  local code=0
  wait "$keeper" || code=$?
  keeper=""
  echo "$code" > "$work/code"
}

other_out() { [ "$(cat "$work/out.1")" != "$1" ]; }

gone() { ! kill -0 "$(cat "$1")" 2> /dev/null; }

test_ready() {
  begin
  await test -e "$work/launch.pid"
  sleep 1.2
  [ ! -s "$work/pipe" ] || fail "ready before the factory answers"
  touch "$work/answers"
  sleep 1.2
  [ ! -s "$work/pipe" ] || fail "ready for a factory that was there before"
  echo 1 > "$dir/port"
  await grep -qx ready "$work/pipe"
  sleep 1.2
  [ "$(cat "$work/pipe")" = ready ] || fail "ready is not said once"
  [ "$(tail -n 1 "$work/order")" = launch ] && [ "$(wc -l < "$work/order")" = 5 ] || fail "the ways out are not there before the factory"
  [ "$(tr '\n' ' ' < "$work/launch.words")" = "--dir $dir --settings $work/settings --no-window " ] || fail "launch has other words"
  [ ! -e "$work/pipe-leaks" ] || fail "somebody else holds the pipe of the starter"
}

test_end() {
  local first
  first="$(cat "$work/out.1")"
  kill -KILL "$first"
  await grep -q "place 1 ended and is started again" "$work/said"
  await other_out "$first"
  kill -TERM "$keeper"
  ended
  [ "$(cat "$work/code")" = 0 ] || fail "asked to end, but the code is $(cat "$work/code")"
  await gone "$work/out.1"
  for place in 2 3 4; do await gone "$work/out.$place"; done
  await gone "$work/launch.pid"
}

test_crash() {
  local code
  for code in 0 7; do
    begin
    await test -e "$work/launch.pid"
    echo "$code" > "$work/launch-ends.tmp"
    mv "$work/launch-ends.tmp" "$work/launch-ends"
    ended
    [ "$(cat "$work/code")" = "$((code == 0 ? 1 : code))" ] || fail "launch ended with $code by itself, keep with $(cat "$work/code")"
    [ ! -s "$work/pipe" ] || fail "a factory that never answered was called ready"
    await gone "$work/out.1"
  done
}

test_halt() {
  local kind
  for kind in file link; do
    if [ "$kind" = file ]; then : > "$dir/HALT"; else ln -s /nowhere "$dir/HALT"; fi
    begin
    ended
    [ "$(cat "$work/code")" = 0 ] && [ "$(cat "$work/pipe")" = ending ] || fail "HALT ($kind) is no asked end"
    [ ! -e "$work/order" ] || fail "something was started in spite of HALT ($kind)"
    rm "$dir/HALT"
  done
}

test_docker() {
  touch "$work/no-docker"
  begin
  sleep 1.5
  [ ! -e "$work/order" ] || fail "started without docker"
  rm "$work/no-docker"
  await test -e "$work/launch.pid"
  kill -TERM "$keeper"
  ended
}

test_halt_in_between() {
  touch "$work/no-docker"
  begin
  await test -e "$work/docker.called"
  : > "$dir/HALT"
  rm "$work/no-docker"
  ended
  [ "$(cat "$work/code")" = 0 ] && [ "$(cat "$work/pipe")" = ending ] && [ ! -e "$work/order" ] || fail "HALT during the wait is not seen"
  rm "$dir/HALT"
}

test_foreign_out() {
  touch "$work/out-ends"
  begin
  touch "$work/out.1" "$work/out.2" "$work/out.3" "$work/out.4"
  ended
  [ "$(cat "$work/code")" = 2 ] && [ ! -e "$work/launch.pid" ] || fail "somebody else's way out is taken for ours"
  rm "$work/out-ends"
}

test_out_ends_again() {
  begin
  await test -e "$work/launch.pid"
  touch "$work/out-ends"
  kill -KILL "$(cat "$work/out.1")"
  sleep 3
  [ "$(grep -c 'out 1' "$work/order")" -le 4 ] || fail "a way out that ends is started without a pause"
  rm "$work/out-ends"
  kill -TERM "$keeper"
  ended
}

test_no_log() {
  begin /dev/full
  await test -e "$work/launch.pid"
  touch "$work/answers"
  echo 2 > "$dir/port"
  await grep -qx ready "$work/pipe"
  sleep 1
  kill -0 "$keeper" || fail "a log that cannot be written ends the factory"
  kill -TERM "$keeper"
  ended
}

test_new_folder() {
  dir="$work/new"
  begin
  await test -e "$work/launch.pid"
  [ ! -e "$dir" ] || fail "keep makes the folder of the factory"
  kill -TERM "$keeper"
  ended
  [ "$(cat "$work/code")" = 0 ] || fail "a new folder ends with $(cat "$work/code")"
  dir="$work/dir"
}

test_hanging_call() {
  touch "$work/docker-hangs"
  begin
  await test -e "$work/docker.called"
  SECONDS=0
  kill -TERM "$keeper"
  ended
  [ "$SECONDS" -le 3 ] || fail "a hanging call keeps the end waiting"
  rm "$work/docker-hangs"
}

test_opencode() {
  local engine
  for engine in "" FACTORY_ENGINE=opencode; do
    { cat "$work/settings.opencode"; echo "$engine"; } > "$work/settings"
    begin
    await test -e "$work/launch.pid"
    [ "$(wc -l < "$work/order")" = 3 ] || fail "two places of OpenCode do not have two ways out"
    [ "$(sort "$work/out.words")" = "$(printf -- '--dir %s --haproxy %s --program opencode --login %s\n' \
      "$work/way/1" "$work/tree" "$work/model-key" "$work/way/2" "$work/tree" "$work/model-key")" ] || fail "OpenCode's ways out have other words"
    kill -TERM "$keeper"
    ended
  done
  echo FACTORY_ENGINE=opencode > "$work/settings"
  begin
  ended
  [ "$(cat "$work/code")" = 2 ] && grep -q 'FACTORY_OPENCODE_OUT_DIR is missing' "$work/said" || fail "OpenCode starts without a way out"
  { cat "$work/settings.opencode"; cat "$work/settings.agy"; } > "$work/settings"
  begin
  await test -e "$work/launch.pid"
  [ "$(grep -c -- '--program' "$work/out.words" || true)" = 0 ] || fail "agy's ways out have the words of OpenCode"
  kill -TERM "$keeper"
  ended
  cp "$work/settings.agy" "$work/settings"
}

test_words() {
  local code=0
  "$version/keep" --dir "$dir" 2> /dev/null || code=$?
  [ "$code" = 2 ] || fail "words without settings give $code"
}

set_up
for part in ready end crash halt halt_in_between docker foreign_out out_ends_again no_log new_folder hanging_call opencode words; do
  "test_$part"
  echo "keep_test: $part ok"
done
echo "keep_test: ok"
