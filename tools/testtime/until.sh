# tools/testtime/until.sh: poll a command until it succeeds, or fail as hung.
# Source this file and call: testtime_until CMD [ARG...]
# Returns 0 when the command holds, 1 when it does not within TESTTIME_UNTIL_TRIES checks.
# Never returns a duration. This is the single shell helper allowed to call sleep.

testtime_until() {
  local tries="${TESTTIME_UNTIL_TRIES:-200}"
  local step="${TESTTIME_UNTIL_STEP:-0.05}"
  local left="$tries"
  until "$@" > /dev/null 2>&1; do
    left=$((left - 1))
    if [ "$left" -le 0 ]; then
      return 1
    fi
    sleep "$step"
  done
  return 0
}
