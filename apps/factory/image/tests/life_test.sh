#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$here"
fail() {
  echo "life_test: $1" >&2
  exit 1
}
idle() { printf 'usage_usec 5\nuser_usec 5\n' > "$1"; }
busy() {
  local spent=0
  while [ -e "$1" ]; do
    spent=$((spent + 1000000))
    printf 'usage_usec %s\n' "$spent" > "$1.new" && mv "$1.new" "$1"
    sleep 0.1
  done
}
runs() { # NAME WANTED-CODE LEAST-SECONDS STAT SCRIPT
  local code=0 begun=$SECONDS
  bash factory-life 300 "$4" bash -c "$5" > "$1.out" || code=$?
  [ "$code" = "$2" ] || fail "$1 ended with $code, not with $2"
  [ "$((SECONDS - begun))" -ge "$3" ] || fail "$1 ended after $((SECONDS - begun)) s, before $3 s"
}
silent_part() {
  idle still.stat
  runs silent 77 3 still.stat 'echo said; sleep 50 & sleep 50'
  [ "$(cat silent.out)" = said ] || fail "what the agent said before is lost"
}
anew_part() {
  idle anew.stat
  runs anew 77 5 anew.stat 'sleep 2; echo again; sleep 50'
}
works_part() {
  local updater
  idle works.stat
  busy works.stat &
  updater=$!
  runs works 3 5 works.stat 'sleep 6; exit 3'
  kill "$updater"
}
talks_part() {
  idle talks.stat
  runs talks 0 5 talks.stat 'for turn in 1 2 3 4; do sleep 1.5; echo "$turn"; done'
  [ "$(cat talks.out)" = "$(printf '1\n2\n3\n4')" ] || fail "the lines did not come through"
}
unread_part() { runs unread 4 5 none.stat 'sleep 6; exit 4'; }
codes_part() {
  idle codes.stat
  runs plain 0 0 codes.stat 'exit 0'
  runs own 1 0 codes.stat 'exit 77'
  runs signal 143 0 codes.stat 'kill -TERM $$'
  runs interrupts 0 0 codes.stat '[ "$((0x$(awk "/^SigIgn/ { print \$2 }" /proc/self/status) & 6))" = 0 ]'
  runs whole 0 0 codes.stat 'head -c 300000 /dev/zero | tr "\0" x'
  [ "$(wc -c < whole.out)" = 300000 ] || fail "a long line was cut"
  code=0
  bash factory-life 99 codes.stat true 2> /dev/null || code=$?
  [ "$code" = 64 ] || fail "99 ms are not refused"
}
together() {
  local part waited=()
  for part in "$@"; do
    "${part}_part" &
    waited+=("$!")
  done
  for part in "${waited[@]}"; do wait "$part" || fail "a part failed"; done
}
code=0
case "$1" in
  ends) (together silent anew) || code=1 ;;
  goes_on) (together works talks unread) || code=1 ;;
  codes) (codes_part) || code=1 ;;
  *) fail "no part $1" ;;
esac
rm -f ./*.stat ./*.stat.new ./*.out
exit "$code"
