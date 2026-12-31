#!/usr/bin/env bash
# Tests of tools/debtcheck.sh: old-finding lists only shrink, removed lines are judged, new lists need a new gate pin.
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)/debt_test_lib.sh"

LINE=$'1\t12\tfunction-length\t//lib/scratch:scratch\tlib/scratch/scratch.c\tscratch_total\t{}\n'
OTHER=$'2\t0\tplain-integer-type\t//lib/other:other\tlib/other/other.h\tother\t{}\n'
TWICE=$'1\t0\tduplicate-definition\t\t\tkit\t{"locations":["lib/other/other.c","lib/scratch/scratch.c"]}\n'

lists_setup() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"
  debt_write "$DEBT_ROOT" "lib/other/BUCK" ""
  debt_write "$DEBT_ROOT" "README" ""
  debt_write "$DEBT_ROOT" "tools/debt/baseline.tsv" "${LINE}${OTHER}${TWICE}"
  debt_commit_base
  debt_setup_standin
  lists_report "" 0
}

lists_report() {
  local text="$1" code="$2"
  debt_write "$DEBT_SCRATCH" "report" "$text"
  debt_write "$DEBT_SCRATCH" "gate/tools/debt.sh" $'cat "'"$DEBT_SCRATCH"$'/report"\nexit '"$code"$'\n'
  chmod 755 "$DEBT_SCRATCH/gate/tools/debt.sh"
}

lists_pin() {
  local digit="$1"
  local sha
  sha="$(printf "${digit}%.0s" $(seq 1 40))"
  debt_git "$DEBT_ROOT" checkout -q -b change
  debt_git "$DEBT_ROOT" update-index --add --cacheinfo "160000,$sha,gate"
  debt_git "$DEBT_ROOT" commit -q -m pin
}

lists_check() {
  local spec name content
  for spec in "$@"; do
    name="${spec%%=*}"
    content="${spec#*=}"
    debt_write "$DEBT_ROOT" "tools/debt/$name.tsv" "$content"
  done
  debt_run_check "$DEBT_ROOT" \
    "RIGOR_GATE_DIR=$DEBT_SCRATCH/gate" \
    "RIGOR_CLANG=$DEBT_SCRATCH/clang" \
    "RIGOR_SYSROOT=$DEBT_SCRATCH" \
    -- base
}

test_a_number_that_is_not_whole_is_no_result() {
  lists_setup
  local line
  for line in \
    "${LINE/1	12	/1	1.2e+01	}" \
    "${LINE/1	12	/one	12	}" \
    $'\n'"${LINE/1	12	/1	1.2e+01	}" \
    "${LINE}"$'\n'
  do
    lists_check "baseline=${line}${OTHER}${TWICE}"
    [ "$debt_rc" = 2 ] || debt_fail "expected rc=2, got $debt_rc: $debt_out"
    debt_assert_contains "no whole number"
  done
}

test_a_large_value_reaches_the_tool_as_it_is_written() {
  lists_setup
  local large="${LINE/1	12	/1	14695981039346656037	}"
  debt_write "$DEBT_ROOT" "tools/debt/baseline.tsv" "${large}${OTHER}${TWICE}"
  debt_git "$DEBT_ROOT" commit -q -am large
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'\n'
  debt_write "$DEBT_SCRATCH" "gate/tools/debt.sh" $'while [ "$1" != --baseline ]; do shift; done\ncp "$2" "'"$DEBT_SCRATCH"$'/given"\n'
  chmod 755 "$DEBT_SCRATCH/gate/tools/debt.sh"
  lists_check
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  grep -qxF "${large%$'\n'}" "$DEBT_SCRATCH/given" || debt_fail "large value lost"
}

test_the_same_lists_judge_nothing() {
  lists_setup
  lists_check "baseline=${OTHER}${TWICE}${LINE}"
  [ "$debt_rc" = 0 ] && [ -z "$(debt_touched)" ] || debt_fail "rc=$debt_rc out=$debt_out"
}

test_a_line_more_and_a_higher_number_fail() {
  lists_setup
  local whole="${LINE}${OTHER}${TWICE}"
  local more
  for more in \
    "${whole}${LINE/scratch_total/scratch_new}" \
    "${whole/1	12/2	12}" \
    "${whole/1	12/1	13}"
  do
    lists_check "baseline=$more"
    [ "$debt_rc" = 1 ] || debt_fail "expected rc=1, got $debt_rc: $debt_out"
    debt_assert_contains "the lists only shrink"
  done
}

test_the_packages_of_a_line_that_went_or_fell_are_judged() {
  lists_setup
  lists_check "baseline=${LINE}${TWICE}"
  [ "$debt_rc" = 0 ] && [ "$(debt_touched)" = "lib/other" ] || debt_fail "case 1: rc=$debt_rc touched='$(debt_touched)'"
  lists_check "baseline=${OTHER}${TWICE}"
  [ "$debt_rc" = 0 ] && [ "$(debt_touched)" = "lib/scratch" ] || debt_fail "case 2: rc=$debt_rc touched='$(debt_touched)'"
  lists_check "baseline=${LINE}${OTHER}"
  [ "$debt_rc" = 0 ] && [ "$(debt_touched)" = "lib/other lib/scratch" ] || debt_fail "case 3: rc=$debt_rc touched='$(debt_touched)'"
  lists_check "baseline=${LINE}${OTHER/2	0/1	0}${TWICE}"
  [ "$debt_rc" = 0 ] && [ "$(debt_touched)" = "lib/other" ] || debt_fail "case 4: rc=$debt_rc touched='$(debt_touched)'"
}

test_a_line_that_went_while_its_finding_is_there_fails() {
  lists_setup
  lists_report $'function-length\t//lib/scratch:scratch\tlib/scratch/scratch.c:3\tscratch_total\t{} value=12\n'"$(debt_count function-length 1)"$'\n' 1
  lists_check "baseline=${OTHER}${TWICE}"
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "1 remaining"
}

test_a_line_that_went_gets_no_credit_from_the_base() {
  lists_setup
  local finding=$'kept-stack-address\t//lib/scratch:scratch\tlib/scratch/scratch.c:3\tscratch_total\t{"callee":"keep","path":["scratch_total"]}\n'
  local line=$'1\t0\t'"${finding/:3	/	}"
  lists_report "${finding}$(debt_count kept-stack-address 1)"$'\n' 1
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'\n'
  lists_check
  [ "$debt_rc" = 0 ] || debt_fail "before listed: rc=$debt_rc: $debt_out"
  debt_assert_contains "the same in the same packages of base"
  debt_write "$DEBT_ROOT" "tools/debt/baseline.tsv" "${LINE}${OTHER}${TWICE}${line}"
  debt_git "$DEBT_ROOT" commit -q -am listed
  lists_check "baseline=${LINE}${OTHER}${TWICE}"
  [ "$debt_rc" = 1 ] || debt_fail "after removed: rc=$debt_rc: $debt_out"
  debt_assert_contains $'\nremaining\tkept-stack-address\t'
}

test_a_new_list_needs_a_new_pin_of_the_gate() {
  lists_setup
  lists_check "newer=${LINE/function-length/kept}"
  [ "$debt_rc" = 1 ] || debt_fail "without pin: rc=$debt_rc: $debt_out"
  debt_assert_contains "only with a new pin of the gate"
  lists_pin 1
  lists_check "newer=${LINE/function-length/kept}"
  [ "$debt_rc" = 0 ] || debt_fail "with pin: rc=$debt_rc: $debt_out"
  debt_assert_not_contains $'raised\t'
}

test_what_a_new_list_holds_with_more_is_printed() {
  lists_setup
  lists_pin 1
  lists_check "baseline=${OTHER}${TWICE}" "newer=${LINE/1	12/1	14}"
  [ "$debt_rc" = 0 ] && [ "$(debt_touched)" = "lib/scratch" ] || debt_fail "rc=$debt_rc touched='$(debt_touched)'"
  debt_assert_regex 'raised	1	14	function-length	.*was 1 12'
}

test_every_list_covers_and_one_line_covers_every_target() {
  lists_setup
  lists_pin 1
  local f1=$'missing\t//lib/scratch:more\tlib/scratch/scratch.h:4\tscratch_total\t{}\n'
  local f2=$'missing\t//lib/scratch:again\tlib/scratch/scratch.h:4\tscratch_total\t{}\n'
  lists_report "${f1}${f2}$(debt_count missing 2)"$'\n' 1
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'\n'
  lists_check $'newer=1\t0\tmissing\t//lib/scratch:scratch\tlib/scratch/scratch.h\tscratch_total\t{}\n'
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "2 finding(s) beyond the baseline credited as old debt, 0 remaining"
}

test_a_declaration_without_a_definition_is_left_out_and_one_of_another_type_is_not() {
  lists_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'\n'
  local spec why code
  for spec in "undefined:0" "type:1"; do
    why="${spec%:*}"
    code="${spec#*:}"
    local finding
    finding="$(printf 'declaration-type-mismatch\t//lib/scratch:scratch\tlib/scratch/scratch.h:4\tscratch_total\t{"why":"%s"}\n' "$why")"
    lists_report "${finding}"$'\n'"$(debt_count declaration-type-mismatch 1)"$'\n' 1
    lists_check
    [ "$debt_rc" = "$code" ] || debt_fail "why=$why: rc=$debt_rc want=$code"
  done
}

test_the_length_and_the_names_of_a_generated_file_are_left_out() {
  lists_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'\n'
  local spec folder code
  for spec in "buck-out/v2/gen/simple/gen/lib/scratch:0" "lib/scratch:1"; do
    folder="${spec%:*}"
    code="${spec#*:}"
    local finding
    finding="$(printf 'file-length\t//lib/scratch:scratch\t%s/scratch_text.c:501\t\t{} value=900\n' "$folder")"
    lists_report "${finding}"$'\n'"$(debt_count file-length 1)"$'\n' 1
    lists_check
    [ "$debt_rc" = "$code" ] || debt_fail "folder=$folder: rc=$debt_rc want=$code"
  done
}

trap debt_clean_repo EXIT
CASES=(
  test_a_number_that_is_not_whole_is_no_result
  test_a_large_value_reaches_the_tool_as_it_is_written
  test_the_same_lists_judge_nothing
  test_a_line_more_and_a_higher_number_fail
  test_the_packages_of_a_line_that_went_or_fell_are_judged
  test_a_line_that_went_while_its_finding_is_there_fails
  test_a_line_that_went_gets_no_credit_from_the_base
  test_a_new_list_needs_a_new_pin_of_the_gate
  test_what_a_new_list_holds_with_more_is_printed
  test_every_list_covers_and_one_line_covers_every_target
  test_a_declaration_without_a_definition_is_left_out_and_one_of_another_type_is_not
  test_the_length_and_the_names_of_a_generated_file_are_left_out
)

passed=0
failed=0
for current_case in "${CASES[@]}"; do
  debt_clean_repo
  if ( trap debt_clean_repo EXIT; "$current_case" ); then
    echo "ok $current_case"
    passed=$((passed + 1))
  else
    failed=$((failed + 1))
  fi
done
echo "test_debtlists: $passed passed, $failed failed"
[ "$failed" -eq 0 ]
