#!/usr/bin/env bash
set -euo pipefail
[ "$#" -ge 1 ] && [ -x "$1" ] || {
  echo "usage: releaser_trial.sh STARTER [PART [NAME...]]" >&2
  exit 2
}
here="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
# shellcheck source=tools/testtime/until.sh
. "${TESTTIME_UNTIL:-$here/../../../../tools/testtime/until.sh}"
releaser="$here/../factory-releaser"
work="$(mktemp -d "${TMPDIR:-/tmp}/releaser-trial.XXXXXX")"
home="$work/home" dir="$work/dir" keeper="" least_places=16
declare -A version=()

fail() {
  tail -n 20 "$work/said" "$work/starter.said" "$home/release/log" >&2 || true
  echo "releaser_trial: $*" >&2
  exit 1
}

stop_starter() {
  [ -n "$keeper" ] || return 0
  kill -TERM "$keeper" 2> /dev/null || true
  if ! TESTTIME_UNTIL_TRIES=100 TESTTIME_UNTIL_STEP=0.05 testtime_until testtime_pid_gone "$keeper"; then
    echo "releaser_trial: starter $keeper did not stop after TERM" >&2
    kill -KILL "$keeper" 2> /dev/null || true
    TESTTIME_UNTIL_TRIES=40 TESTTIME_UNTIL_STEP=0.05 testtime_until testtime_pid_gone "$keeper" \
      || echo "releaser_trial: starter $keeper still alive after KILL" >&2
  fi
  wait "$keeper" 2> /dev/null || true
  keeper=""
}
end_all() {
  local program
  [ -z "$keeper" ] || kill -KILL "$keeper" 2> /dev/null || true
  program="$(awk '$1 == "run" {print $4; exit}' "$home/run" 2> /dev/null || true)"
  if [[ "$program" =~ ^[1-9][0-9]+$ ]] && grep -qzF "$home/app/" "/proc/$program/cmdline" 2> /dev/null; then kill -KILL "$program" 2> /dev/null || true; fi
  rm -rf -- "$work"
}
trap end_all EXIT

program() {
  local text=""
  IFS= read -r -d '' text || true
  printf '#!/usr/bin/env bash\n%s' "$text" > "$1"
  chmod 755 "$1"
}

part() {
  local digest
  program "$work/part"
  read -r digest _ < <(sha256sum "$work/part")
  /usr/bin/mv "$work/part" "$home/parts/$digest"
  echo "#: part $digest $1" >> "$work/parts"
}

make_version() {
  local name="$1" body="$2" replay="$3" back="$4" digest
  : > "$work/parts"
  part factory-check <<< "[ -s \"\$2/events.raw\" ] && [ -d \"\$2/blobs\" ] || exit 9; echo $name $replay; exit $replay"
  [ "$name" = nohand ] || part factory-handback <<< "[ \"\$1\" = check ] && [ -x \"\$2\" ] && [ -s \"\$3/events.raw\" ] || exit 9; [ ! -e \"\$WORK/forgets-$name\" ] || . \"\$WORK/forgets-$name\"; echo $name $back; exit $back"
  part factory-call <<< "echo $name >> \"\$WORK/tried\"; [ \"\$(cat \"\$WORK/lives\")\" = $name ] && [ ! -e \"\$WORK/silent-$name\" ] || exit 2; echo \"\$3\" >> \"\$WORK/asked\"; . \"\$WORK/sick-$name\" 2> /dev/null || true; cat \"\$WORK/runs\""
  program "$work/start" < <(
    printf '%s\n' "$(< "$work/parts")"
    echo "case \"\${1:-}\" in look) [ ! -e \"\$WORK/torn-$name\" ] || { echo part is missing >&2; exit 2; }; exit 0 ;; settle) echo $name >> \"\$WORK/settled\"; exit 0 ;; esac"
    echo "echo $name >> \"\$WORK/starts\"; $body"
  )
  read -r digest _ < <(sha256sum "$work/start")
  /usr/bin/mv "$work/start" "$home/app/$digest"
  version["$name"]="$digest"
}

docker() {
  [ ! -e "$WORK/no-docker" ] || return 1
  [ ! -e "$WORK/containers" ] || cat "$WORK/containers"
}
timeout() { # a tenth of the time before the hard end
  [ "$1" != -k ] || set -- -k "$(($2 / 10)).$(($2 % 10))" "${@:3}"
  command timeout "$@"
}
cp() {
  [ ! -e "$WORK/full" ] || [[ "$*" != *events.raw* ]] || return 1
  command cp "$@"
}
sync() { :; }
mv() {
  die_at before
  command mv "$@"
  die_at after
}
die_at() {
  local count
  [ -s "$WORK/die.at" ] && [ -s "$WORK/releaser.pid" ] || return 0
  echo "$1" >> "$WORK/die.count"
  mapfile -t count < "$WORK/die.count"
  [ "${#count[@]}" = "$(< "$WORK/die.at")" ] || return 0
  kill -KILL "$(< "$WORK/releaser.pid")"
}

set_up() {
  mkdir -p "$home/app" "$home/parts" "$dir/blobs"
  export WORK="$work" RELEASER_PAUSE_S=0.1 RELEASER_ASK_S=0 RELEASER_WATCH_S=20
  export TESTTIME_UNTIL="${TESTTIME_UNTIL:-$here/../../../../tools/testtime/until.sh}"
  cp "$1" "$work/real-starter"
  export -f docker cp sync mv die_at
  program "$home/starter" <<< 'case "$2" in take | back) die_at before ;; esac; if [ "$2" = back ] && [ -e "$WORK/fail-back" ]; then rm "$WORK/fail-back"; exit 1; fi; if [ "$2" = take ] && [ -e "$WORK/lose-take" ]; then "$WORK/real-starter" "$@" > /dev/null; exit 1; fi; "$WORK/real-starter" "$@"; code=$?; case "$2" in take | back) die_at after ;; esac; exit $code'
  head -c 4096 /dev/urandom > "$dir/events.raw"
  echo "no runs" > "$work/runs"
}

need() {
  local live="trap 'exit 0' TERM; echo $1 > \"\$WORK/lives\"; echo ready >&3; . \"\$TESTTIME_UNTIL\"; testtime_hang"
  local change="printf x | dd of=\"$dir/events.raw\" conv=notrunc status=none"
  [ -z "${version[$1]:-}" ] || return 0
  case "$1" in
    old | good | nohand) make_version "$1" "$live" 0 0 ;;
    noway) make_version "$1" "$live" 0 1 ;;
    other) make_version "$1" "$live" 1 0 ;;
    ends) make_version "$1" 'exit 3' 0 0 ;;
    mute) make_version "$1" 'trap "exit 0" TERM; . "$TESTTIME_UNTIL"; testtime_hang' 0 0 ;;
    silent) make_version "$1" "touch \"\$WORK/silent-silent\"; $live" 0 0 ;;
    late) make_version "$1" 'trap "exit 0" TERM; echo late > "$WORK/lives"; echo ready >&3; sleep 0.4; exit 5' 0 0 ;;
    biter) make_version "$1" "$change; exit 3" 0 0 ;;
    eater) make_version "$1" "$change; $live" 0 0 ;;
    *) fail "there is no version $1" ;;
  esac
}

await() {
  TESTTIME_UNTIL_TRIES=200 TESTTIME_UNTIL_STEP=0.1 testtime_until "$@" || fail "waited too long for: $*"
}

proven() { grep -qE "^run [0-9]+ ready " "$home/run" && grep -qx "proven ${version[$1]}" "$home/run"; }

starter_answers() {
  local said
  said="$("$work/real-starter" "$home" status 2> /dev/null)" || return 1
  grep -q "^state " <<< "$said" && ! grep -qx "state no starter" <<< "$said"
}

begin_starter() {
  local early=0
  "$work/real-starter" "$home" run --ready-ms 1500 --trial-ms "$1" --end-ms 1000 --pause-ms 50 2> "$work/starter.said" &
  keeper=$!
  starter_up() {
    starter_answers && return 0
    if ! kill -0 "$keeper" 2> /dev/null; then
      starter_answers && return 0
      early=1
      return 0
    fi
    return 1
  }
  TESTTIME_UNTIL_TRIES=200 TESTTIME_UNTIL_STEP=0.1 testtime_until starter_up || fail "waited too long for: starter_answers"
  [ "$early" = 0 ] || fail "the starter did not come up"
}

begin_with_old() {
  need old
  stop_starter
  rm -rf -- "$home/run" "$home/pipe" "$home/socket" "$home/lock" "$home/release" "$home/app/journal" "$home/app/versions"
  rm -f "$work/starts" "$work/settled" "$work/said" "$work"/silent-* "$work"/sick-* "$work"/forgets-* "$work/odd" "$work/tried" "$work/containers" "$work"/die.* "$work/hold" "$work/releaser.pid" "$work"/torn-* "$work/no-docker" "$work/full"
  echo "no runs" > "$work/runs"
  head -c 4096 /dev/zero | tr '\0' e > "$dir/events.raw"
  "$work/real-starter" "$home" take "${version[old]}" > /dev/null
  begin_starter "${1:-300}"
  await proven old
}

release() {
  local code=0
  "$releaser" "$home" "$@" 2>> "$work/said" &
  echo "$!" > "$work/releaser.pid"
  wait "$!" 2> /dev/null || code=$?
  [ ! -e "$home/release/lock" ] || flock -w 20 "$home/release/lock" true || fail "something still holds the lock"
  echo "$code" > "$work/code"
}

order_for() {
  need "$1"
  release release "${version[$1]}" --dir "$dir" --hold "$work/hold" "${@:2}"
}

is() {
  local what="$1" code="$2" runs="$3" kept="${4:-}"
  [ "$(cat "$work/code")" = "$code" ] || fail "$what: the code is $(cat "$work/code"), not $code"
  await proven "$runs"
  [ "$(cat "$work/lives")" = "$runs" ] || fail "$what: $(cat "$work/lives") runs, not $runs"
  [ ! -e "$work/hold" ] && { [ -n "$kept" ] || [ ! -e "$home/release/past" ]; } || fail "$what: the hold or the copy of the past is still there"
  echo "releaser_trial: $what ok"
}

started() { [ "$(tr '\n' ' ' < "$work/starts")" = "$1 " ] || fail "started: $(tr '\n' ' ' < "$work/starts"), not $1"; }

part_good() {
  begin_with_old
  order_for good
  is "a good version stays" 0 good
  [ "$(cat "$work/settled")" = good ] || fail "the good version was not settled"
}

part_bad() {
  begin_with_old
  leaves_old "$1"
}

leaves_old() {
  order_for "$1"
  is "version $1 leaves the old one running" 1 old
  [ ! -e "$work/settled" ] || fail "a bad version was settled"
}

begin_long() {
  begin_with_old
  stop_starter
  begin_starter "$1"
  await grep -q "^run [0-9]* ready " "$home/run"
}

part_late() {
  begin_long 4000
  order_for late
  [ "$(cat "$work/code")" = 1 ] || fail "version late: the code is $(cat "$work/code"), not 1"
  [ "$(cat "$work/lives")" = old ] && [ ! -e "$work/hold" ] || fail "version late: $(cat "$work/lives") runs, not old, or the hold is still there"
  [ ! -e "$work/settled" ] && ! grep -q " settle " "$home/release/log" || fail "a version is settled before its trial has passed"
  echo "releaser_trial: a version that ends in its trial leaves the old one running ok"
}

part_changes() {
  begin_with_old
  order_for "$1"
  is "version $1 changes old events and is left" 1 old kept
  grep -q "left .*OLD EVENTS WERE CHANGED" "$home/release/log" || fail "nobody is told that old events were changed"
  order_for good
  [ "$(cat "$work/code")" = 2 ] || fail "a release begins although old events were changed"
  [ "$(head -c 1 "$home/release/before-change/events.raw")" = e ] || fail "the copy from before is gone"
}

part_lost_take() {
  begin_with_old
  touch "$work/lose-take"
  order_for good
  rm "$work/lose-take"
  is "a lost answer to take is no refusal" 0 good
}

part_lost_row() {
  begin_with_old
  chmod 400 "$home/app/journal"
  order_for good
  is "a journal that cannot be written is no refusal" 0 good
}

part_broken_off() {
  begin_with_old
  order_for silent &
  await grep -q " watch " "$home/release/log"
  grep -q "^factory-releaser " "$work/hold" || fail "the hold file is not there while the new version is on trial"
  kill -TERM "$(cat "$work/releaser.pid")"
  wait "$!"
  [ "$(cat "$work/code")" != 1 ] && [ "$(cat "$work/code")" != 0 ] || fail "a release that was broken off says that it ended"
  release go-on
  is "a release that was broken off goes on" 1 old
}

part_asks() {
  begin_long 3000
  rm -f "$work/asked"
  RELEASER_ASK_S=1 order_for good
  is "a version that answers seldom asked stays" 0 good
  [ "$(grep -cx runs "$work/asked")" = 4 ] || fail "the runs are asked $(grep -cx runs "$work/asked") times, not twice of each version"
  [[ "$(grep -cx status "$work/asked")" =~ ^[1-3]$ ]] || fail "the new version is asked $(grep -cx status "$work/asked") times in its trial of three seconds"
}

sick() {
  echo "$2" > "$work/sick-good"
  order_for good
  is "a version that $1" "$3" "$4"
}

tried() { [ "$(grep -cx "$1" "$work/tried")" = "$2" ] || fail "$1 was asked $(grep -cx "$1" "$work/tried") times, not $2"; }

part_tells_no_runs() {
  begin_with_old
  sick "does not tell its runs is left" '[ "$3" != runs ] || exit 2' 1 old
  tried good 3
}

part_falls_silent() {
  begin_long 1500
  sick "falls silent in the middle is left" 'touch "$WORK/silent-good"' 1 old
  tried good 4
}

forgets() { # ANSWER : what the check of the new version says once that version has run
  begin_with_old
  printf '%s\n' '! grep -qx good "$WORK/starts" || {' 'echo "asked while $(tail -n 1 "$WORK/starts") runs" >> "$WORK/forgets-asked"' 'echo "old program: $2"' "$1" '}' > "$work/forgets-good"
  sick "$2" '[ "$3" != runs ] || exit 2' 1 old
  [ "$(cat "$work/forgets-asked")" = "asked while old runs" ] || fail "asked: $(cat "$work/forgets-asked")"
  tail -n 1 "$home/release/log" | grep -q " left $3" || fail "the last line is not: $3"
  [ ! -e "$home/release/forgets" ] || fail "the copy for the question is still there"
}

part_forgets() {
  forgets 'echo "way back: different; project 2 Second is held by a person: open it and lift every hold first"; exit 1' "is left while a person holds a project" \
    ".*THE OLD VERSION DOES NOT KNOW this and may start runs there: project 2 Second is held by a person\. it runs but does not answer$"
}

part_forgets_nothing() {
  forgets 'echo "way back: can go back"; exit 0' "is left and nothing is forgotten" ".* it runs but does not answer$"
}

asks_on_the_way_back() { # VERSION WHAT : begins at the last step, as after a kill, so that the question alone takes time
  need "$1"
  mkdir -p "$home/release"
  printf '%s\n' "step back" "new ${version[$1]}" "old ${version[old]}" "dir $dir" "why it runs but does not answer" hold own_hold past parts_read mark bytes sum > "$home/release/order"
  release go-on
  is "$2" 1 old
  [ ! -e "$home/release/forgets" ] || fail "the copy for the question is still there"
}

not_known() { tail -n 1 "$home/release/log" | grep -q " left .* it runs but does not answer\. What the old version forgets is not known: $1$" || fail "the last line does not say: $1"; }

part_forgets_unknown() {
  begin_with_old
  echo 'echo "way back: io error"; exit 1' > "$work/forgets-good"
  asks_on_the_way_back good "a version that is left and its check cannot read"
  not_known "way back: io error"
}

part_forgets_nobody() {
  begin_with_old
  asks_on_the_way_back nohand "a version that is left and nobody can be asked"
  not_known "nobody could be asked"
}

part_forgets_otherwise() {
  forgets 'echo "way back: different"; exit 1' "is left and the old one answers otherwise" ".* THE OLD VERSION tells the runs, the tasks or the presses otherwise\. it runs but does not answer$"
}

part_forgets_again() {
  begin_with_old
  printf '%s\n' '! grep -qx good "$WORK/starts" || {' '[ -e "$WORK/forgets-once" ] || { : > "$WORK/forgets-once"; kill -KILL "$(cat "$WORK/releaser.pid")"; exit 1; }' \
    'echo "way back: different; project 2 Second is held by a person: open it"; exit 1' '}' > "$work/forgets-good"
  echo '[ "$3" != runs ] || exit 2' > "$work/sick-good"
  order_for good || true
  [ -e "$home/release/forgets" ] || fail "the release was not killed while it asked"
  release go-on
  is "a release that was killed while it asked asks again" 1 old
  tail -n 1 "$home/release/log" | grep -q " left .*DOES NOT KNOW.*project 2 Second is held by a person" || fail "after the kill it is not named"
  [ ! -e "$home/release/forgets" ] || fail "the copy for the question is still there"
}

part_forgets_hangs() {
  begin_with_old
  echo 'trap "" TERM; . "$TESTTIME_UNTIL"; testtime_hang; : > "$WORK/forgets-end"' > "$work/forgets-good"
  export -f timeout
  RELEASER_FORGETS_S=0.2 asks_on_the_way_back good "a version that is left and its check hangs"
  not_known "no answer in 0.2 s"
  [ ! -e "$work/forgets-end" ] || fail "the check was not ended"
}

part_misses_some() {
  begin_long 1500
  sick "misses every second question stays" 'if [ -e "$WORK/odd" ]; then rm "$WORK/odd"; exit 2; else touch "$WORK/odd"; fi' 0 good
}

part_failed_back() {
  begin_with_old
  touch "$work/fail-back"
  order_for silent
  is "a going back that fails once is asked again" 1 old
  [ ! -e "$work/fail-back" ] || fail "nobody asked to go back"
}

part_person() {
  begin_with_old
  need other
  order_for silent &
  await grep -q " watch " "$home/release/log"
  "$work/real-starter" "$home" take "${version[other]}" > /dev/null
  wait "$!"
  is "a version that a person takes meanwhile stays" 1 other
  tail -n 1 "$home/release/log" | grep -q "What that one forgets is not known$" || fail "it is not said that the third version was not asked"
}

part_settle() {
  begin_with_old
  order_for good
  sed -i 's/^step stays$/step settle/' "$home/release/order"
  "$work/real-starter" "$home" back > /dev/null
  await proven old
  rm "$work/settled"
  release go-on
  is "nothing is settled that does not run" 1 old
  [ ! -e "$work/settled" ] || fail "settled a version that does not run"
}

part_hold() {
  begin_with_old
  echo mine > "$work/hold"
  order_for good
  [ "$(cat "$work/code") $(cat "$work/hold")" = "0 mine" ] || fail "somebody else's hold is gone"
  rm "$work/hold"
  order_for old --past-unproven $'two\nlines'
  [ "$(cat "$work/code")" = 2 ] || fail "a reason of two lines is taken"
  release release "${version[old]}" --dir "$dir" --hold "$work/none/hold"
  [ "$(cat "$work/code")" = 2 ] || fail "a hold file that cannot be written is taken"
  echo "releaser_trial: hold and words ok"
}

part_refuses_versions() {
  begin_with_old
  order_for noway
  is "a version without a way back is not started" 1 old
  order_for other
  is "another past is refused" 1 old
  order_for nohand
  is "a version without the program for the way back is refused" 1 old
  started old
}

part_refuses_torn() {
  begin_with_old
  touch "$work/torn-good"
  order_for good
  is "a new version that cannot start is refused" 1 old
  rm "$work/torn-good"
  touch "$work/torn-old"
  order_for good
  is "an old version that could not start again refuses" 1 old
  rm "$work/torn-old"
  started old
}

part_refuses_runs() {
  begin_with_old
  touch "$work/no-docker"
  order_for good
  is "a docker that does not answer refuses" 1 old
  rm "$work/no-docker"
  echo factory-12 > "$work/containers"
  order_for good
  is "the container of a run refuses" 1 old
  rm "$work/containers"
  echo "run 4: issue 5, running" > "$work/runs"
  order_for good
  is "a run at work refuses" 1 old
  started old
}

part_refuses_publish() {
  begin_with_old
  echo "run 4: issue 5, ready" > "$work/runs"
  order_for good
  is "a run that waits for Publish refuses" 1 old
  order_for noway --parts-read
  is "with the word of a person it does not refuse for that" 1 old
  grep -q "there is no way back" "$home/release/order" || fail "--parts-read does nothing"
  started old
}

part_refuses_copy() {
  local name
  begin_with_old
  need good
  for name in 1 2 3 4 5; do echo "$name" > "$dir/blobs/$name"; done
  head -c 262144 /dev/zero > "$dir/blobs/3"
  (
    ulimit -f 64
    order_for good
  )
  is "a copy that is cut in the middle of one file refuses" 1 old
  grep -q "the past cannot be copied" "$home/release/order" || fail "a cut copy of the past is asked"
  started old
}

part_refuses_folder() {
  begin_with_old
  mkdir -p "$home/release"
  chmod 500 "$home/release"
  [ ! -w "$home/release" ] || return 0
  order_for good
  chmod 700 "$home/release"
  grep -q "cannot be written, nothing was changed" "$work/said" || fail "no clear word about a folder that cannot be written"
  [ "$(cat "$work/code")" != 0 ] && [ "$(cat "$work/lives")" = old ] && [ ! -e "$work/hold" ] || fail "a folder that cannot be written changes something"
  started old
  echo "releaser_trial: a folder that cannot be written refuses ok"
}

part_refuses_way() {
  begin_with_old
  touch "$work/full"
  order_for good
  is "a past that cannot be copied refuses" 1 old
  grep -q "the past cannot be copied" "$home/release/order" || fail "a cut copy of the past is asked"
  rm "$work/full"
  echo garbage > "$work/runs"
  order_for good
  is "an answer without runs refuses" 1 old
  echo "no runs" > "$work/runs"
  "$work/real-starter" "$home" freeze > /dev/null
  order_for good
  is "a closed way refuses" 1 old
  "$work/real-starter" "$home" thaw > /dev/null
  started old
}

part_past_unproven() {
  begin_with_old
  order_for other --past-unproven "wanted change"
  is "with the word of a person another past goes on" 0 other
  grep -q "check .*the past may stay unproven: wanted change" "$home/release/log" || fail "the word of the person is not in the log"
}

runs_version() {
  local said
  said="$("$work/real-starter" "$home" status 2> /dev/null)" || return 1
  grep -qx "state runs" <<< "$said" \
    && grep -qx "version ${version[$1]}" <<< "$said" \
    && grep -qx "started ${version[$1]}" <<< "$said"
}

part_old_on_trial() {
  begin_with_old
  need other
  stop_starter
  begin_starter 60000
  "$work/real-starter" "$home" take "${version[other]}" > /dev/null || fail "the starter takes nothing"
  await grep -qx other "$work/lives"
  await runs_version other
  order_for good
  [ "$(cat "$work/code")" = 1 ] && grep -q "still on trial" "$home/release/order" || fail "a version on trial is taken for a way back"
  echo "releaser_trial: a version on trial is no way back ok"
}

part_killed() {
  local name="$1" at="$2" runs=good code=0
  [ "$name" = good ] || { runs=old; code=1; }
  begin_with_old
  echo "$at" > "$work/die.at"
  order_for "$name"
  if [ "$(cat "$work/code")" = 137 ]; then
    rm "$work/die.at"
    if [ -e "$home/release/order" ]; then release go-on; else order_for "$name"; fi
  elif [ "$at" -le "$least_places" ]; then
    fail "there is no place $at any more"
  fi
  is "$name, killed at place $at" "$code" "$runs"
  [ "$(grep -c "^$name\$" "$work/starts")" = 1 ] || fail "$name was started more than once"
}

set_up "$1"
if [ "$#" -ge 2 ]; then
  "part_$2" "${@:3}"
else
  part_good
  for name in ends mute silent; do part_bad "$name"; done
  for name in eater biter; do part_changes "$name"; done
  for part in late lost_take lost_row broken_off asks tells_no_runs falls_silent forgets forgets_nothing forgets_unknown forgets_nobody forgets_otherwise forgets_again forgets_hangs misses_some failed_back person settle hold refuses_versions refuses_torn refuses_runs refuses_publish refuses_copy refuses_folder refuses_way past_unproven old_on_trial; do "part_$part"; done
  for name in good ends; do
    for at in {1..18}; do part_killed "$name" "$at"; done
  done
fi
echo "releaser_trial: ok"
