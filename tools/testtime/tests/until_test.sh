#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=tools/testtime/until.sh
. "$here/until.sh"
work="$(mktemp -d "${TMPDIR:-/tmp}/testtime-until.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT

fail() {
  echo "until_test: $*" >&2
  exit 1
}

# Succeeds on first try.
TESTTIME_UNTIL_TRIES=3 TESTTIME_UNTIL_STEP=0 testtime_until true || fail "true did not hold"

# Fails after TESTTIME_UNTIL_TRIES checks when command never holds.
echo 0 > "$work/count"
never() {
  local num
  num="$(cat "$work/count")"
  echo "$((num + 1))" > "$work/count"
  return 1
}
if TESTTIME_UNTIL_TRIES=4 TESTTIME_UNTIL_STEP=0 testtime_until never; then
  fail "never held"
fi
[ "$(cat "$work/count")" = 4 ] || fail "never ran $(cat "$work/count") times, not 4"

# Succeeds once the condition becomes true on a later attempt, with spaces in arguments.
echo 0 > "$work/count"
third() {
  local num
  [ "$1" = "two words" ] || return 2
  num="$(cat "$work/count")"
  num=$((num + 1))
  echo "$num" > "$work/count"
  [ "$num" -ge 3 ]
}
TESTTIME_UNTIL_TRIES=5 TESTTIME_UNTIL_STEP=0 testtime_until third "two words" || fail "third did not hold"
[ "$(cat "$work/count")" = 3 ] || fail "third ran $(cat "$work/count") times, not 3"

# testtime_hang exits once its parent exits.
bash -c '. "$1"; TESTTIME_HANG_TRIES=200 TESTTIME_UNTIL_STEP=0.02 testtime_hang & echo $! > "$2/child.pid"; exit 0' \
  _ "$here/until.sh" "$work"
TESTTIME_UNTIL_TRIES=50 TESTTIME_UNTIL_STEP=0.02 testtime_until test -s "$work/child.pid" || fail "hang child pid missing"
hang_child="$(cat "$work/child.pid")"
TESTTIME_UNTIL_TRIES=100 TESTTIME_UNTIL_STEP=0.02 testtime_until testtime_pid_gone "$hang_child" \
  || { kill -KILL "$hang_child" 2> /dev/null || true; fail "testtime_hang outlived its parent"; }

# testtime_hang stays alive while its parent is alive, then stops after TESTTIME_HANG_TRIES.
TESTTIME_HANG_TRIES=4 TESTTIME_UNTIL_STEP=0 testtime_hang "$$" || fail "bounded testtime_hang failed"

# testtime_pid_gone treats an unwaited zombie child as gone.
bash -c 'exit 0' &
zombie=$!
TESTTIME_UNTIL_TRIES=50 TESTTIME_UNTIL_STEP=0.02 testtime_until testtime_pid_gone "$zombie" || fail "zombie was not seen as gone"
wait "$zombie" 2> /dev/null || true

# testtime_pid_gone sees a running process as alive, then gone after TERM.
TESTTIME_HANG_TRIES=400 TESTTIME_UNTIL_STEP=0.05 testtime_hang "$$" &
live=$!
if testtime_pid_gone "$live"; then
  kill -KILL "$live" 2> /dev/null || true
  fail "live process was seen as gone"
fi
kill -TERM "$live" 2> /dev/null || true
TESTTIME_UNTIL_TRIES=50 TESTTIME_UNTIL_STEP=0.02 testtime_until testtime_pid_gone "$live" || fail "terminated process was not seen as gone"
wait "$live" 2> /dev/null || true

echo "until_test: 7 of 7 cases ok"
