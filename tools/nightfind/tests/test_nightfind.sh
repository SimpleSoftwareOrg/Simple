#!/usr/bin/env bash
# nightfind with invented programs, on an invented memory. No clock is read and no fixed time is waited:
# a case waits for a file, a pipe or the end of a process. Last line: test_nightfind: N passed, 0 failed
set -uo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
TOOL="${NIGHTFIND_TOOL:-$HERE/../nightfind}"
# shellcheck source=tools/testtime/until.sh
. "$HERE/../../testtime/until.sh"
export TEST_PID=$$ # a program that hangs is a `tail` that ends with this test at the latest
export NIGHTFIND_LOOK_SECONDS="${NIGHTFIND_LOOK_SECONDS:-0.05}"
SCRATCH="$(mktemp -d "${TMPDIR:-/tmp}/nightfind-test.XXXXXX")"
trap 'if ! chmod -R u+rwX "$SCRATCH" 2>/dev/null; then :; fi # a case may leave a room read-only
  if ! rm -rf -- "$SCRATCH" 2>/dev/null; then :; fi' EXIT

PASSED=0
FAILED=0
ROOM=""
STATE=""
FUZZ=""
BIN=""
RULES=""
STATUS=0
OUT=""
ERR=""
BG_PID=""
BG_STATUS=0
CHILD_PID=""
CURRENT_TEST=""
RUN_TIMEOUT=60

run_case() {
  local name=$1 status=0
  if [ -n "${NIGHTFIND_TEST_ONLY:-}" ] && [[ $name != *"$NIGHTFIND_TEST_ONLY"* ]]; then return 0; fi
  ( set -e; CURRENT_TEST=$name; trap bg_cleanup EXIT; new_room; "$name" )
  status=$?
  if [ "$status" -eq 0 ]; then
    PASSED=$((PASSED + 1))
  else
    FAILED=$((FAILED + 1))
    printf 'FAIL: %s\n' "$name" >&2
  fi
}

fail() { printf 'FAIL %s: %s\n' "${CURRENT_TEST:-?}" "$*" >&2; return 1; }

assert_eq() {
  local what=$1 got=$2 want=$3
  if [ "$got" != "$want" ]; then
    printf 'FAIL %s: %s\n got: <%s>\n want: <%s>\n stderr: <%s>\n' "$CURRENT_TEST" "$what" "$got" "$want" "$ERR" >&2
    return 1
  fi
}

assert_contains() {
  local what=$1 text=$2 needle=$3
  case $text in
    *"$needle"*) return 0 ;;
  esac
  printf 'FAIL %s: %s: missing <%s> in <%s>\n' "$CURRENT_TEST" "$what" "$needle" "$text" >&2
  return 1
}

assert_not_exists() {
  local path=$1
  if [ -e "$path" ]; then printf 'FAIL %s: %s exists\n' "$CURRENT_TEST" "$path" >&2; return 1; fi
}

read_into() {
  local name=$1 path=$2 content
  content=$(cat -- "$path"; printf x)
  printf -v "$name" '%s' "${content%x}"
}

new_room() {
  ROOM=$(mktemp -d "$SCRATCH/room.XXXXXX")
  STATE="$ROOM/state"
  FUZZ="$ROOM/fuzz"
  BIN="$ROOM/bin"
  mkdir -p "$FUZZ" "$BIN"
  export TEST_ROOM="$ROOM"
  export NIGHTFIND_MEMINFO="$ROOM/meminfo"
  export NIGHTFIND_LOADAVG="$ROOM/loadavg"
  export NIGHTFIND_STAT="$ROOM/stat"
  export NIGHTFIND_UPTIME="$ROOM/uptime"
  export NIGHTFIND_NOW=1700000000
  make_program "$ROOM/clock_is" <<'PROG'
printf '%s\n' "$1" > "$TEST_ROOM/uptime.$$"
mv -- "$TEST_ROOM/uptime.$$" "$TEST_ROOM/uptime" # a reader sees the old time or the new one, never half of it
PROG
  "$ROOM/clock_is" 0
  {
    printf 'cpu  0 0 0 0 0 0 0 0 0 0\n'
    for number in 0 1 2 3 4 5 6 7; do printf 'cpu%s 0 0 0 0 0 0 0 0 0 0\n' "$number"; done
  } > "$ROOM/stat"
  printf '0.00 0.00 0.00 1/1 1\n' > "$ROOM/loadavg"
  memory 64
  RULES=""
  BG_PID=""
  CHILD_PID=""
}

memory() {
  local gigabytes=$1
  printf 'MemTotal: 1 kB\nMemAvailable:   %s kB\n' "$((gigabytes * 1000000))" > "$ROOM/meminfo.new"
  mv -- "$ROOM/meminfo.new" "$ROOM/meminfo"
}

write_settings() {
  local rules=${1-${RULES-}}
  {
    printf 'state %s\nfuzz %s\nseconds 1\nworkers 2\nthreads -999\n' "$STATE" "$FUZZ"
    printf '%s' "$rules"
  } > "$ROOM/settings"
}

make_program() {
  local path=$1
  mkdir -p "$(dirname "$path")"
  { printf '#!/usr/bin/env bash\n'; cat; } > "$path"
  chmod +x "$path"
}

program() {
  make_program "$FUZZ/$1"
}

finds_dirs() {
  local entry
  for entry in "$STATE"/finds/*; do
    if [ -d "$entry" ]; then printf '%s\n' "$entry"; fi
  done | LC_ALL=C sort
}

finds_marks() {
  local entry
  for entry in "$STATE"/finds/*; do
    if [ -f "$entry/FIND" ]; then head -n 1 -- "$entry/FIND"; fi
  done | LC_ALL=C sort
}

wait_for_file() { testtime_until test -e "$1" || fail "file $1 did not appear"; }

wait_for_line() { # the first whole line or word of a file that a program begins to write
  testtime_until test -s "$1" || fail "file $1 stayed empty"
}

must_gone() {
  local pid=$1
  if ! testtime_until testtime_pid_gone "$pid"; then fail "process $pid still runs"; fi
}

wait_bg() {
  if [ -z "$BG_PID" ]; then return 0; fi
  if ! testtime_until testtime_pid_gone "$BG_PID"; then
    printf 'FAIL %s: nightfind still runs\n' "$CURRENT_TEST" >&2
    if ! kill -KILL "$BG_PID" 2>/dev/null; then :; fi # tear down after failure
    return 1
  fi
  BG_STATUS=0
  if ! wait "$BG_PID" 2>/dev/null; then BG_STATUS=$?; fi
  BG_PID=""
}

bg_cleanup() {
  if [ -n "${BG_PID:-}" ]; then
    if ! kill -TERM "$BG_PID" 2>/dev/null; then :; fi # a failed case must not leave nightfind behind
    if ! wait_bg; then :; fi # the failure was already reported
  fi
}

run_tool() {
  local status=0 command=$1
  shift
  write_settings "${RULES-}"
  timeout -k 2 "$RUN_TIMEOUT" "$TOOL" "$command" "$ROOM/settings" "$@" > "$ROOM/out" 2> "$ROOM/err" || status=$?
  STATUS=$status
  read_into OUT "$ROOM/out"
  read_into ERR "$ROOM/err"
  return 0
}

begin() {
  local seconds=${1:-40} rules=${2:-}
  write_settings "$rules"
  "$TOOL" run "$ROOM/settings" "$seconds" > "$ROOM/bg.out" 2> "$ROOM/bg.err" &
  BG_PID=$!
  wait_for_line "$ROOM/pids"
  CHILD_PID=$(awk '{ print $1; exit }' "$ROOM/pids")
}

advance_clock() {
  "$ROOM/clock_is" "$1"
}

looked() { # looked N: so many times nightfind has looked at the machine and begun nothing
  [ -f "$ROOM/looks" ] && [ "$(wc -c < "$ROOM/looks")" -ge "$1" ]
}

run_blocked() {
  # a night that begins nothing ends when the stop signal arrives
  write_settings "${RULES-}"
  make_program "$ROOM/fakebin/sleep" <<PROG
printf x >> "$ROOM/looks"
exec "$(command -v sleep)" "\$@"
PROG
  rm -f "$ROOM/looks"
  PATH="$ROOM/fakebin:$PATH" "$TOOL" run "$ROOM/settings" 1 > "$ROOM/out" 2> "$ROOM/err" &
  BG_PID=$!
  testtime_until looked 4 || fail "it did not look four times"
  if ! kill -TERM "$BG_PID" 2>/dev/null; then :; fi
  wait_bg
  read_into OUT "$ROOM/out"
  read_into ERR "$ROOM/err"
  assert_eq "blocked run exit" "$BG_STATUS" "0"
}

# ---- the cases of the old test, in the same order

test_a_planted_fault_is_kept_once_with_its_seed_and_files() {
  program bad__bin <<'PROG'
seed=${1#-seed=}
out=${7#-artifact_prefix=}
printf input > "${out}crash-1"
printf '==77== ERROR at 0x%x\nSUMMARY: AddressSanitizer: heap-buffer-overflow part.c:12 in part_read\n' "$seed"
exit 77
PROG
  program good__bin <<'PROG'
exit 0
PROG
  RULES=$'most 1\n'
  run_tool run 3
  assert_eq "run exit" "$STATUS" "0"
  assert_eq "run stderr" "$ERR" ""
  mapfile -t folders < <(finds_dirs)
  assert_eq "number of finds" "${#folders[@]}" "1"
  mapfile -t lines < "${folders[0]}/FIND"
  assert_eq "find mark" "${lines[0]}" "bad heap-buffer-overflow part.c:N in part_read"
  case ${lines[1]} in
    'seed '[0-9]*) ;;
    *) fail "seed line is <${lines[1]}>" ;;
  esac
  local seed=${lines[1]#seed }
  assert_contains "seed in command" "${lines[2]}" "-seed=$seed "
  assert_eq "kept file" "$(cat "${folders[0]}/out/crash-1")" "input"
  assert_contains "kept log" "$(cat "${folders[0]}/log")" "ERROR"
  assert_eq "no run folder left" "$(find "$STATE" -maxdepth 1 -name 'run-*' | wc -l)" "0"
  RULES=""
  run_tool count
  assert_eq "count exit" "$STATUS" "1"
  assert_eq "count words" "$OUT" $'1 finds wait: bad heap-buffer-overflow part.c:N in part_read\n'
}

test_two_places_are_two_finds() {
  local texts=(
    $'    #0 0x5571 in __sanitizer::Print x.cpp:1\n    #1 0x5572 in abort (/lib/libc.so+0x12)\n    #2 0x5573 in part_one /src/a.c:7:3\nSUMMARY: libFuzzer: deadly signal'
    $'    #0 0x9571 in __sanitizer::Print x.cpp:1\n    #1 0x9572 in abort (/lib/libc.so+0x12)\n    #2 0x9573 in part_two /src/a.c:9:3\nSUMMARY: libFuzzer: deadly signal'
    $'    #0 0x5571  (/bin/x+0x111) (BuildId: 1)\nSUMMARY: libFuzzer: deadly signal'
    $'    #0 0x5571  (/bin/x+0x222) (BuildId: 1)\nSUMMARY: libFuzzer: deadly signal'
    $'x: src/a.c:12: f: Assertion `size > 0\' failed.'
    $'x: src/b.c:12: f: Assertion `size > 0\' failed.'
  )
  local number rules="workers 6"$'\nmost 6\n'
  make_program "$BIN/print_text" <<'PROG'
cat -- "$1"
exit 77
PROG
  for (( number=0; number<6; number++ )); do
    printf '%s\n' "${texts[$number]}" > "$ROOM/text$number"
    rules+="work same $BIN/print_text $ROOM/text$number"$'\n'
  done
  write_settings "$rules"
  local status=0
  timeout -k 2 60 "$TOOL" run "$ROOM/settings" 1 > "$ROOM/out" 2> "$ROOM/err" || status=$?
  STATUS=$status
  read_into OUT "$ROOM/out"; read_into ERR "$ROOM/err"
  mapfile -t marks < <(finds_marks)
  assert_eq "six marks" "${#marks[@]}" "6"
  assert_eq "mark 1" "${marks[0]}" "same deadly signal 0x111"
  assert_eq "mark 2" "${marks[1]}" "same deadly signal 0x222"
  assert_eq "mark 3" "${marks[2]}" "same deadly signal part_one"
  assert_eq "mark 4" "${marks[3]}" "same deadly signal part_two"
  assert_eq "mark 5" "${marks[4]}" 'same src/a.c:N: f: Assertion `size > N'"'"' failed'
  assert_eq "mark 6" "${marks[5]}" 'same src/b.c:N: f: Assertion `size > N'"'"' failed'
}

test_what_a_run_said_before_much_text_or_before_it_hung() {
  program talks <<'PROG'
printf 'found rule on Text x at step 1: y\n'
awk 'BEGIN { text=""; for (number=0; number<79; number++) text=text "z"; for (number=0; number<9000; number++) print text }'
PROG
  program hangs <<'PROG'
printf 'found rule on Box x at step 1: y\n'
mkfifo pipe
"$TEST_ROOM/clock_is" 3
tail --pid="$TEST_PID" -f /dev/null
PROG
  RULES=$'grace 1\nmost 2\n'
  run_tool run 6
  mapfile -t marks < <(finds_marks)
  assert_eq "two finds" "${#marks[@]}" "2"
  assert_eq "first mark" "${marks[0]}" "hangs rule on Box"
  assert_eq "second mark" "${marks[1]}" "talks rule on Text"
}

test_a_run_that_hangs_makes_room_for_the_next() {
  program hangs <<'PROG'
printf x >> "$TEST_ROOM/begun"
now=$(cat "$TEST_ROOM/uptime")
"$TEST_ROOM/clock_is" "$((now + 5))"
tail --pid="$TEST_PID" -f /dev/null
PROG
  RULES=$'grace 1\nworkers 1\n'
  run_tool run 8
  [ "$(wc -c < "$ROOM/begun")" -gt 1 ]
}

test_a_program_that_empties_its_folder() {
  program empties <<'PROG'
printf 'found rule on Text x\n'
rm -rf -- "$PWD"
PROG
  RULES=$'most 1\n'
  run_tool run 2
  assert_contains "one new find" "$OUT" "new=1"
}

test_a_line_cut_by_the_end_is_no_find() {
  program cut <<'PROG'
printf 'found rule on Text x\nfound rule on Bu'
"$TEST_ROOM/clock_is" 3
tail --pid="$TEST_PID" -f /dev/null
PROG
  RULES=$'grace 1\nmost 1\n'
  run_tool run 4
  mapfile -t marks < <(finds_marks)
  assert_eq "one cut find" "${#marks[@]}" "1"
  assert_eq "cut mark" "${marks[0]}" "cut rule on Text"
}

test_no_file_grows_without_end() {
  program writes <<'PROG'
"$TEST_ROOM/clock_is" 2
exec awk 'BEGIN { text=""; for (number=0; number<99999; number++) text=text "z"; while (1) print text }'
PROG
  run_tool run 1
  assert_contains "no find" "$OUT" "new=0"
  program writes <<'PROG'
printf 'found rule on Text x\n'
exec awk 'BEGIN { text=""; for (number=0; number<99999; number++) text=text "z"; while (1) print text }'
PROG
  RULES=$'most 1\n'
  run_tool run 3
  local logfile
  logfile=$(find "$STATE/finds" -name log -type f | head -n 1)
  [ -n "$logfile" ]
  assert_eq "file limit size" "$(stat -c %s "$logfile")" "20000000"
}

test_the_lowest_priority() {
  program nice <<'PROG'
awk '{ print $19 }' /proc/self/stat >> "$TEST_ROOM/nice"
"$TEST_ROOM/clock_is" 2
PROG
  run_tool run 1
  assert_eq "nice" "$(sort -u "$ROOM/nice")" "19"
}

test_twenty_finds_are_enough() {
  local letters=abcdefghijklmnopqrstuvwxy number
  for (( number=0; number<25; number++ )); do
    printf 'exit 1\n' | program "bad-${letters:number:1}"
  done
  RULES=$'workers 25\n'
  run_tool run 1
  assert_contains "twenty waiting" "$OUT" "waiting=20 "
}

test_a_child_that_a_run_leaves_is_ended() {
  program leaves <<'PROG'
( tail --pid="$TEST_PID" -f /dev/null ) &
printf '%s ' "$!" >> "$TEST_ROOM/pids"
read -r _ < "$TEST_ROOM/go"
PROG
  mkfifo "$ROOM/go"
  begin 40 ""
  echo go > "$ROOM/go"
  must_gone "$CHILD_PID"
}

test_seeds_are_new_each_time() {
  program seeds__bin <<'PROG'
printf '%s\n' "$1" >> "$TEST_ROOM/seeds"
runs=$(wc -l < "$TEST_ROOM/seeds")
if [ "$runs" -ge 3 ]; then "$TEST_ROOM/clock_is" 9; fi
PROG
  run_tool run 6
  mapfile -t seeds < "$ROOM/seeds"
  [ "${#seeds[@]}" -gt 1 ]
  assert_eq "unique seeds" "$(printf '%s\n' "${seeds[@]}" | LC_ALL=C sort -u | wc -l)" "${#seeds[@]}"
}

test_it_stops_when_enough_finds_wait() {
  local letters=abcdef number
  for (( number=0; number<6; number++ )); do
    printf 'exit 1\n' | program "bad${letters:number:1}"
  done
  RULES=$'most 3\n'
  RUN_TIMEOUT=20
  run_tool run 40
  assert_eq "run exit" "$STATUS" "0"
  assert_contains "three waiting" "$OUT" "waiting=3"
  assert_contains "reason" "$OUT" "3 finds wait for a person"
  run_tool run 5
  assert_contains "second night no runs" "$OUT" "runs=0"
  RUN_TIMEOUT=60
}

test_a_find_that_a_person_knows_does_not_come_again() {
  program bad <<'PROG'
exit 1
PROG
  RULES=$'most 1\n'
  run_tool run 2
  local entry key
  entry=$(finds_dirs | head -n 1)
  key=${entry##*/}
  printf '%s\n' "$key" > "$STATE/known"
  mv -- "$entry" "$ROOM/seen"
  program bad <<'PROG'
"$TEST_ROOM/clock_is" 2
exit 1
PROG
  RULES=""
  run_tool run 1
  assert_contains "known blocks find" "$OUT" "new=0 waiting=0"
}

test_the_lines_of_an_explorer_are_finds_also_when_it_ends_well() {
  program quiet <<'PROG'
exit 0
PROG
  make_program "$BIN/screen" <<'PROG'
printf 'found one_line on Text a at step 12: x\n'
printf 'found hover on Button b at step 3: y\n'
PROG
  RULES="work screen $BIN/screen"$'\nmost 2\n'
  run_tool run 2
  mapfile -t marks < <(finds_marks)
  assert_eq "two explorer marks" "${#marks[@]}" "2"
  assert_eq "hover mark" "${marks[0]}" "screen hover on Button"
  assert_eq "one_line mark" "${marks[1]}" "screen one_line on Text"
}

test_nothing_begins_without_memory_threads_or_with_a_stop() {
  program any <<'PROG'
: > "$TEST_ROOM/ran"
PROG
  memory 10
  run_blocked
  memory 64
  RULES=$'threads 100000\n'
  run_blocked
  RULES=""
  touch "$ROOM/stop"
  RULES="stop $ROOM/stop"$'\n'
  run_blocked
  assert_not_exists "$ROOM/ran"
}

test_a_run_makes_room_when_the_memory_goes() {
  program long <<'PROG'
printf '%s ' "$$" >> "$TEST_ROOM/pids"
tail --pid="$TEST_PID" -f /dev/null
PROG
  begin 40 $'seconds 50\n'
  memory 13
  if ! testtime_pid_gone "$CHILD_PID"; then :; else fail "killed too early"; fi
  memory 11
  must_gone "$CHILD_PID"
  assert_eq "no finds" "$(finds_marks)" ""
}

test_a_stop_ends_the_programs_and_leaves_no_rest() {
  program long <<'PROG'
printf '%s ' "$$" >> "$TEST_ROOM/pids"
tail --pid="$TEST_PID" -f /dev/null
PROG
  begin 40 $'seconds 50\n'
  if ! kill -TERM "$BG_PID" 2>/dev/null; then :; fi # the stop signal must be delivered
  wait_bg
  assert_eq "stop exit" "$BG_STATUS" "0"
  must_gone "$CHILD_PID"
  assert_eq "no finds" "$(finds_marks)" ""
  assert_eq "no run rest" "$(find "$STATE" -maxdepth 1 -name 'run-*' | wc -l)" "0"
  assert_contains "night line stopped" "$(cat "$STATE/nights")" "2023-11-14T22:13:20Z"
  assert_contains "stopped reason" "$(cat "$STATE/nights")" "it was stopped"
}

test_a_program_killed_from_outside_is_no_find() {
  program killed <<'PROG'
"$TEST_ROOM/clock_is" 2
kill -KILL $$
PROG
  program shell <<'PROG'
"$TEST_ROOM/clock_is" 2
exit 137
PROG
  program interrupted <<'PROG'
"$TEST_ROOM/clock_is" 2
exit 72
PROG
  RULES=$'workers 3\n'
  run_tool run 1
  assert_contains "outside ends no find" "$OUT" "new=0"
}

test_a_program_that_cannot_start_does_not_stop_the_others() {
  printf '#!/nowhere/at/all\n' > "$FUZZ/broken"
  chmod +x "$FUZZ/broken"
  program bad <<'PROG'
exit 1
PROG
  RULES=$'most 1\n'
  run_tool run 3
  assert_contains "broken counted" "$OUT" "broken=1"
  assert_eq "one find from bad" "$(finds_marks)" "bad ended badly"
}

test_two_at_once_and_wrong_settings() {
  run_tool count
  assert_eq "empty count exit" "$STATUS" "0"
  exec 8>> "$STATE/lock"
  flock -x 8
  RULES=""
  run_tool run 1
  assert_eq "locked exit" "$STATUS" "3"
  exec 8>&-
  local rules
  for rules in 'word 5' 'most' 'work name' 'most x'; do
    RULES=$rules$'\n'
    run_tool count
    assert_eq "wrong settings exit for $rules" "$STATUS" "2"
  done
}

# ---- added cases

test_a_program_that_ignores_term_is_ended() {
  program stubborn <<'PROG'
trap '' TERM
tail --pid="$TEST_PID" -f /dev/null &
printf '%s %s\n' "$$" "$!" >> "$TEST_ROOM/pids"
now=$(cat "$TEST_ROOM/uptime")
"$TEST_ROOM/clock_is" "$((now + 3))"
wait
PROG
  RULES=$'grace 1\n'
  run_tool run 4
  local pid
  for pid in $(cat "$ROOM/pids"); do must_gone "$pid"; done
  assert_eq "no run rest" "$(find "$STATE" -maxdepth 1 -name 'run-*' | wc -l)" "0"
  assert_contains "killed at grace is no find" "$OUT" "new=0"
}

test_a_program_that_starts_a_child_and_goes_leaves_nothing() {
  program goes <<'PROG'
( tail --pid="$TEST_PID" -f /dev/null ) &
printf '%s\n' "$!" >> "$TEST_ROOM/pids"
"$TEST_ROOM/clock_is" 2
exit 0
PROG
  run_tool run 1
  local pid
  for pid in $(cat "$ROOM/pids"); do must_gone "$pid"; done
  assert_eq "no run rest" "$(find "$STATE" -maxdepth 1 -name 'run-*' | wc -l)" "0"
}

test_a_program_that_writes_five_megabytes_to_stderr() {
  program big <<'PROG'
dd if=/dev/zero bs=1000000 count=5 2>/dev/null | tr '\0' 'z' >&2
exit 1
PROG
  RULES=$'most 1\n'
  run_tool run 2
  assert_contains "one new find" "$OUT" "new=1"
  local entry logfile
  entry=$(finds_dirs | head -n 1)
  assert_eq "big mark" "$(head -n 1 "$entry/FIND")" "big ended badly"
  logfile="$entry/log"
  assert_eq "kept log size" "$(stat -c %s "$logfile")" "5000000"
}

test_a_wrong_settings_line_is_refused() {
  printf 'state %s\nfuzz %s\nword 5\n' "$STATE" "$FUZZ" > "$ROOM/settings"
  timeout -k 2 60 "$TOOL" count "$ROOM/settings" > "$ROOM/out" 2> "$ROOM/err" || STATUS=$?
  assert_eq "unknown rule exit" "$STATUS" "2"
  read_into ERR "$ROOM/err"
  assert_eq "unknown rule stderr" "$ERR" $'nightfind: line 3: word is no rule or has the wrong number of words\n'
  assert_not_exists "$STATE"
  printf 'state %s\nfuzz %s\nmost\n' "$STATE" "$FUZZ" > "$ROOM/settings"
  STATUS=0
  timeout -k 2 60 "$TOOL" count "$ROOM/settings" > "$ROOM/out" 2> "$ROOM/err" || STATUS=$?
  assert_eq "missing value exit" "$STATUS" "2"
  read_into ERR "$ROOM/err"
  assert_contains "missing value stderr" "$ERR" "line 3: most is no rule or has the wrong number of words"
  printf 'state %s\nfuzz %s\nmost x\n' "$STATE" "$FUZZ" > "$ROOM/settings"
  STATUS=0
  timeout -k 2 60 "$TOOL" count "$ROOM/settings" > "$ROOM/out" 2> "$ROOM/err" || STATUS=$?
  assert_eq "bad number exit" "$STATUS" "2"
  read_into ERR "$ROOM/err"
  assert_eq "bad number stderr" "$ERR" $'nightfind: invalid literal for int() with base 10: \'x\'\n'
  printf 'state "unclosed\n' > "$ROOM/settings"
  STATUS=0
  timeout -k 2 60 "$TOOL" count "$ROOM/settings" > "$ROOM/out" 2> "$ROOM/err" || STATUS=$?
  assert_eq "quote exit" "$STATUS" "2"
  read_into ERR "$ROOM/err"
  assert_eq "quote stderr" "$ERR" $'nightfind: No closing quotation\n'
  printf 'fuzz %s\n' "$FUZZ" > "$ROOM/settings"
  STATUS=0
  timeout -k 2 60 "$TOOL" count "$ROOM/settings" > "$ROOM/out" 2> "$ROOM/err" || STATUS=$?
  assert_eq "missing state exit" "$STATUS" "2"
  read_into ERR "$ROOM/err"
  assert_eq "missing state stderr" "$ERR" $'nightfind: the settings need a line state\n'
}

test_a_state_folder_that_cannot_be_written_is_refused() {
  local readonly="$ROOM/readonly"
  mkdir -p "$readonly"
  chmod 500 "$readonly"
  printf 'state %s\nfuzz %s\n' "$readonly" "$FUZZ" > "$ROOM/settings"
  timeout -k 2 60 "$TOOL" count "$ROOM/settings" > "$ROOM/out" 2> "$ROOM/err" || STATUS=$?
  assert_eq "unwritable exit" "$STATUS" "2"
  read_into ERR "$ROOM/err"
  assert_eq "unwritable stderr" "$ERR" "nightfind: [Errno 13] Permission denied: '$readonly/finds'"$'\n'
  assert_not_exists "$readonly/finds"
  chmod 700 "$readonly"
}

test_two_nightfinds_at_once() {
  program long <<'PROG'
printf '%s ' "$$" >> "$TEST_ROOM/pids"
tail --pid="$TEST_PID" -f /dev/null
PROG
  begin 40 $'seconds 50\n'
  RULES=""
  run_tool run 1
  assert_eq "second night finder locked out" "$STATUS" "3"
  assert_eq "second has no words" "$OUT" ""
  assert_eq "second has no errors" "$ERR" ""
  if ! kill -TERM "$BG_PID" 2>/dev/null; then :; fi # the stop signal must be delivered
  wait_bg
  assert_eq "first exits cleanly" "$BG_STATUS" "0"
  must_gone "$CHILD_PID"
  assert_eq "one night line" "$(wc -l < "$STATE/nights")" "1"
}

test_a_program_whose_name_has_a_blank() {
  program "has blank__bin" <<'PROG'
printf 'found rule on Text x\n'
exit 0
PROG
  make_program "$BIN/blankwork" <<'PROG'
printf 'found rule on Other y\n'
exit 0
PROG
  RULES="work 'two words' $BIN/blankwork"$'\n'
  RULES+="workers 2"$'\n'
  RULES+="most 2"$'\n'
  run_tool run 2
  mapfile -t marks < <(finds_marks)
  assert_eq "two blank names" "${#marks[@]}" "2"
  assert_eq "blank fuzz name" "${marks[0]}" "has blank rule on Text"
  assert_eq "blank work name" "${marks[1]}" "two words rule on Other"
  local entry
  entry=$(grep -l '^has blank rule on Text$' "$STATE"/finds/*/FIND | head -n 1)
  assert_contains "quoted blank path" "$(cat "$entry")" "'$FUZZ/has blank__bin'"
}

# ---- the cases of this round

test_a_run_ended_before_setsid_is_ended() {
  local realsetsid
  realsetsid=$(command -v setsid)
  mkdir -p "$ROOM/fakebin"
  make_program "$ROOM/fakebin/setsid" <<PROG
: > "$TEST_ROOM/stuck"
printf '%s\n' "\$\$" > "$TEST_ROOM/fake-pid"
tail --pid="$TEST_PID" -f /dev/null
exec "$realsetsid" "\$@"
PROG
  program long <<'PROG'
printf '%s ' "$$" >> "$TEST_ROOM/pids"
tail --pid="$TEST_PID" -f /dev/null
PROG
  write_settings $'seconds 50\nworkers 1\n'
  PATH="$ROOM/fakebin:$PATH" "$TOOL" run "$ROOM/settings" 40 > "$ROOM/out" 2> "$ROOM/err" &
  BG_PID=$!
  wait_for_file "$ROOM/stuck"
  if ! kill -TERM "$BG_PID" 2>/dev/null; then :; fi
  wait_bg
  assert_eq "stop exit" "$BG_STATUS" "0"
  local pid
  for pid in $(cat "$ROOM/fake-pid"); do must_gone "$pid"; done
  assert_eq "no run rest" "$(find "$STATE" -maxdepth 1 -name 'run-*' | wc -l)" "0"
}

test_a_grandchild_with_its_own_session_does_not_hold_the_lock() {
  make_program "$BIN/session_child" <<'PROG'
( setsid tail --pid="$TEST_PID" -f /dev/null ) &
printf '%s\n' "$!" >> "$TEST_ROOM/grandchildren"
now=$(cat "$TEST_ROOM/uptime")
"$TEST_ROOM/clock_is" "$((now + 2))"
exit 0
PROG
  RULES="work session_child $BIN/session_child"$'\n'
  run_tool run 1
  assert_eq "first night exit" "$STATUS" "0"
  run_tool run 1
  assert_eq "second night not locked" "$STATUS" "0"
  local pid
  for pid in $(cat "$ROOM/grandchildren"); do kill -KILL "$pid" 2>/dev/null || :; done
}

test_a_broken_memory_stops_with_an_error_and_a_line() {
  program any <<'PROG'
exit 0
PROG
  printf 'no MemAvailable here\n' > "$ROOM/meminfo"
  run_tool run 3
  assert_eq "broken memory exit" "$STATUS" "2"
  assert_contains "error" "$ERR" "no MemAvailable"
  assert_contains "night line" "$(cat "$STATE/nights")" "it was stopped"
}

test_no_process_of_a_run_stays_alive() {
  program family <<'PROG'
tail --pid="$TEST_PID" -f /dev/null &
printf '%s ' "$!" >> "$TEST_ROOM/pids"
tail --pid="$TEST_PID" -f /dev/null &
printf '%s ' "$!" >> "$TEST_ROOM/pids"
wait
PROG
  RULES=$'grace 1\n'
  begin 40 ""
  if ! kill -TERM "$BG_PID" 2>/dev/null; then :; fi
  wait_bg
  local pid
  for pid in $(cat "$ROOM/pids"); do must_gone "$pid"; done
  assert_eq "no run rest" "$(find "$STATE" -maxdepth 1 -name 'run-*' | wc -l)" "0"
}

# A stand-in for one program, first in PATH, that fails when its words hold the given piece.
broken_program() {
  local name=$1 piece=$2 real
  real=$(command -v "$name")
  mkdir -p "$ROOM/fakebin"
  make_program "$ROOM/fakebin/$name" <<PROG
case " \$* " in *"$piece"*) exit 1 ;; esac
exec "$real" "\$@"
PROG
}

test_a_find_that_cannot_be_kept_is_said() {
  program shop <<'PROG'
printf 'found lost/order on simple//shop:cart\n'
PROG
  broken_program mv finds
  PATH="$ROOM/fakebin:$PATH" run_tool run 3
  assert_eq "exit" "$STATUS" "2"
  assert_contains "reason" "$ERR" "cannot keep a find of shop"
}

test_no_random_numbers_end_the_night() {
  program shop <<'PROG'
exit 0
PROG
  broken_program od -tu4
  PATH="$ROOM/fakebin:$PATH" run_tool run 3
  assert_eq "exit" "$STATUS" "2"
  assert_contains "reason" "$ERR" "no random numbers"
}

test_a_night_without_a_time_is_said() {
  program shop <<'PROG'
exit 0
PROG
  broken_program date -u
  PATH="$ROOM/fakebin:$PATH" run_tool run 0
  assert_eq "exit" "$STATUS" "2"
  assert_contains "reason" "$ERR" "no time for the line of the night"
}

test_a_fault_inside_is_said() {
  local faulty="$ROOM/faulty"
  sed '/^setup_settings "/a : "$NO_SUCH_NAME"' "$TOOL" > "$faulty"
  chmod +x "$faulty"
  TOOL="$faulty" run_tool count
  assert_eq "exit" "$STATUS" "2"
  assert_contains "reason" "$ERR" "a fault inside ended it"
}

test_rests_of_an_earlier_night_go_and_folders_are_private() {
  program shop <<'PROG'
printf 'found lost/order on simple//shop:cart\n'
"$TEST_ROOM/clock_is" 9
PROG
  mkdir -p "$STATE/run-before/out"
  run_tool run 1
  assert_eq "exit" "$STATUS" "0"
  assert_not_exists "$STATE/run-before"
  assert_eq "one find" "$(finds_dirs | wc -l)" "1"
  assert_eq "nobody else reads a find" "$(find "$STATE/finds" -mindepth 1 -perm /077 | wc -l)" "0"
}

# ---- run them all in the order above

run_case test_a_planted_fault_is_kept_once_with_its_seed_and_files
run_case test_two_places_are_two_finds
run_case test_what_a_run_said_before_much_text_or_before_it_hung
run_case test_a_run_that_hangs_makes_room_for_the_next
run_case test_a_program_that_empties_its_folder
run_case test_a_line_cut_by_the_end_is_no_find
run_case test_no_file_grows_without_end
run_case test_the_lowest_priority
run_case test_twenty_finds_are_enough
run_case test_a_child_that_a_run_leaves_is_ended
run_case test_seeds_are_new_each_time
run_case test_it_stops_when_enough_finds_wait
run_case test_a_find_that_a_person_knows_does_not_come_again
run_case test_the_lines_of_an_explorer_are_finds_also_when_it_ends_well
run_case test_nothing_begins_without_memory_threads_or_with_a_stop
run_case test_a_run_makes_room_when_the_memory_goes
run_case test_a_stop_ends_the_programs_and_leaves_no_rest
run_case test_a_program_killed_from_outside_is_no_find
run_case test_a_program_that_cannot_start_does_not_stop_the_others
run_case test_two_at_once_and_wrong_settings
run_case test_a_program_that_ignores_term_is_ended
run_case test_a_program_that_starts_a_child_and_goes_leaves_nothing
run_case test_a_program_that_writes_five_megabytes_to_stderr
run_case test_a_wrong_settings_line_is_refused
run_case test_a_state_folder_that_cannot_be_written_is_refused
run_case test_two_nightfinds_at_once
run_case test_a_program_whose_name_has_a_blank
run_case test_a_run_ended_before_setsid_is_ended
run_case test_a_grandchild_with_its_own_session_does_not_hold_the_lock
run_case test_a_broken_memory_stops_with_an_error_and_a_line
run_case test_no_process_of_a_run_stays_alive
run_case test_a_find_that_cannot_be_kept_is_said
run_case test_no_random_numbers_end_the_night
run_case test_a_night_without_a_time_is_said
run_case test_a_fault_inside_is_said
run_case test_rests_of_an_earlier_night_go_and_folders_are_private

printf 'test_nightfind: %d passed, %d failed\n' "$PASSED" "$FAILED"
[ "$FAILED" -eq 0 ]
