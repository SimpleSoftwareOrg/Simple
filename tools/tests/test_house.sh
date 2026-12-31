#!/usr/bin/env bash
# Tests of tools/house.sh, and of what tools/debtcheck.sh makes of the folders in tools/evscopes.toml and of the packages of tools/.
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)/debt_test_lib.sh"

THING_BUCK="${DEBT_BUCK//scratch/thing}"
THING_HEADER="${DEBT_HEADER//SCRATCH/THING}"
THING_HEADER="${THING_HEADER//LIB_THING/TOOLS_THING}"
THING_HEADER="${THING_HEADER//scratch/thing}"
THING_SOURCE="${DEBT_SOURCE//scratch/thing}"
THING_SOURCE="${THING_SOURCE//lib/tools}"

house() { # house WORD...: runs the script in the tree of the case
  debt_rc=0
  debt_out="$(cd "$DEBT_ROOT" && bash "$HOUSE_SCRIPT" "$@" 2>&1)" || debt_rc=$?
}

ends() { [ "$debt_rc" = "$1" ] || debt_fail "expected rc=$1, got $debt_rc: $debt_out"; }

says() { [ "$debt_out" = "$1" ] || debt_fail "expected '$1', got '$debt_out'"; }

new_tree() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "tools/evscopes.toml" "$1"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$DEBT_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"
  debt_write "$DEBT_ROOT" "lib/fmt/words/words.c" $'int words_none(void);\n'
  debt_write "$DEBT_ROOT" "lib/fmt/euro/euro.c" $'int euro_none(void);\n'
  debt_write "$DEBT_ROOT" "lib/pages/page.js" $'\n'
}

LISTS=$'# why\n[other]\nrows = [{ name = "a" },\n        "b"]\n\n[limits]\nchecked = [\n    "lib/scratch",\n    "lib/fmt/euro",\n    "lib/pages",\n]\nexempt = ["lib/fmt",\n          "gate"]\n\n[[last]]\nname = "x"\n'
EXEMPT=$'house_rules_exempt = ["lib/fmt", "gate"]'

test_the_longer_path_decides_and_folders_below_a_package_count() {
  new_tree "$LISTS"
  debt_commit_base
  house policy lib/scratch
  ends 0; says $'[global]\nhouse_rules = ["lib/scratch"]\n'"$EXEMPT"
  house policy lib
  ends 0; says $'[global]\nhouse_rules = ["lib/fmt/euro", "lib/scratch"]\n'"$EXEMPT"
  house policy lib/fmt/euro/below lib/fmt lib/scratch
  ends 0; says $'[global]\nhouse_rules = ["lib/fmt/euro", "lib/scratch"]\n'"$EXEMPT"
}

test_no_policy_for_what_is_exempt_unknown_or_without_c() {
  new_tree "$LISTS"
  debt_write "$DEBT_ROOT" lib/pages/alone/alone.h $'extern int alone;\n'
  debt_commit_base
  house policy lib/fmt/words lib/pages/alone lib/scratchy other
  ends 0; says ""
}

test_lists_that_are_not_whole_are_refused() {
  local text
  for text in "" $'[limits]\nchecked = ["lib"]\n' $'[limits]\nchecked = ["lib"\n' "$LISTS$LISTS" "${LISTS/\"gate\"/\"lib/scratch\"}" "${LISTS/lib\/pages/lib\/..}" \
    "${LISTS/lib\/pages/lib\/pages\/}" "${LISTS/exempt/spared}" "${LISTS/\"gate\"]/\"gate\"] more}" "${LISTS/\"lib\/pages\",/lib\/pages,}"; do
    new_tree "$text"
    debt_commit_base
    house policy lib
    ends 2; debt_assert_contains "house: tools/evscopes.toml:"
    house check base
    ends 2
    debt_clean_repo
  done
}

test_a_new_c_file_in_no_list_is_found_and_an_old_one_is_not() {
  new_tree "$LISTS"
  debt_write "$DEBT_ROOT" "lib/old/old.c" $'int old_none(void);\n'
  debt_commit_base
  house check base
  ends 0; says "house: 5 C files, 0 findings"
  debt_write "$DEBT_ROOT" "lib/new/new.h" $'int new_none(void);\n'
  debt_write "$DEBT_ROOT" "lib/scratch/below/more.c" $'int more_none(void);\n'
  debt_write "$DEBT_ROOT" "lib/new/new.txt" $'\n'
  house check base
  ends 1; debt_assert_contains "file-without-limits-scope lib/new/new.h: "
  debt_assert_contains "house: 7 C files, 1 findings"
}

GUARD=$'#ifndef ALONE_H\n#define ALONE_H\n#include "lib/scratch/scratch.h"\n'

test_the_headers_of_a_package_without_sources_are_read_here() {
  new_tree "$LISTS"
  debt_write "$DEBT_ROOT" lib/pages/alone/BUCK $'c_library(name = "alone", headers = ["alone.h"])\n'
  debt_write "$DEBT_ROOT" lib/fmt/alone/BUCK $'c_library(name = "alone", headers = ["alone.h"])\n'
  debt_write "$DEBT_ROOT" lib/fmt/alone/alone.h $'// exempt\n#define ALONE 1\n'
  debt_write "$DEBT_ROOT" lib/scratch/scratch.h "$DEBT_HEADER"$'// the gate reads this one\n'
  debt_commit_base
  debt_write "$DEBT_ROOT" lib/pages/alone/alone.h "$GUARD"$'static const char *const alone = "// no \\" /* comment";\nstatic const char mark = \'"\'; \n#endif\n'
  house check base
  ends 0
  local text
  for text in '// planted' 'extern int one; /* planted' 'extern const char *one; // "planted"' "static const char mark = '\"'; // planted"; do
    debt_write "$DEBT_ROOT" lib/pages/alone/alone.h "$GUARD$text"$'\n#endif\n'
    house check base
    ends 1; debt_assert_contains "comment lib/pages/alone/alone.h:4: "
  done
  for text in '#define PLANTED 3' ' # define ALONE_H' '#if 1' '#undef ALONE_H' '#ifndef OTHER' '#pragma pack(1)'; do
    debt_write "$DEBT_ROOT" lib/pages/alone/alone.h "$GUARD$text"$'\n#endif\n'
    house check base
    ends 1; debt_assert_contains "macro-in-source lib/pages/alone/alone.h:4: "
  done
  debt_write "$DEBT_ROOT" lib/pages/alone/alone.h $'#ifndef ALONE_H\n#define ALONE_H 1\n#endif\n'
  house check base
  ends 1; debt_assert_contains "macro-in-source lib/pages/alone/alone.h:2: "
}

test_a_typedef_without_a_tag_is_found_in_every_folder() {
  new_tree "$LISTS"
  debt_commit_base
  local text
  for text in 'typedef struct {' 'typedef union{' $'  typedef const struct\n{' 'typedef struct __attribute__((packed)) { int one; } thing;' \
    'typedef struct /* why */ {' $'typedef\nstruct {' 'int one; typedef struct {' 'typedef struct __attribute__((aligned(8))) {' 'typedef struct [[gnu::packed]] {'; do
    debt_write "$DEBT_ROOT" "lib/fmt/words/words.c" $'int words_none(void);\n'"$text"$'\n'
    house check base
    ends 1; debt_assert_contains "untagged lib/fmt/words/words.c:2: "
  done
  for text in 'typedef unsigned char digest[32];' 'typedef struct words row[2][COUNT] ;' $'typedef unsigned char\n    digest[32];' 'typedef int row[sizeof(int)];'; do
    debt_write "$DEBT_ROOT" "lib/fmt/words/words.c" "$text"$'\n'
    house check base
    ends 1; debt_assert_contains "array-typedef lib/fmt/words/words.c:1: "
  done
  for text in 'typedef struct words {' 'typedef enum {' 'typedef void (*words_fn)(int rows[2]);' 'typedef struct words { int rows[2]; } words;' 'struct {' \
    $'typedef struct\nwords {' '// typedef struct {' $'/* typedef\nstruct { */' 'const char *text = "typedef struct {";' 'struct one { int typedefs[2]; };'; do
    debt_write "$DEBT_ROOT" "lib/fmt/words/words.c" "$text"$'\n'
    house check base
    ends 0
  done
}

test_the_test_macros_stand_below_tests_only() {
  new_tree "$LISTS"
  debt_commit_base
  debt_write "$DEBT_ROOT" "lib/fmt/words/tests/words_test.c" $'#include "ctest/ctest.h"\n'
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" $'#include "ctest/perf.h"\n'
  house check base
  ends 0
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" $'\n#include "ctest/ctest.h"\n'
  house check base
  ends 1; debt_assert_contains "ctest-outside-tests lib/scratch/scratch.c:2: only a file below tests/ is a test"
}

suite_of() { # suite_of LINES: a list of tests with so many lines
  local at
  printf 'CTEST_SUITE("words",\n'
  for ((at = 2; at < $1; at += 1)); do printf '    {"test_%s", t_one(1)},\n' "$at"; done
  printf '    {"last", t_one})\n'
}

test_a_list_of_tests_has_at_most_30_lines_in_a_checked_folder() {
  new_tree "$LISTS"
  debt_commit_base
  debt_write "$DEBT_ROOT" "lib/scratch/tests/scratch_test.c" "$(suite_of 30)"$'\n'
  debt_write "$DEBT_ROOT" "lib/fmt/words/tests/words_test.c" "$(suite_of 31)"$'\n'
  house check base
  ends 0
  debt_write "$DEBT_ROOT" "lib/scratch/tests/scratch_test.c" $'\n'"$(suite_of 31)"$'\n'
  house check base
  ends 1; debt_assert_contains "suite-length lib/scratch/tests/scratch_test.c:2: 31 lines, limit 30"
}

test_wrong_words_are_refused() {
  new_tree "$LISTS"
  debt_commit_base
  house check; ends 2
  house check base more; ends 2
  house check no-such-revision; ends 2
  house policy; ends 2
  house other lib; ends 2
}

test_only_c_and_buck_files_touch_a_package_of_tools() {
  debt_new_repo
  debt_scopes tools/thing lib
  debt_write "$DEBT_ROOT" "tools/thing/BUCK" "$THING_BUCK"
  debt_write "$DEBT_ROOT" "tools/tests/fixtures/one/BUCK" "$THING_BUCK"
  debt_commit_base
  debt_write "$DEBT_ROOT" "tools/thing/README.md" $'\n'
  debt_write "$DEBT_ROOT" "tools/thing/run.sh" $'\n'
  debt_write "$DEBT_ROOT" "tools/tests/fixtures/one/one.c" $'\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_write "$DEBT_ROOT" "tools/thing/thing.h" $'\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$debt_rc" = 2 ] && [ "$(debt_touched)" = tools/thing ] || debt_fail "rc=$debt_rc: $debt_out"
}

report_of() { # report_of LINE...: a tool that answers with these findings, and with their counts
  local line
  debt_new_repo
  debt_scopes tools/thing lib
  debt_write "$DEBT_ROOT" "tools/thing/BUCK" "$THING_BUCK"
  debt_commit_base
  debt_write "$DEBT_ROOT" "tools/thing/thing.c" "$THING_SOURCE"
  debt_setup_standin
  : > "$DEBT_SCRATCH/baseline.tsv"
  { printf '%s\n' "$@"
    for line in $(printf '%s\n' "$@" | cut -f1 | sort -u); do debt_count "$line" "$(printf '%s\n' "$@" | grep -c "^$line")"; echo; done; } > "$DEBT_SCRATCH/report"
  debt_write "$DEBT_SCRATCH" "gate/tools/debt.sh" $'#!/usr/bin/env bash\nwhile [ $# -gt 0 ]; do [ "$1" != --work ] || mkdir -p "$2"; shift; done\ncat "'"$DEBT_SCRATCH"$'/report"\nexit 1\n'
  debt_run_standin "$DEBT_ROOT" base
}

test_a_package_of_tools_is_held_to_the_limits_alone() {
  report_of $'magic-literal\t//tools/thing:thing\ttools/thing/thing.c:3\tthing_total\t{}' \
    $'function-length\t//tools/thing:kit\ttools/thing/tests/kit.c:3\tkit_all\t{"limit":20} value=30'
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_not_contains "magic-literal"
  local line
  for line in $'function-length\t//tools/thing:kit\ttools/thing/tests/kit.c:3\tkit_all\t{"limit":20} value=31' \
    $'function-length\t//tools/thing:thing\ttools/thing/thing.c:3\tthing_total\t{"limit":20} value=21' \
    $'nesting-depth\t//tools/thing:kit\ttools/thing/tests/kit.c:3\tkit_all\t{"limit":3} value=4' \
    $'comment\t//tools/thing:thing\ttools/thing/thing.c:3\t//\t{}' \
    $'policy-module-without-facts\ttools/thing\t:\t\t{}'; do
    debt_clean_repo
    report_of "$line" $'magic-literal\t//tools/thing:thing\ttools/thing/thing.c:3\tthing_total\t{}'
    [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc for '$line': $debt_out"
    debt_assert_contains $'remaining\t'"$line"
    debt_assert_contains " 1 remaining"
  done
}

judged() { # judged HEADER SOURCE: tools/thing with this change, judged by the gate and the compiler
  debt_new_repo
  debt_scopes tools/thing lib
  debt_write "$DEBT_ROOT" "tools/thing/BUCK" "$THING_BUCK"
  debt_write "$DEBT_ROOT" "tools/thing/thing.h" "$THING_HEADER"
  debt_write "$DEBT_ROOT" "tools/thing/thing.c" "$THING_SOURCE"
  debt_commit_base
  : > "$DEBT_SCRATCH/baseline.tsv"
  debt_write "$DEBT_ROOT" "tools/thing/thing.h" "$1"
  debt_write "$DEBT_ROOT" "tools/thing/thing.c" "$2"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
}

test_a_clean_package_and_what_is_not_asked_of_tools_pass() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  judged "$THING_HEADER"$'\n' "${THING_SOURCE/state->total/state->total + 41u}"
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
}

test_each_rule_of_the_house_is_red() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  judged "${THING_HEADER/struct thing_state \{/typedef struct \{$'\n'    uint32_t left;$'\n'\} thing_left;$'\n'$'\n'struct thing_state \{$'\n'    \/\/ how many}" \
    $'#define THING_ONE 1u\n'"${THING_SOURCE/    return state->total;/    uint32_t up = THING_ONE;$'\n'    return state->total + up;}"
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  local rule
  for rule in comment macro-in-source short-name typedef-without-tag; do debt_assert_regex "^remaining	$rule	//tools/thing:thing	tools/thing/thing\.[ch]:"; done
  debt_assert_contains " 4 remaining"
}

trap debt_clean_repo EXIT
CASES=(
  test_the_longer_path_decides_and_folders_below_a_package_count
  test_no_policy_for_what_is_exempt_unknown_or_without_c
  test_lists_that_are_not_whole_are_refused
  test_a_new_c_file_in_no_list_is_found_and_an_old_one_is_not
  test_the_headers_of_a_package_without_sources_are_read_here
  test_a_typedef_without_a_tag_is_found_in_every_folder
  test_the_test_macros_stand_below_tests_only
  test_a_list_of_tests_has_at_most_30_lines_in_a_checked_folder
  test_wrong_words_are_refused
  test_only_c_and_buck_files_touch_a_package_of_tools
  test_a_package_of_tools_is_held_to_the_limits_alone
  test_a_clean_package_and_what_is_not_asked_of_tools_pass
  test_each_rule_of_the_house_is_red
)

passed=0
skipped=0
failed=0
for current_case in "${CASES[@]}"; do
  debt_clean_repo
  rc=0
  ( trap debt_clean_repo EXIT; "$current_case" ) || rc=$?
  if [ "$rc" = 0 ]; then
    echo "ok $current_case"
    passed=$((passed + 1))
  elif [ "$rc" = 77 ]; then
    echo "skip $current_case (no toolchain)"
    skipped=$((skipped + 1))
  else
    failed=$((failed + 1))
  fi
done
if [ "$skipped" -gt 0 ]; then
  echo "test_house: $passed passed, $skipped skipped, $failed failed"
else
  echo "test_house: $passed passed, $failed failed"
fi
[ "$failed" -eq 0 ]
