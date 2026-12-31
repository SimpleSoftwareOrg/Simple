# tools/testtime/until.sh: poll a command until it succeeds, or fail as hung.
# Source this file and call: testtime_until CMD [ARG...]
# Returns 0 when the command holds, 1 when it does not within TESTTIME_UNTIL_TRIES checks.
# Also provides testtime_hang [PARENT_PID] to wait until a parent process is gone, and
# testtime_pid_gone PID to check whether a process exited (including unwaited zombies).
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

testtime_ppid() {
  local stat ppid _
  TESTTIME_PPID=""
  [ -r /proc/self/stat ] || return 1
  IFS= read -r stat < /proc/self/stat || return 1
  stat="${stat##*) }"
  read -r _ ppid _ <<< "$stat"
  TESTTIME_PPID="$ppid"
}

testtime_pid_gone() {
  local stat state _
  kill -0 "$1" 2> /dev/null || return 0
  if [ -r "/proc/$1/stat" ]; then
    IFS= read -r stat < "/proc/$1/stat" || return 0
    stat="${stat##*) }"
    read -r state _ <<< "$stat"
    [ "$state" != Z ] || return 0
  fi
  return 1
}

testtime_parent_gone() {
  local want="$1" stat state now_ppid _
  [ -r /proc/self/stat ] || return 0
  IFS= read -r stat < /proc/self/stat || return 0
  stat="${stat##*) }"
  read -r state now_ppid _ <<< "$stat"
  [ "$now_ppid" = "$want" ] || return 0
  [ "$state" != Z ] || return 0
  testtime_pid_gone "$want"
}

testtime_hang() {
  local target="${1:-}"
  if [ -n "$target" ]; then
    TESTTIME_UNTIL_TRIES="${TESTTIME_HANG_TRIES:-1200}" \
      TESTTIME_UNTIL_STEP="${TESTTIME_UNTIL_STEP:-0.05}" \
      testtime_until testtime_pid_gone "$target" || true
    return 0
  fi
  testtime_ppid || return 0
  TESTTIME_UNTIL_TRIES="${TESTTIME_HANG_TRIES:-1200}" \
    TESTTIME_UNTIL_STEP="${TESTTIME_UNTIL_STEP:-0.05}" \
    testtime_until testtime_parent_gone "$TESTTIME_PPID" || true
  return 0
}
