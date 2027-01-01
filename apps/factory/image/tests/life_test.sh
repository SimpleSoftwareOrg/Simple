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
kept_part() {
  local code=0 begun=$SECONDS spent
  idle kept.stat
  bash factory-life 300 kept.stat bash -c 'echo said; sleep 50 & echo $! > kept.pid; exit 3' > kept.out 2> kept.err || code=$?
  spent=$((SECONDS - begun))
  [ ! -e kept.pid ] || kill "$(cat kept.pid)" 2> /dev/null || true
  [ "$code" = 3 ] || fail "kept ended with $code, not with 3"
  [ "$spent" -ge 3 ] || fail "kept ended after $spent s, before 3 s"
  [ "$spent" -lt 20 ] || fail "kept ended after $spent s, not long before 50 s"
  [ "$(cat kept.out)" = said ] || fail "what the agent said before keeping output is lost"
  [ "$(wc -l < kept.err)" = 1 ] || fail "kept did not write one line on error output"
  grep -q 'held' kept.err || fail "kept did not name why reading stopped: $(cat kept.err)"
}
writes_part() {
  local code=0 begun=$SECONDS
  idle writes.stat
  bash factory-life 300 writes.stat bash -c 'echo 0; (for turn in 1 2 3 4; do sleep 1.3; echo "$turn"; done) & exit 3' > writes.out 2> writes.err || code=$?
  [ "$code" = 3 ] || fail "writes ended with $code, not with 3"
  [ "$((SECONDS - begun))" -ge 5 ] || fail "writes ended after $((SECONDS - begun)) s, before 5 s"
  [ "$(cat writes.out)" = "$(printf '0\n1\n2\n3\n4')" ] || fail "the child lines did not all come through"
  [ ! -s writes.err ] || fail "writes wrote to error output: $(cat writes.err)"
}
own77_part() {
  local code=0
  idle own77.stat
  bash factory-life 300 own77.stat bash -c 'exit 77' > own77.out 2> own77.err || code=$?
  [ "$code" = 1 ] || fail "own77 ended with $code, not with 1"
  [ "$(wc -l < own77.err)" = 1 ] || fail "own77 did not write one line on error output"
  grep -q '77' own77.err || fail "own77 did not name 77 on error output: $(cat own77.err)"
}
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
same_moment_part() { # the program and the copier end while factory-life stands still: a look not ended then lasts 900 s, and this test with it
  local code=0
  idle moment.stat
  bash factory-life 900000 moment.stat bash -c '
    main=$PPID
    below() { cat "/proc/$1/task/$1/children"; }
    gone() { for one in $(below "$main"); do cat "/proc/$one/stat"; done | grep -c ") Z "; }
    looking() { for one in $(below "$main"); do for two in $(below "$one"); do cat "/proc/$two/comm"; done; done 2> /dev/null | grep -qx sleep; }
    until looking; do :; done
    (until [ "$(gone)" -ge 2 ]; do :; done; kill -CONT "$main") > /dev/null 2>&1 &
    echo said
    kill -STOP "$main"
    until grep -q ") T " "/proc/$main/stat"; do :; done
    exit 3' > moment.out || code=$?
  [ "$code" = 3 ] && [ "$(cat moment.out)" = said ] || fail "ending at the same moment gave $code and $(cat moment.out)"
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
  codes) (codes_part && same_moment_part) || code=1 ;;
  after) (together kept writes own77) || code=1 ;;
  *) fail "no part $1" ;;
esac
rm -f ./*.stat ./*.stat.new ./*.out ./*.err ./*.pid
exit "$code"
