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

echo "until_test: 3 of 3 cases ok"
