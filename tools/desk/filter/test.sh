#!/bin/bash
# test.sh IMAGE: what the filter lets through and what it refuses, against a stand-in for the world. No real site is asked. Then each rule is
# taken out once, and what it refused must pass: so every refusal here comes from its rule and not from something else.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
[ $# = 1 ] || desk_fail "usage: test.sh IMAGE"
work=$(mktemp -d "$DESK_HOME/filtertest.XXXXXX")
name=test-$$
world=desk-world-$$
export DESK_FILTER_NETWORK=container:$world DESK_FILTER_IMAGE=$1
finish() {
  local code=$?
  trap - EXIT INT TERM
  "$here/filter.sh" stop "$name" > /dev/null 2>&1 || true
  "$here/world.sh" stop "$world" || true
  rm -rf "$work" "$DESK_HOME/filter/$name"
  [ $code = 0 ] || echo "== FAILED"
  exit $code
}
trap finish EXIT
trap 'exit 130' INT TERM
"$here/world.sh" start "$world" "$1" "$work/world"
python3 -I "$here/refusals.py" "$here" "$work" "$name" | tee "$work/said"
grep -q '^THE END$' "$work/said" || desk_fail "the test did not reach its end"
echo "== PASSED: $(grep -c '^  ok ' "$work/said") checks; image $(docker image inspect -f '{{.Id}}' "$1" | cut -c8-19)"
