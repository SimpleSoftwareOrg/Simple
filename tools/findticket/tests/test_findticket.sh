#!/usr/bin/env bash
# findticket with invented finds and invented commands.
set -uo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
TOOL="$HERE/../findticket"
PLAYER="$HERE/player"
GH="$HERE/gh"
CLOSED="$HERE/closed"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/findticket-test.XXXXXX")"
ROOM=""
FINDS=""
STATE=""
PASSED=0
FAILED=0
CURRENT=""
CASE_OK=1
OUT=""
ERR=""
RC=0
FILE_TEXT=""
PREPARED_KEY=""
OPENED=""

cleanup() {
  if [[ -n $ROOM && -d $ROOM ]]; then
    # A read-only room needs its permissions back before it can go.
    if ! chmod -R u+rwX "$ROOM" 2>/dev/null; then :; fi
    rm -rf -- "$ROOM"
  fi
  if [[ -n $WORK && -d $WORK ]]; then
    rm -rf -- "$WORK"
  fi
}
trap cleanup EXIT

file_text() {
  local raw
  raw="$( { cat -- "$1" && printf x; } 2>/dev/null )"
  FILE_TEXT="${raw%x}"
}
expect_eq() {
  if [[ $1 != "$2" ]]; then fail "want [$1], got [$2]"; fi
}
expect_contains() {
  if [[ $2 != *"$1"* ]]; then fail "missing [$1] in [$2]"; fi
}
expect_not_contains() {
  if [[ $2 == *"$1"* ]]; then fail "found [$1] in [$2]"; fi
}
fail() {
  CASE_OK=0
  printf 'FAIL: %s: %s\n' "$CURRENT" "$1"
}

write_settings() {
  local skip=${1:-} extra=${2:-} row
  : > "$ROOM/settings"
  for row in \
    "state $STATE" \
    "finds $FINDS" \
    "play $PLAYER $ROOM/rules {file}" \
    "version echo abc123" \
    "like echo 5 {rule} {thing}" \
    "open $GH $ROOM/opened {title} {body}" \
    "closed $CLOSED $ROOM/closed_mode {ticket}" \
    "never '/home/\\w+'"; do
    if [[ -n $skip && $row == "$skip "* ]]; then continue; fi
    printf '%s\n' "$row" >> "$ROOM/settings"
  done
  if [[ -n $extra ]]; then printf '%s\n' "$extra" >> "$ROOM/settings"; fi
}

setup_room() {
  if [[ -n $ROOM && -d $ROOM ]]; then
    # A read-only room needs its permissions back before it can go.
    if ! chmod -R u+rwX "$ROOM" 2>/dev/null; then :; fi
    rm -rf -- "$ROOM"
  fi
  ROOM="$WORK/room"
  FINDS="$ROOM/finds"
  STATE="$ROOM/state"
  mkdir -p "$FINDS"
  printf '{"lost_focus":1}\n' > "$ROOM/rules"
  printf 'open\n' > "$ROOM/closed_mode"
  write_settings
}

set_rules() { printf '%s\n' "$1" > "$ROOM/rules"; }
ticket_is() { printf '%s\n' "$1" > "$ROOM/closed_mode"; }

make_find() {
  local name=$1 rule=${2:-lost_focus} thing=${3:-Button} program=${4:-gallery}
  local folder="$FINDS/$name"
  mkdir -p "$folder/out/found"
  printf '{"scenario":{}}\n{"rule":"%s"}\n' "$rule" > "$folder/out/found/a-1.jsonl"
  printf '%s %s on %s\nseed 7\nexplore\n' "$program" "$rule" "$thing" > "$folder/FIND"
  printf 'found %s on %s go at step 7: 8 lines after 4 runs, /gone/run-1/found/a-1.jsonl\nexplore: 9 steps\n' "$rule" "$thing" > "$folder/log"
}

run_tool() {
  RC=0
  local command=$1
  shift
  ( cd "$ROOM" && "$TOOL" "$command" "$ROOM/settings" "$@" ) > "$WORK/out" 2> "$WORK/err" || RC=$?
  file_text "$WORK/out"; OUT=$FILE_TEXT
  file_text "$WORK/err"; ERR=$FILE_TEXT
}

cause_keys() {
  local path
  shopt -s nullglob
  for path in "$STATE/causes"/*; do
    if [[ -d $path && -f $path/cause.json ]]; then printf '%s\n' "${path##*/}"; fi
  done
  shopt -u nullglob
}
cause_count() {
  local lines
  lines="$(cause_keys)"
  if [[ -z $lines ]]; then printf '0'; else printf '%s\n' "$lines" | wc -l; fi
}
only_cause_key() { cause_keys | head -n 1; }
cause_value() { jq -r "$2" "$STATE/causes/$1/cause.json"; }
key_with_rule() {
  local key
  while IFS= read -r key; do
    if [[ $(cause_value "$key" '.rule') == "$1" ]]; then printf '%s' "$key"; return 0; fi
  done < <(cause_keys)
}
finds_list() {
  local path
  shopt -s nullglob
  for path in "$FINDS"/*; do printf '%s\n' "${path##*/}"; done | sort
  shopt -u nullglob
}
opened_text() {
  if [[ -f "$ROOM/opened" ]]; then file_text "$ROOM/opened"; OPENED=$FILE_TEXT; else OPENED=""; fi
}

prepared() {
  make_find one
  run_tool prepare
  expect_eq "1" "$RC"
  expect_eq "" "$ERR"
  PREPARED_KEY="$(only_cause_key)"
}

test_a_red_find_becomes_one_prepared_ticket_and_nothing_is_opened() {
  prepared
  local key=$PREPARED_KEY folder="$STATE/causes/$PREPARED_KEY"
  file_text "$folder/title"
  expect_eq $'lost_focus on Button: button: out of sight\n' "$FILE_TEXT"
  file_text "$folder/body.md"
  expect_contains '{"rule":"lost_focus"}' "$FILE_TEXT"
  expect_contains "main abc123" "$FILE_TEXT"
  expect_contains "Done when" "$FILE_TEXT"
  expect_not_contains "/secret" "$FILE_TEXT"
  file_text "$folder/like"
  expect_eq $'5 lost_focus Button\n' "$FILE_TEXT"
  opened_text
  expect_eq "" "$OPENED"
  expect_eq "" "$(finds_list)"
  file_text "$STATE/done"
  expect_eq $'one\n' "$FILE_TEXT"
}

test_the_same_cause_from_another_program_is_no_second_ticket() {
  prepared
  local key=$PREPARED_KEY
  printf 'Better words\n' > "$STATE/causes/$key/title"
  make_find two lost_focus Button till
  run_tool prepare
  expect_contains "0 prepared, 1 known" "$OUT"
  expect_eq "1" "$(cause_value "$key" '.again')"
  run_tool list
  expect_contains "Better words" "$OUT"
  expect_eq "" "$(finds_list)"
}

test_a_run_with_two_faults_brings_only_the_one_of_this_find() {
  set_rules '{"lost_focus":1,"faint":1}'
  make_find one
  printf '{"rule":"faint"}\n' > "$FINDS/one/out/found/b-1.jsonl"
  printf 'found faint on Text go at step 9: 8 lines after 4 runs, /gone/run-1/found/b-1.jsonl\n' >> "$FINDS/one/log"
  run_tool prepare
  expect_contains "1 prepared" "$OUT"
  expect_eq "1" "$(cause_count)"
  local key
  key="$(only_cause_key)"
  expect_eq "lost_focus" "$(cause_value "$key" '.rule')"
}

test_a_find_that_is_green_now_goes_without_a_ticket() {
  set_rules '{}'
  make_find one
  run_tool prepare
  expect_eq "0" "$RC"
  expect_eq "0" "$(cause_count)"
  expect_eq "" "$(finds_list)"
  expect_contains "1 green" "$OUT"
}

test_another_fault_in_the_run_is_no_clear_answer_and_the_find_stays() {
  set_rules '{"other":1,"exit":1}'
  make_find one
  mkdir -p "$STATE/causes/.aaaaaaaaaaaa"
  printf '{"state":"prepared"}\n' > "$STATE/causes/.aaaaaaaaaaaa/cause.json"
  run_tool prepare
  expect_eq "2" "$RC"
  expect_contains "1 unclear" "$OUT"
  expect_contains "0 tickets wait" "$OUT"
  rm -rf -- "$STATE/causes/.aaaaaaaaaaaa"
  expect_eq "0" "$(cause_count)"
  expect_eq "one" "$(finds_list)"
}

test_a_find_that_cannot_be_judged_stays_and_the_others_go_on() {
  make_find bytes; printf '\xff\n' > "$FINDS/bytes/out/found/a-1.jsonl"
  make_find not_json; printf '{"rule":"lost_focus"}\n```\n' > "$FINDS/not_json/out/found/a-1.jsonl"
  make_find empty; printf '' > "$FINDS/empty/out/found/a-1.jsonl"
  printf '' > "$FINDS/empty/FIND"
  make_find zz_good
  ln -s "$FINDS/zz_good" "$FINDS/a_link"
  run_tool prepare
  expect_eq "2" "$RC"
  expect_eq $'a_link\nbytes\nempty\nnot_json' "$(finds_list)"
  expect_contains "1 prepared, 0 known, 0 green, 2 unclear, 1 without a scenario" "$OUT"
}

test_a_find_with_a_clear_and_an_unclear_scenario_stays() {
  make_find one
  printf 'found lost_focus on Button back at step 9: 8 lines after 4 runs, /gone/run-1/found/b-1.jsonl\n' >> "$FINDS/one/log"
  printf '{}\n' > "$FINDS/one/out/found/b-1.jsonl"
  set_rules '{"lost_focus":1,"exit":4}'
  run_tool prepare
  expect_contains "1 prepared, 0 known, 0 green, 1 unclear" "$OUT"
  expect_eq "1" "$(cause_count)"
  if [[ ! -d "$FINDS/one" ]]; then fail "find one did not stay"; fi
}

test_a_thing_with_a_number_has_its_scenario() {
  make_find one lost_focus H2
  printf 'gallery lost_focus on HN\nseed 7\nexplore\n' > "$FINDS/one/FIND"
  run_tool prepare
  expect_contains "1 prepared" "$OUT"
}

test_the_ticket_names_the_other_checks_and_what_they_say_today() {
  make_find one
  write_settings "" $'also \'tools/relations {name}.jsonl\' sh -c \'echo first; echo "$(grep -c lost_focus {file}) of 1 agree"; echo; echo aside >&2; exit 1\'\nalso \'tools/other\' true {file}'
  run_tool prepare
  expect_eq "1" "$RC"
  expect_eq "" "$ERR"
  local key
  key="$(only_cause_key)"
  file_text "$STATE/causes/$key/body.md"
  expect_contains $'- `tools/relations lost_focus_button.jsonl` passes; today: 1 of 1 agree;\n- `tools/other` passes; it passes today;\n- the rule' "$FILE_TEXT"
}

test_a_check_without_an_answer_makes_no_ticket_and_the_find_stays() {
  make_find one
  write_settings "" "also 'tools/relations' sh -c 'echo broken >&2; exit 2'"
  run_tool prepare
  expect_contains "also tools/relations ended with 2: broken" "$ERR"
  expect_eq "2" "$RC"
  expect_eq "0" "$(cause_count)"
  expect_eq "one" "$(finds_list)"
}

test_same_may_lead_on_from_one_cause_to_the_next() {
  set_rules '{"lost_focus":1,"faint":1,"jumps":1}'
  local rule
  for rule in lost_focus faint jumps; do make_find "$rule" "$rule"; done
  run_tool prepare
  local key_lost key_faint key_jumps
  key_lost="$(key_with_rule lost_focus)"
  key_faint="$(key_with_rule faint)"
  key_jumps="$(key_with_rule jumps)"
  run_tool same "$key_faint" "$key_jumps"; expect_eq "0" "$RC"
  run_tool same "$key_jumps" "$key_lost"; expect_eq "0" "$RC"
  run_tool same "$key_lost" "$key_faint"; expect_eq "2" "$RC"
  make_find again faint
  run_tool prepare
  expect_contains "1 known" "$OUT"
  expect_eq "1" "$(cause_value "$key_lost" '.again')"
}

test_a_crash_never_becomes_a_ticket() {
  local folder="$FINDS/crash"
  mkdir -p "$folder"
  printf 'parser heap-buffer-overflow\nseed 1\nparser\n' > "$folder/FIND"
  printf 'SUMMARY: AddressSanitizer: heap-buffer-overflow\n' > "$folder/log"
  run_tool prepare
  expect_contains "1 without a scenario" "$OUT"
  expect_eq "0" "$(cause_count)"
  if [[ ! -d $folder ]]; then fail "crash find did not stay"; fi
}

test_yes_opens_the_ticket_once_and_the_cause_stays_known() {
  prepared
  local key=$PREPARED_KEY
  run_tool yes "$key"
  expect_eq "0" "$RC"
  expect_eq $'https://tickets/7\n' "$OUT"
  opened_text
  if [[ $OPENED != "lost_focus on Button: button: out of sight|Playing"* ]]; then fail "opened ticket has wrong words"; fi
  run_tool yes "$key"; expect_eq "2" "$RC"
  make_find two
  run_tool prepare
  expect_eq "0" "$RC"
  local count
  count="$(grep -o -F '|Playing' "$ROOM/opened" | wc -l)"
  expect_eq "1" "$count"
}

test_a_closed_ticket_and_a_red_find_make_a_new_one_that_names_the_old() {
  prepared
  local key=$PREPARED_KEY
  run_tool yes "$key"
  ticket_is closed
  make_find two
  run_tool prepare
  expect_contains "(was https://tickets/7)" "$OUT"
  expect_eq "prepared" "$(cause_value "$key" '.state')"
  file_text "$STATE/causes/$key/body.md"
  expect_contains "It was here before: https://tickets/7" "$FILE_TEXT"
}

test_no_answer_about_a_ticket_makes_no_second_one() {
  prepared
  local key=$PREPARED_KEY
  run_tool yes "$key"
  ticket_is unknown
  make_find two
  run_tool prepare
  expect_eq "2" "$RC"
  expect_eq "open" "$(cause_value "$key" '.state')"
  if [[ ! -d "$FINDS/two" ]]; then fail "find two did not stay"; fi
}

test_an_opening_that_broke_off_is_not_tried_again() {
  prepared
  local key=$PREPARED_KEY
  : > "$ROOM/opened.fail"
  run_tool yes "$key"
  expect_eq "2" "$RC"
  expect_eq "asking" "$(cause_value "$key" '.state')"
  make_find two
  run_tool prepare
  expect_contains "1 known" "$OUT"
  run_tool yes "$key"; expect_eq "2" "$RC"
}

test_a_text_with_a_forbidden_name_is_not_opened() {
  prepared
  local key=$PREPARED_KEY
  printf 'seen in /HOME/somebody/x\n' >> "$STATE/causes/$key/body.md"
  run_tool yes "$key"
  expect_eq "2" "$RC"
  opened_text; expect_eq "" "$OPENED"
  expect_eq "prepared" "$(cause_value "$key" '.state')"
  expect_contains "/HOME/somebody" "$ERR"
  printf 'clean\n' > "$STATE/causes/$key/body.md"
  printf 'broken in /home/somebody\n' > "$STATE/causes/$key/title"
  run_tool yes "$key"
  expect_eq "2" "$RC"
  opened_text; expect_eq "" "$OPENED"
}

test_no_is_for_good_and_same_follows_the_other_cause() {
  prepared
  local key=$PREPARED_KEY
  set_rules '{"lost_focus":1,"faint":1}'
  make_find two faint Text
  run_tool prepare
  local other
  other="$(cause_keys | grep -v "$key")"
  run_tool same "$key" "$key"; expect_eq "2" "$RC"
  run_tool same "$other" "$key"; expect_eq "0" "$RC"
  run_tool no "$key" "as wanted"; expect_eq "0" "$RC"
  make_find three
  make_find four faint Text
  run_tool prepare
  expect_eq "0" "$RC"
  expect_eq "2" "$(cause_value "$key" '.again')"
  expect_contains "2 known" "$OUT"
}

test_a_missing_or_double_setting_and_a_wrong_name_are_refused() {
  write_settings never
  run_tool list
  expect_contains "need a line never" "$ERR"
  write_settings "" "state x"
  run_tool list
  expect_contains "stands twice" "$ERR"
  write_settings
  prepared
  local key=$PREPARED_KEY
  ln -s "$STATE/causes/$key" "$STATE/beside"
  run_tool yes ../beside
  expect_eq "2" "$RC"
  opened_text; expect_eq "" "$OPENED"
  write_settings "" "never xyz"
  run_tool list; expect_eq "1" "$RC"
  write_settings "" "never '('"
  run_tool list; expect_eq "2" "$RC"
}

test_a_setting_that_may_be_missing_is_still_read_strictly() {
  local extra
  for extra in "also 'words only'" "alse true"; do
    write_settings "" "$extra"
    run_tool list
    expect_eq "2" "$RC"
  done
}

test_only_one_works_at_a_time() {
  prepared
  exec 7>>"$STATE/lock"
  flock -x 7
  run_tool list
  expect_eq "3" "$RC"
  exec 7>&-
}

test_a_torn_cause_json_is_refused() {
  prepared
  local key=$PREPARED_KEY
  printf '{"state": "prepared"' > "$STATE/causes/$key/cause.json"
  run_tool list
  expect_eq "2" "$RC"
  expect_eq "" "$OUT"
  expect_contains "findticket:" "$ERR"
  make_find one
  run_tool prepare
  expect_eq "2" "$RC"
  expect_contains "findticket: one:" "$ERR"
  if [[ ! -d "$FINDS/one" ]]; then fail "find one did not stay"; fi
}

test_two_json_values_in_one_file_are_refused() {
  prepared
  local key=$PREPARED_KEY
  printf '{"state":"prepared"} {"state":"open"}\n' > "$STATE/causes/$key/cause.json"
  run_tool list
  expect_eq "2" "$RC"
  expect_contains "findticket:" "$ERR"
  setup_room
  set_rules '{"lost_focus":1}'
  make_find one
  printf '{"rule":"lost_focus"} {"x":1}\n' > "$FINDS/one/out/found/a-1.jsonl"
  run_tool prepare
  expect_eq "2" "$RC"
  expect_contains "findticket: one:" "$ERR"
  expect_eq "0" "$(cause_count)"
  expect_eq "one" "$(finds_list)"
}

test_a_title_with_quotes_blanks_and_a_line_end_is_kept() {
  prepared
  local key=$PREPARED_KEY
  printf '  He said "hi" and '\''bye'\''  \n' > "$STATE/causes/$key/title"
  run_tool list
  expect_eq "1" "$RC"
  expect_eq "$key He said \"hi\" and 'bye'"$'\n'"1 tickets wait for a yes"$'\n' "$OUT"
  run_tool yes "$key"
  expect_eq "0" "$RC"
  opened_text
  if [[ $OPENED != "He said \"hi\" and 'bye'|Playing"* ]]; then fail "opened title was not kept whole"; fi
}

test_an_empty_finds_folder_makes_nothing() {
  run_tool prepare
  expect_eq "0" "$RC"
  expect_eq "" "$ERR"
  expect_eq $'0 prepared, 0 known, 0 green, 0 unclear, 0 without a scenario\n0 tickets wait for a yes\n' "$OUT"
  if [[ -e "$STATE/done" ]]; then fail "done was written for no find"; fi
  if [[ ! -d "$STATE/causes" ]]; then fail "causes folder was not made"; fi
}

test_a_find_whose_name_begins_with_a_dash_goes() {
  make_find -dash
  run_tool prepare
  expect_eq "1" "$RC"
  expect_contains "1 prepared" "$OUT"
  expect_eq "1" "$(cause_count)"
  if [[ -e "$FINDS/-dash" ]]; then fail "dash find did not go"; fi
  file_text "$STATE/done"
  expect_eq $'-dash\n' "$FILE_TEXT"
}

test_a_read_only_state_folder_is_refused() {
  mkdir -p "$STATE/causes"
  make_find one
  chmod 500 "$STATE"
  run_tool prepare
  expect_eq "2" "$RC"
  expect_contains "findticket:" "$ERR"
  expect_contains "Permission denied" "$ERR"
  if [[ ! -d "$FINDS/one" ]]; then fail "find one did not stay"; fi
  expect_eq "0" "$(cause_count)"
  chmod 700 "$STATE"
}

test_a_cause_that_stands_for_another_with_a_closed_ticket_gets_its_own_new_one() {
  set_rules '{"lost_focus":1,"faint":1}'
  make_find one lost_focus
  make_find two faint Text
  run_tool prepare
  local key_lost key_faint
  key_lost="$(key_with_rule lost_focus)"
  key_faint="$(key_with_rule faint)"
  run_tool yes "$key_faint"; expect_eq "0" "$RC"
  run_tool same "$key_lost" "$key_faint"; expect_eq "0" "$RC"
  ticket_is closed
  make_find again lost_focus
  run_tool prepare
  expect_contains "1 prepared" "$OUT"
  expect_eq "lost_focus prepared https://tickets/7" "$(cause_value "$key_lost" '.rule + " " + .state + " " + .before')"
  expect_eq "faint open" "$(cause_value "$key_faint" '.rule + " " + .state')"
}
test_a_scenario_with_a_nul_byte_makes_no_ticket_and_the_find_stays() {
  set_rules '{"lost_focus":1}'
  make_find one
  printf '{"rule":"lost_focus"}\0\n' > "$FINDS/one/out/found/a-1.jsonl"
  run_tool prepare
  expect_eq "2" "$RC"
  expect_contains "NUL byte" "$ERR"
  expect_eq "one" "$(finds_list)"
  expect_eq "" "$(cause_keys)"
}
test_a_title_is_cut_at_120_characters_and_not_inside_one() {
  set_rules '{"faint":1}'
  local thing
  printf -v thing 'я%.0s' {1..115}
  make_find one faint "$thing"
  run_tool prepare
  expect_contains "1 prepared" "$OUT"
  file_text "$STATE/causes/$(cause_keys)/title"
  expect_eq "faint on ${thing:0:222}" "${FILE_TEXT%$'\n'}"
}

run_case() {
  CURRENT=$1
  CASE_OK=1
  setup_room
  "$1"
  if (( CASE_OK )); then
    PASSED=$((PASSED + 1))
    printf 'ok: %s\n' "$1"
  else
    FAILED=$((FAILED + 1))
  fi
}

run_case test_a_red_find_becomes_one_prepared_ticket_and_nothing_is_opened
run_case test_the_same_cause_from_another_program_is_no_second_ticket
run_case test_a_run_with_two_faults_brings_only_the_one_of_this_find
run_case test_a_find_that_is_green_now_goes_without_a_ticket
run_case test_another_fault_in_the_run_is_no_clear_answer_and_the_find_stays
run_case test_a_find_that_cannot_be_judged_stays_and_the_others_go_on
run_case test_a_find_with_a_clear_and_an_unclear_scenario_stays
run_case test_a_thing_with_a_number_has_its_scenario
run_case test_the_ticket_names_the_other_checks_and_what_they_say_today
run_case test_a_check_without_an_answer_makes_no_ticket_and_the_find_stays
run_case test_same_may_lead_on_from_one_cause_to_the_next
run_case test_a_crash_never_becomes_a_ticket
run_case test_yes_opens_the_ticket_once_and_the_cause_stays_known
run_case test_a_closed_ticket_and_a_red_find_make_a_new_one_that_names_the_old
run_case test_no_answer_about_a_ticket_makes_no_second_one
run_case test_an_opening_that_broke_off_is_not_tried_again
run_case test_a_text_with_a_forbidden_name_is_not_opened
run_case test_no_is_for_good_and_same_follows_the_other_cause
run_case test_a_missing_or_double_setting_and_a_wrong_name_are_refused
run_case test_a_setting_that_may_be_missing_is_still_read_strictly
run_case test_only_one_works_at_a_time
run_case test_a_torn_cause_json_is_refused
run_case test_two_json_values_in_one_file_are_refused
run_case test_a_title_with_quotes_blanks_and_a_line_end_is_kept
run_case test_an_empty_finds_folder_makes_nothing
run_case test_a_find_whose_name_begins_with_a_dash_goes
run_case test_a_read_only_state_folder_is_refused
run_case test_a_cause_that_stands_for_another_with_a_closed_ticket_gets_its_own_new_one
run_case test_a_scenario_with_a_nul_byte_makes_no_ticket_and_the_find_stays
run_case test_a_title_is_cut_at_120_characters_and_not_inside_one

printf 'test_findticket: %d passed, %d failed\n' "$PASSED" "$FAILED"
if (( FAILED > 0 )); then exit 1; fi
