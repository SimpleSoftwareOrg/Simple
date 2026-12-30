#!/usr/bin/env bash
# run.sh [CASE]...: the tests of gatetrial.sh on made-up gates, every case or the named ones; `run.sh --list` prints their names.
# Prints `ok CASE` or `FAIL CASE: why`. Exit 0: all are ok. It builds nothing and needs no network, only bash, git, jq and awk.
set -uo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
if [ "${1:-}" = --list ]; then sed -n 's/^case_\([a-z_]*\)() .*/\1/p' "$0"; exit 0; fi
top=$(mktemp -d "${TMPDIR:-/tmp}/gatetrial.XXXXXX")
trap 'rm -rf "$top"' EXIT
source "$here/standins.sh"
make_product
make_gate

trial() { # trial NAME WANTED-CODE WORD...: runs it in the product; its tables are in $top/NAME
  local name=$1 wanted=$2 code=0
  shift 2
  (cd "$top/product" && "$here/../gatetrial.sh" --work "$top/$name" --gate "$top/gate" --base "$base" --modes release "$@") \
    > "$top/said" 2> "$top/told" || code=$?
  [ "$code" = "$wanted" ] || { why="exit $code, not $wanted: $(tail -n 2 "$top/told")"; return 1; }
}
row() { grep -qxF -- "$(printf "$2")" "$top/$1" || { why="$1 has no line: $2"; return 1; }; }
same() { diff "$here/expected/$2" "$top/$1/$2" > "$top/diff" || { why="$2: $(head -n 4 "$top/diff")"; return 1; }; }

case_the_table_of_three_small_gates() {
  trial small 0 "$old" "$debt" "$new" lib/ds/due && same small table.tsv &&
    same small new-keys.tsv && same small tests.tsv && same small versions.tsv
}
case_a_check_that_did_not_run_is_named() {
  trial silent 1 "$old" "$debt" "$silent" lib && row silent/table.tsv 'structure\tall\t3\tdid not run\t-' &&
    trial crashed 1 "$old" "$debt" "$crashed" lib && row crashed/table.tsv 'buckfiles\tall\t1\tdid not run\t-'
}
case_a_missing_output_is_not_empty() {
  trial small 0 "$old" "$debt" "$new" lib/ds/due || return 1
  cp -r "$top/small" "$top/holes" || return 1
  rm "$top/holes/out/after/buckfiles.json" "$top/holes/out/after/tests-release.listing" "$top/holes/out/before/random.verdicts"
  ! "$here/../compare.sh" "$top/holes" 1 release > /dev/null || { why="exit 0"; return 1; }
  row holes/table.tsv 'buckfiles\tall\t1\tdid not run\t-' && row holes/table.tsv 'tests-release\tall\t0\tdid not run\t-' &&
    row holes/table.tsv 'random\tall\tdid not run\t0\t-'
}
case_a_check_that_did_not_exist_is_not_a_failure() {
  trial none 0 "$old" "$old" "$new" lib && row none/table.tsv 'structure\tall\tdid not exist\t3\t1' &&
    row none/table.tsv 'structure\tlost-result\tdid not exist\t1\t1'
}
case_a_cut_result_file_is_no_answer() {
  trial cut 1 "$old" "$debt" "$cut" lib && row cut/tests.tsv 'tests-release\tsimple//lib/ds/due:due_at_test_results\t*\tno such test\tno answer' &&
    row cut/table.tsv 'tests-release\tall\t0\t1\t1' && row cut/table.tsv 'tests-release\tno-answer\t0\t1\t1'
}
case_no_answer_on_both_sides_is_named() {
  local fuzz=root//lib/ds/due:due_fuzz
  trial both 1 "$cut" "$debt" "$cut" lib && row both/table.tsv 'tests-release\tall\t1\t1\t0' &&
    row both/table.tsv 'tests-release\tno-answer\t1\t1\t0' &&
    row both/tests.tsv 'tests-release\tsimple//lib/ds/due:due_at_test_results\t*\tno answer\tno answer' || return 1
  trial fuzz 0 "$old" "$debt" "$new" lib || return 1
  { printf "$fuzz\t%s\tfail no verdict\n" 1 2; printf 'root//lib/ds/due:far_fuzz\t1\tpass\n'; } | tee "$top/fuzz/out/before/random.verdicts" > "$top/fuzz/out/after/random.verdicts"
  ! "$here/../compare.sh" "$top/fuzz" 1 release > /dev/null || { why="exit 0"; return 1; }
  row fuzz/table.tsv 'random\tall\t1\t1\t0' && row fuzz/table.tsv 'random\tno-answer\t1\t1\t0' &&
    row fuzz/tests.tsv "random\t$fuzz\t*\tno answer\tno answer"
}
case_a_fuzz_target_that_was_not_built_is_named() {
  local far='random\troot//lib/ds/due:far_fuzz'
  trial after 1 "$old" "$debt" "$unbuilt" lib && row after/table.tsv 'random\tall\t0\t1\t1' && row after/table.tsv 'random\tno-answer\t0\t1\t1' &&
    row after/tests.tsv "$far\t*\tno such test\tno answer" && row after/tests.tsv "$far\tseed 1\tpass\tno answer" || return 1
  trial sides 1 "$unbuilt" "$debt" "$unbuilt" lib && row sides/table.tsv 'random\tall\t1\t1\t0' &&
    row sides/tests.tsv "$far\t*\tno answer\tno answer"
}
case_five_column_fuzz_verdicts_keep_kinds_apart() {
  local due=root//lib/ds/due:due_fuzz far=root//lib/ds/due:far_fuzz
  trial small 0 "$old" "$debt" "$new" lib/ds/due || return 1
  cp -r "$top/small" "$top/five" || return 1
  printf '%s\t1\tpass\tordinary\t15000\n%s\t1\tpass\tlong\t2000\n%s\t1\tpass\tordinary\t15000\n%s\t1\tpass\tlong\t2000\n' \
    "$due" "$due" "$far" "$far" > "$top/five/out/before/random.verdicts"
  printf '%s\t1\tpass\tordinary\t15000\n%s\t1\tfail rc=77\tlong\t2000\n%s\t1\tpass\tordinary\t15000\n%s\t1\tfail rc=0 (missing runner proof: no runner Done count)\tlong\t2000\n' \
    "$due" "$due" "$far" "$far" > "$top/five/out/after/random.verdicts"
  "$here/../compare.sh" "$top/five" 1 release > /dev/null || { why="five-column verdicts failed"; return 1; }
  row five/table.tsv 'random\tall\t0\t2\t2' &&
    row five/table.tsv 'random\tfailed\t0\t2\t2' &&
    row five/tests.tsv "random\t$due\tlong seed 1\tpass\tfail" &&
    row five/tests.tsv "random\t$far\tlong seed 1\tpass\tfail" || return 1
  # 3-column before with 5-column after matches ordinary seed 1 and adds long seed 1 without collision
  cp -r "$top/small" "$top/mixed" || return 1
  printf '%s\t1\tpass\tordinary\t15000\n%s\t1\tfail rc=77\tlong\t2000\n%s\t1\tpass\tordinary\t15000\n%s\t1\tpass\tlong\t2000\n' \
    "$due" "$due" "$far" "$far" > "$top/mixed/out/after/random.verdicts"
  "$here/../compare.sh" "$top/mixed" 1 release > /dev/null || { why="3-vs-5-column verdicts failed"; return 1; }
  row mixed/table.tsv 'random\tall\t0\t1\t1' &&
    row mixed/tests.tsv "random\t$due\tlong seed 1\tno such test\tfail" &&
    row mixed/tests.tsv "random\t$far\tlong seed 1\tno such test\tpass" || return 1
  # Invalid 4-column, bad kind, bad tries, and duplicate (target, kind, seed) all mark random as did not run
  spoiled four-cols random 0 'printf "%s\t1\tpass\tordinary\n%s\t1\tpass\tordinary\n" root//lib/ds/due:due_fuzz root//lib/ds/due:far_fuzz > random.verdicts' &&
    spoiled bad-kind random 0 'printf "%s\t1\tpass\textra\t10\n%s\t1\tpass\tordinary\t15000\n" root//lib/ds/due:due_fuzz root//lib/ds/due:far_fuzz > random.verdicts' &&
    spoiled bad-tries random 0 'printf "%s\t1\tpass\tlong\t0\n%s\t1\tpass\tordinary\t15000\n" root//lib/ds/due:due_fuzz root//lib/ds/due:far_fuzz > random.verdicts' &&
    spoiled dup-kind random 0 'printf "%s\t1\tpass\tordinary\t15000\n%s\t1\tpass\tordinary\t15000\n%s\t1\tpass\tordinary\t15000\n" root//lib/ds/due:due_fuzz root//lib/ds/due:due_fuzz root//lib/ds/due:far_fuzz > random.verdicts'
}
case_a_program_that_does_not_build_is_named() {
  local all='tests-release\t*\t*\tbuild ended with'
  trial program 0 "$old" "$debt" "$program" lib && row program/table.tsv 'tests-release\tall\t0\t0\t0' &&
    row program/tests.tsv "$all 0\\tbuild ended with 3" && row program/out/after/tests-release.err 'Failed to build simple//lib/ds/due:due_program' || return 1
  trial programs 0 "$program" "$debt" "$program" lib && row programs/tests.tsv "$all 3\\tbuild ended with 3" || return 1
  : > "$top/program/out/after/tests-release.listing"
  ! "$here/../compare.sh" "$top/program" 1 release > /dev/null || { why="exit 0"; return 1; }
  row program/table.tsv 'tests-release\tall\t0\tdid not run\t-' && row program/tests.tsv "$all 0\\tbuild ended with 3"
}
spoiled() { # spoiled NAME CHECK BEFORE COMMAND: a copy of the finished DIR small; after COMMAND in its out/after, CHECK did not run there
  local code=0
  cp -r "$top/small" "$top/$1" && (cd "$top/$1/out/after" && eval "$4") || { why="$1: not spoiled"; return 1; }
  "$here/../compare.sh" "$top/$1" 1 release > /dev/null || code=$?
  [ "$code" = 1 ] || { why="$1: exit $code"; return 1; }
  row "$1/table.tsv" "$2\\tall\\t$3\\tdid not run\\t-"
}
case_an_output_that_contradicts_itself_did_not_run() {
  trial small 0 "$old" "$debt" "$new" lib/ds/due || return 1
  spoiled stopped-early structure 3 ': > structure.log; echo 2 > structure.code' &&
    spoiled findings-code-zero structure 3 'echo 0 > structure.code' &&
    spoiled more-than-listed structure 3 'sed -i "s/2 findings, 1 beyond/2 findings, 2 beyond/" structure.log' &&
    spoiled other-form structure 3 'echo "a line of another form" >> structure.log' &&
    spoiled report-code-two buckfiles 1 'echo 2 > buckfiles.code' &&
    spoiled fail-code-zero buckfiles 1 'echo 0 > buckfiles.code' &&
    spoiled pass-code-one suppressions 0 'echo 1 > suppressions.code' &&
    spoiled pass-with-an-error buckfiles 1 'sed -i s/FAIL/PASS/ buckfiles.json; echo 0 > buckfiles.code' &&
    spoiled fail-without-one suppressions 0 'sed -i s/PASS/FAIL/ suppressions.json; echo 1 > suppressions.code' &&
    spoiled path-is-a-list buckfiles 1 'sed -i "s/\"path\":\"[^\"]*\"/\"path\":[1]/" buckfiles.json' &&
    spoiled tests-stopped tests-release 0 'rm tests-release.code' &&
    spoiled verdict-cut random 0 'echo root//lib/ds/due >> random.verdicts' &&
    spoiled names-stopped random 0 'echo 1 > fuzz-names.code'
}
case_a_second_call_runs_nothing_again() {
  trial again 0 "$old" "$debt" "$new" lib && rm -f "$top/runs" && cp "$top/again/table.tsv" "$top/first" || return 1
  trial again 0 "$old" "$debt" "$new" lib && cmp -s "$top/first" "$top/again/table.tsv" && [ ! -e "$top/runs" ] || { why="${why:-it ran again}"; return 1; }
  trial again 2 "$old" "$debt" "$silent" lib
}
case_a_step_that_was_stopped_runs_again() {
  trial stopped 0 "$old" "$debt" "$new" lib && cp "$top/stopped/table.tsv" "$top/stopped-first" || return 1
  rm "$top/stopped/out/after/buckfiles.code" && echo x > "$top/stopped/out/after/buckfiles.json" || return 1
  trial stopped 0 "$old" "$debt" "$new" lib && cmp -s "$top/stopped-first" "$top/stopped/table.tsv" || { why="${why:-table changed}"; return 1; }
}
case_the_product_stays_as_it_was() {
  trial stays 0 "$old" "$debt" "$new" lib || return 1
  why='the product was changed'
  [ -z "$(git -C "$top/product" status --porcelain)" ] && [ "$(git -C "$top/product" worktree list | wc -l)" = 1 ]
}
case_wrong_calls() {
  trial wrong 2 "$old" "$debt" && trial wrong 2 "$old" "$debt" main && trial wrong 2 "$old" "$debt" "$new" lib/none &&
    trial wrong 2 --fast "$old" "$debt" "$new" && trial product 2 "$old" "$debt" "$new" lib
}

failed=0
[ $# -gt 0 ] || mapfile -t names < <("$0" --list)
for name in "${@:-${names[@]}}"; do
  why=''
  if "case_$name"; then echo "ok $name"; else echo "FAIL $name: $why"; failed=1; fi
done
exit "$failed"
