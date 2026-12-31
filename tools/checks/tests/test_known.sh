#!/usr/bin/env bash
# Tests of tools/checks/known.sh: every case of the old test suite plus added fault cases.
# No clock reads, no waits, no Python. Ends with: test_known: N passed, 0 failed
set -uo pipefail
export LC_ALL=C

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
KNOWN="$HERE/../known.sh"
TABLE=$'check\tcaught by\n'
PROOF="$(printf '%s' "$TABLE" | sha256sum)"
PROOF="${PROOF%% *}"

PASSED=0
FAILED=0
SCRATCH="$(mktemp -d "${TMPDIR:-/tmp}/test-known.XXXXXX")"
trap 'rm -rf -- "$SCRATCH"' EXIT

FAKE_BIN="$SCRATCH/bin"
mkdir -p "$FAKE_BIN"
FAKE_DATE="$FAKE_BIN/date"
FAKE_DAY="2026-12-26"
set_day() {
  FAKE_DAY="$1"
  printf '#!/usr/bin/env bash\nprintf "%%s\\n" "%s"\n' "$FAKE_DAY" > "$FAKE_DATE"
  chmod +x "$FAKE_DATE"
}
set_day "2026-12-26"

NOGIT_BIN="$SCRATCH/nogit"
mkdir -p "$NOGIT_BIN"
for tool in bash env awk mawk gawk find sort xargs sha256sum sed cut cat mkdir mktemp rm dirname pwd tr date; do
  path="$(command -v "$tool" 2>/dev/null || true)"
  [ -n "$path" ] && ln -sf "$path" "$NOGIT_BIN/$tool"
done

OUT="" ERR="" RC=0 ROOT=""
CASE_DIR=""

write_file() {
  local path="$ROOT/$1"
  mkdir -p "$(dirname "$path")"
  printf '%s' "$2" > "$path"
}

write_known() {
  write_file "tools/checks/known.tsv" "# name"$'\n'"$1"$'\n'
}

BASE_LINES="$(printf '%s\n%s\n%s\n%s' \
  $'check:structure\tgate\tnone\talways\t-\tFunctions stay short.' \
  $'check:evlock-lint\thouse\told_logs\talways\t-\tCatalogs can be locked.' \
  $'*:*\ttest\tnone\talways\t-\tOne module.' \
  $'*:*_lock_test\tlock\told_logs\talways\t-\tEvents are locked.')"

CORNERS_BASE=$'# number\tpath\n1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n4\ttools/checks\there\n'
WAVE5_BASE='run_check tool "$tools/evlock.py" lint'$'\n'

new_tree() {
  CASE_DIR="$(mktemp -d "$SCRATCH/case.XXXXXX")"
  ROOT="$CASE_DIR/tree"
  mkdir -p "$ROOT"
  set_day "2026-12-26"
  write_file "gate/gate/order.txt" $'structure\nclone\n'
  write_file "gate/ctest/BUCK" $'c_test(name = "gate_own_test")\n'
  write_file "lib/ds/alpha/BUCK" $'c_test(name = "order_test", srcs = [])\nc_fuzz(name = "alpha_fuzz")\nc_library(name = "alpha")\n'
  write_file "systems/shop/list/BUCK" $'c_test(\n    name = "list_lock_test",\n)\n'
  write_file "tools/evlock.py" ""
  write_file "tools/wave5-check.sh" "$WAVE5_BASE"
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\n'
  write_file "tools/checks/corners.tsv" "$CORNERS_BASE"
  write_file "tools/checks/gone.tsv" $'# how many\tday\n'
  write_known "$BASE_LINES"
  write_file "tools/checks/proofs/$PROOF.tsv" "$TABLE"
}

run_known() {
  RC=0
  PATH="$FAKE_BIN:$PATH" bash "$KNOWN" --root "$ROOT" "$@" > "$CASE_DIR/out" 2> "$CASE_DIR/err" || RC=$?
  OUT="$(cat "$CASE_DIR/out")"
  ERR="$(cat "$CASE_DIR/err")"
}

run_known_raw() {
  local prog="$1" path_val="$2"; shift 2
  RC=0
  PATH="$path_val" bash "$prog" "$@" > "$CASE_DIR/out" 2> "$CASE_DIR/err" || RC=$?
  OUT="$(cat "$CASE_DIR/out")"
  ERR="$(cat "$CASE_DIR/err")"
}

git_in() {
  local day="2026-12-26T00:00:00Z"
  GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 \
    GIT_AUTHOR_NAME=fixture GIT_AUTHOR_EMAIL=fixture@example.invalid \
    GIT_COMMITTER_NAME=fixture GIT_COMMITTER_EMAIL=fixture@example.invalid \
    GIT_AUTHOR_DATE="$day" GIT_COMMITTER_DATE="$day" \
    git -C "$ROOT" "$@"
}

git_commit() {
  git_in add tools lib systems >/dev/null
  git_in commit -q -m "$1" >/dev/null
  local rev
  rev="$(git_in rev-parse HEAD)"
  printf '%s' "${rev:0:16}"
}

assert_eq() {
  local got="$1" want="$2" msg="${3:-mismatch}"
  if [ "$got" != "$want" ]; then
    printf '  %s\n  got:  <%s>\n  want: <%s>\n' "$msg" "$got" "$want" >&2
    return 1
  fi
}

assert_contains() {
  local got="$1" needle="$2" msg="${3:-missing substring}"
  case "$got" in
    *"$needle"*) return 0 ;;
    *) printf '  %s\n  got:    <%s>\n  needle: <%s>\n' "$msg" "$got" "$needle" >&2; return 1 ;;
  esac
}

assert_green() {
  local count="${1:-4}"
  run_known check
  assert_eq "$RC" "0" "expected exit 0" || return 1
  assert_eq "$OUT" "known.sh: $count lines, 3 tests, 2 checks of the gate: good" "green line" || return 1
  assert_eq "$ERR" "" "expected empty stderr" || return 1
}

assert_red() {
  local want="$1"
  run_known check
  assert_eq "$RC" "1" "expected exit 1" || return 1
  assert_eq "$OUT" "$want" "red output" || return 1
}

assert_exit2() {
  local needle="$1"
  assert_eq "$RC" "2" "expected exit 2" || return 1
  assert_eq "$OUT" "" "expected empty stdout on exit 2" || return 1
  local lines
  lines="$(wc -l < "$CASE_DIR/err")"
  assert_eq "$lines" "1" "expected one stderr line" || return 1
  case "$ERR" in
    "known.sh: "*) ;;
    *) printf '  stderr missing prefix: <%s>\n' "$ERR" >&2; return 1 ;;
  esac
  assert_contains "$ERR" "$needle" "stderr text" || return 1
}

run_case() {
  local name="$1" code=0
  new_tree
  # not in a condition: there bash takes no notice of set -e, and a case that failed in its middle would pass
  (set -e; "$name")
  code=$?
  if [ "$code" -eq 0 ]; then
    PASSED=$((PASSED + 1))
  else
    FAILED=$((FAILED + 1))
    printf 'FAIL: %s\n' "$name" >&2
  fi
}

# --- KnownTest (13 cases) ---
test_a_good_tree_is_green() { assert_green 4; }

test_a_line_that_names_nothing_is_red() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:gone_test"$'\t'"test"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"Nothing."$'\n'"*:*_border_test"$'\t'"border"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"Nothing."$'\n'"check:struct"$'\t'"gate"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"Nothing."$'\n'"check:evborders"$'\t'"house"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"Nothing."
  assert_red "$(printf '%s\n%s\n%s\n%s' \
    "tools/checks/known.tsv:6: 'lib/ds/alpha:gone_test' names nothing that exists" \
    "tools/checks/known.tsv:7: '*:*_border_test' names nothing that exists" \
    "tools/checks/known.tsv:8: 'check:struct' names nothing that exists" \
    "tools/checks/known.tsv:9: 'check:evborders' names nothing that exists")"
}

test_a_house_rule_must_be_called() {
  write_file "tools/wave5-check.sh" $'run_check tool "$tools/other.py" lint\n# "$tools/evlock.py" lint\n'
  assert_red "tools/checks/known.tsv:3: 'check:evlock-lint' names nothing that exists"
  write_file "tools/wave5-check.sh" "$WAVE5_BASE"
  rm -f "$ROOT/tools/evlock.py"
  assert_red "tools/checks/known.tsv:3: 'check:evlock-lint' names nothing that exists"
}

test_a_house_rule_is_called_with_its_word() {
  write_known "$BASE_LINES"$'\n'"check:evlock-lnt"$'\t'"house"$'\t'"old_logs"$'\t'"always"$'\t'"-"$'\t'"A word that nobody calls."
  assert_red "tools/checks/known.tsv:6: 'check:evlock-lnt' names nothing that exists"
}

test_unknown_words_are_red() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:order_test"$'\t'"test"$'\t'"safety"$'\t'"sometimes"$'\t'"-"$'\t'" "
  assert_red "$(printf '%s\n%s\n%s' \
    "tools/checks/known.tsv:6: unknown group 'safety'" \
    "tools/checks/known.tsv:6: unknown state 'sometimes'" \
    "tools/checks/known.tsv:6: says not what it guards")"
}

test_an_unknown_kind_is_red() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:order_test"$'\t'"tset"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"The order."
  assert_red "tools/checks/known.tsv:6: unknown kind 'tset'"
}

test_a_name_must_fit_its_kind() {
  write_known "$BASE_LINES"$'\n'"check:clone"$'\t'"test"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"A copy."
  assert_red "$(printf '%s\n%s' \
    "tools/checks/known.tsv:6: the name does not fit the kind 'test'" \
    "tools/checks/known.tsv:6: 'check:clone' names nothing that exists")"
}

test_a_line_with_five_columns_or_twice_is_red() {
  write_known "$BASE_LINES"$'\n'$'*:*\ttest\tnone\talways\t-\tOne module.'$'\n'$'check:clone\tgate\tnone\talways\tA copy.'
  assert_red "$(printf '%s\n%s' \
    "tools/checks/known.tsv:7: 5 columns, 6 are needed" \
    "tools/checks/known.tsv:6: this name has a line already")"
}

test_removed_needs_a_proof_and_one_name() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:order_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"-"$'\t'"The order."
  assert_red "tools/checks/known.tsv:6: 'removed' without the SHA-256 of a proof"
  write_known "$BASE_LINES"$'\n'"*:*_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  assert_red "tools/checks/known.tsv:6: 'removed' needs one exact name, no pattern"
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:order_test"$'\t'"test"$'\t'"none"$'\t'"always"$'\t'"$PROOF"$'\t'"The order."
  assert_red "tools/checks/known.tsv:6: a proof belongs only to 'removed'"
}

test_a_removed_check_may_be_gone() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:old_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  assert_green 5
}

test_the_table_of_a_proof_lies_beside() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:old_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  write_file "tools/checks/proofs/$PROOF.tsv" "${TABLE}one line more"$'\n'
  assert_red "tools/checks/known.tsv:6: the file of its proof has another SHA-256"
  rm -f "$ROOT/tools/checks/proofs/$PROOF.tsv"
  assert_red "tools/checks/known.tsv:6: its proof is not there: tools/checks/proofs/$PROOF.tsv"
}

test_a_name_has_at_most_160_bytes() {
  local a147 a148 e146
  a147="$(printf 'a%.0s' $(seq 1 147))"
  a148="a$a147"
  e146="$(printf '\303\251')$(printf 'a%.0s' $(seq 1 146))"
  write_file "lib/ds/alpha/BUCK" "c_test(name = \"$a147\")"$'\n'"c_fuzz(name = \"alpha_fuzz\")"$'\n'
  assert_green 4
  write_file "lib/ds/alpha/BUCK" "c_test(name = \"$a148\")"$'\n'"c_fuzz(name = \"alpha_fuzz\")"$'\n'
  assert_red "'lib/ds/alpha:$a148': 161 bytes, at most 160 are allowed"
  write_file "lib/ds/alpha/BUCK" "c_test(name = \"$e146\")"$'\n'"c_fuzz(name = \"alpha_fuzz\")"$'\n'
  assert_red "'lib/ds/alpha:$e146': 161 bytes, at most 160 are allowed"
}

test_the_number_0_is_red() {
  local zbin="$CASE_DIR/zbin" real_sha
  real_sha="$(command -v sha256sum)"
  mkdir -p "$zbin"
  cat > "$zbin/sha256sum" << SH
#!/usr/bin/env bash
for f in "\$@"; do
  if [ "\$(cat "\$f" 2>/dev/null)" = "simple:check:clone" ]; then
    printf '0000000000000000000000000000000000000000000000000000000000000000  %s\n' "\$f"
  else
    "$real_sha" -- "\$f"
  fi
done
SH
  chmod +x "$zbin/sha256sum"
  RC=0
  PATH="$zbin:$FAKE_BIN:$PATH" bash "$KNOWN" --root "$ROOT" check > "$CASE_DIR/out" 2> "$CASE_DIR/err" || RC=$?
  assert_eq "$RC" "1" "exit 1"
  assert_eq "$(cat "$CASE_DIR/out")" "'check:clone': its number is 0, and that means no check" "zero number"
}

# --- StageTest (5 cases) ---
test_the_stages_follow_each_other() {
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\nrepair\t2027-01-25\nadd\t2027-01-25\nswitch\t2027-02-01\n'
  assert_green 4
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\nadd\t2027-02-01\n'
  assert_red "tools/checks/stage.tsv:2: 'repair' must stand here"
}

test_a_fifth_stage_is_red() {
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\nrepair\t2027-01-25\nadd\t2027-01-25\nswitch\t2027-02-01\nlater\tx\n'
  assert_red "tools/checks/stage.tsv: one to four stages are needed, not 5"
}

test_recording_lasts_thirty_days() {
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\nrepair\t2027-01-24\n'
  assert_red "tools/checks/stage.tsv:2: 'repair' began too early"
}

test_a_day_goes_never_back() {
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\nrepair\t2027-02-01\nadd\t2027-01-31\n'
  assert_red "tools/checks/stage.tsv:3: 'add' began too early"
}

test_a_stage_needs_a_real_day() {
  for text in $'record\n' $'record\t2026-02-30\n' $'record\t26.12.2026\n' $'record\t20261226\n'; do
    write_file "tools/checks/stage.tsv" "$text"
    assert_red "tools/checks/stage.tsv:1: a stage and the day it began (YYYY-MM-DD) are needed"
  done
  write_file "tools/checks/stage.tsv" $'# nothing\n'
  assert_red "tools/checks/stage.tsv: one to four stages are needed, not 0"
}

# --- CornersTest (10 cases) ---
test_a_folder_without_a_number_is_red() {
  write_file "lib/fmt/beta/README.md" ""
  assert_red "tools/checks/corners.tsv: 'lib/fmt' has no number"
}

test_folders_that_are_not_ours_need_no_number() {
  for name in buck-out/v2/a cache/x/a .git/objects/a tools/__pycache__/a gate/docs/a; do
    write_file "$name" ""
  done
  assert_green 4
}

test_a_folder_that_is_gone_keeps_its_line() {
  local rows=$'1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n4\ttools/checks\there\n5\tlib/old\t'
  write_file "tools/checks/corners.tsv" "${rows}gone"$'\n'
  assert_green 4
  write_file "tools/checks/corners.tsv" "${rows}here"$'\n'
  assert_red "tools/checks/corners.tsv:5: 'lib/old' is not there"
  write_file "lib/old/README.md" ""
  write_file "tools/checks/corners.tsv" "${rows}gone"$'\n'
  assert_red "tools/checks/corners.tsv:5: 'lib/old' is there again"
}

test_a_corner_is_here_or_gone() {
  write_file "tools/checks/corners.tsv" "${CORNERS_BASE}"$'5\tlib/old\twent\n'
  assert_red "tools/checks/corners.tsv:6: number 5, a path, and 'here' or 'gone' are needed"
}

test_a_corner_has_a_path_of_two_parts() {
  for p in lib "" lib/ds/checkrule lib/ds/ /lib lib//ds lib/.. ./lib; do
    write_file "tools/checks/corners.tsv" "${CORNERS_BASE}5"$'\t'"$p"$'\t'"gone"$'\n'
    assert_red "tools/checks/corners.tsv:6: '$p' is no path of two parts"
  done
}

test_numbers_have_no_gap() {
  write_file "tools/checks/corners.tsv" $'1\t.\there\n2\tlib/ds\there\n4\tsystems/shop\there\n'
  assert_red "$(printf '%s\n%s\n%s' \
    "tools/checks/corners.tsv:3: number 3, a path, and 'here' or 'gone' are needed" \
    "tools/checks/corners.tsv: 'systems/shop' has no number" \
    "tools/checks/corners.tsv: 'tools/checks' has no number")"
}

test_number_1_is_the_whole_tree() {
  local w="number 1 is '.', the whole tree, and no other number has this path"
  write_file "tools/checks/corners.tsv" $'1\tlib/ds\there\n2\tsystems/shop\there\n3\ttools/checks\there\n'
  assert_red "$(printf '%s\n%s\n%s' \
    "tools/checks/corners.tsv:1: $w" \
    "tools/checks/corners.tsv: '.' has no number" \
    "tools/checks/corners.tsv: 'lib/ds' has no number")"
  write_file "tools/checks/corners.tsv" "${CORNERS_BASE}"$'5\t.\there\n'
  assert_red "tools/checks/corners.tsv:6: $w"
}

test_a_path_has_one_number() {
  write_file "tools/checks/corners.tsv" "${CORNERS_BASE}"$'5\tlib/ds\there\n'
  assert_red "tools/checks/corners.tsv:6: 'lib/ds' has a number already"
}

test_a_number_never_changes_its_path() {
  local bef="$CASE_DIR/before.tsv"
  printf '1\t.\there\n2\tsystems/shop\there\n3\tlib/ds\there\n4\ttools/checks\there\n5\tlib/old\there\n' > "$bef"
  run_known check --before "$bef"
  assert_eq "$RC" "1" "exit 1"
  assert_eq "$OUT" "$(printf '%s\n%s\n%s' \
    "tools/checks/corners.tsv: number 2 was 'systems/shop' before" \
    "tools/checks/corners.tsv: number 3 was 'lib/ds' before" \
    "tools/checks/corners.tsv: number 5 was 'lib/old' before")" "changed paths"
  printf '1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n' > "$bef"
  run_known check --before "$bef"
  assert_eq "$RC" "0" "prefix before is ok"
}

test_two_hundred_corners_are_enough() {
  local rows="$CORNERS_BASE" n
  for n in $(seq 5 200); do rows="${rows}${n}"$'\t'"old/part${n}"$'\t'"gone"$'\n'; done
  write_file "tools/checks/corners.tsv" "$rows"
  assert_green 4
  write_file "tools/checks/corners.tsv" "${rows}201"$'\t'"old/part201"$'\t'"gone"$'\n'
  assert_red "tools/checks/corners.tsv: 201 corners, at most 200 are allowed"
}

# --- GoneTest (8 cases) ---
GONE_WRONG="tools/checks/gone.tsv:1: a whole number above 0 and the day it was written (YYYY-MM-DD) are needed"
GONE_NOTE="tools/checks/gone.tsv:1: a note: this line is older than 14 days and counts no more, take it out"

test_gone_an_empty_file_is_green() {
  for text in "" $'\n' $'# nothing\n'; do
    write_file "tools/checks/gone.tsv" "$text"
    assert_green 4
  done
}

test_gone_a_line_is_green() {
  for num in 300 1 999999999; do
    write_file "tools/checks/gone.tsv" "${num}"$'\t'"2026-12-26"$'\n'
    assert_green 4
  done
}

test_gone_two_lines_are_red() {
  write_file "tools/checks/gone.tsv" $'300\t2026-12-26\n20\t2026-12-27\n'
  assert_red "tools/checks/gone.tsv: at most one line is allowed, not 2"
  write_file "tools/checks/gone.tsv" $'300\t2026-12-26\n0\tnope\n'
  assert_red "tools/checks/gone.tsv: at most one line is allowed, not 2"
}

test_gone_a_number_of_0_is_red() {
  for num in 0 -1 +5 05 1.5 x "" " 5" 1000000000; do
    write_file "tools/checks/gone.tsv" "${num}"$'\t'"2026-12-26"$'\n'
    assert_red "$GONE_WRONG"
  done
}

test_gone_a_day_that_does_not_exist_is_red() {
  for text in $'300\t2026-02-30\n' $'300\t26.12.2026\n' $'300\t20261226\n' $'300\n' $'300\t2026-12-26\tmore\n'; do
    write_file "tools/checks/gone.tsv" "$text"
    assert_red "$GONE_WRONG"
  done
}

test_gone_an_old_line_is_a_note_and_not_red() {
  write_file "tools/checks/gone.tsv" $'300\t2026-12-26\n'
  set_day "2027-01-09"
  assert_green 4
  set_day "2027-01-10"
  run_known check
  assert_eq "$RC" "0" "exit 0 on old note"
  assert_eq "$OUT" "$(printf '%s\n%s' "$GONE_NOTE" "known.sh: 4 lines, 3 tests, 2 checks of the gate: good")" "note + good"
}

test_gone_a_day_ahead_is_green() {
  write_file "tools/checks/gone.tsv" $'300\t2027-06-01\n'
  assert_green 4
}

test_gone_without_the_file_there_is_no_answer() {
  rm -f "$ROOT/tools/checks/gone.tsv"
  run_known check
  assert_exit2 "gone.tsv: cannot be read"
}

# --- ListTest (15 cases) ---
test_an_unknown_check_is_protected() {
  write_file "rows.txt" $'checkrows 1\ncheck\tcheck:fresh\tx\ncheck\tlib/ds/alpha:order_test\tx\ncheck\tcheck:fresh\ty\nquestion\tz\n'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$RC" "0" "exit 0"
  assert_eq "$OUT" $'f0fc9012441f8c31\tcheck:fresh\tunknown' "unknown row"
}

test_a_check_row_without_a_name_is_refused() {
  write_file "rows.txt" $'check\t\tx\n'
  run_known rows "$ROOT/rows.txt"
  assert_exit2 "rows.txt:1: a check without a name"
}

test_the_list_has_a_fixed_order_and_every_commit() {
  git_in init -q -b main
  local first second removed
  first="$(git_commit first)"
  removed="lib/ds/alpha:order_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  write_known "$BASE_LINES"$'\n'"$removed"
  write_file "tools/checks/stage.tsv" $'record\t2026-12-26\nrepair\t2027-01-25\n'
  second="$(git_commit second)"
  write_known "$BASE_LINES"$'\n'"$removed"$'\n'$'check:clone\tgate\tmemory\ttrial\t-\tA copy.'
  run_known list
  assert_eq "$RC" "0" "exit 0"
  local want
  want="$(printf '%s\n' \
    "stage	repair	2027-01-25	$second" \
    "corner	1	.	here" \
    "corner	2	lib/ds	here" \
    "corner	3	systems/shop	here" \
    "corner	4	tools/checks	here" \
    "check	ebc8a6b45eb15a0a	lib/ds/alpha:alpha_fuzz	none	test	always	-	$first	-" \
    "check	2176125d3541d32a	check:evlock-lint	old_logs	house	always	-	$first	-" \
    "check	44c54cce5a29d03b	check:structure	none	gate	always	-	$first	-" \
    "check	2a5dfacbae9edf72	check:clone	memory	gate	trial	-	-	-" \
    "check	293bca6e022138b2	systems/shop/list:list_lock_test	old_logs	lock	always	-	$first	-" \
    "check	f7f0a6de496ee1d0	lib/ds/alpha:order_test	none	test	removed	$PROOF	$second	-")"
  assert_eq "$OUT" "$want" "fixed order list"
}

test_the_list_takes_each_version_from_the_file() {
  git_in init -q -b main
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:old_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  git_commit first >/dev/null
  local pad="cccccccccccccccccccccccccccccccccccccccccccccccc"
  local vtext=""
  vtext="${vtext}check:clone"$'\t'"0000000000000001${pad}"$'\n'
  vtext="${vtext}check:evlock-lint"$'\t'"0000000000000002${pad}"$'\n'
  vtext="${vtext}check:structure"$'\t'"0000000000000003${pad}"$'\n'
  vtext="${vtext}lib/ds/alpha:alpha_fuzz"$'\t'"0000000000000004${pad}"$'\n'
  vtext="${vtext}lib/ds/alpha:order_test"$'\t'"0000000000000005${pad}"$'\n'
  vtext="${vtext}systems/shop/list:list_lock_test"$'\t'"0000000000000006${pad}"$'\n'
  write_file "versions.txt" "$vtext"
  run_known list --versions "$ROOT/versions.txt"
  assert_eq "$RC" "0" "exit 0"
  local got_pairs want_pairs
  got_pairs="$(printf '%s\n' "$OUT" | awk -F'\t' '$1=="check" { print $3 "=" $9 }' | sort)"
  want_pairs="$(printf '%s\n' \
    "check:clone=0000000000000001" \
    "check:evlock-lint=0000000000000002" \
    "check:structure=0000000000000003" \
    "lib/ds/alpha:alpha_fuzz=0000000000000004" \
    "lib/ds/alpha:old_test=-" \
    "lib/ds/alpha:order_test=0000000000000005" \
    "systems/shop/list:list_lock_test=0000000000000006")"
  assert_eq "$got_pairs" "$want_pairs" "versions mapped"
  write_file "versions.txt" "$(printf '%s\n' "$vtext" | sed '1d')"
  run_known list --versions "$ROOT/versions.txt"
  assert_exit2 "no version of 'check:clone'"
  write_file "versions.txt" "${vtext}${vtext}"
  run_known list --versions "$ROOT/versions.txt"
  assert_exit2 "versions.txt:7: a name and the 64 digits"
  write_file "versions.txt" "${vtext}"$'lib/ds/alpha:old_test\tcccc\n'
  run_known list --versions "$ROOT/versions.txt"
  assert_exit2 "versions.txt:7: a name and the 64 digits"
}

test_a_wrong_table_gives_no_list() {
  git_in init -q -b main
  write_file "tools/checks/stage.tsv" $'record\n'
  git_commit first >/dev/null
  run_known list
  assert_exit2 "stage.tsv:1: a stage and the day"
}

test_a_line_that_came_by_a_merge_names_the_merge() {
  git_in init -q -b main
  git_commit first >/dev/null
  git_in checkout -q -b side
  write_known "$BASE_LINES"$'\n'$'check:clone\tgate\tnone\talways\t-\tA copy.'
  git_commit side >/dev/null
  git_in checkout -q main
  git_in merge -q --no-ff -m merge side >/dev/null
  local merge
  merge="$(git_in rev-parse HEAD)"
  merge="${merge:0:16}"
  run_known list
  assert_eq "$RC" "0" "exit 0"
  local got
  got="$(printf '%s\n' "$OUT" | awk -F'\t' '$3=="check:clone" { print $8 }')"
  assert_eq "$got" "$merge" "merge commit"
}

test_a_shallow_copy_has_no_list() {
  git_in init -q -b main
  git_commit first >/dev/null
  write_file "tools/evlock.py" "x"
  git_commit second >/dev/null
  git_in rev-parse HEAD > "$ROOT/.git/shallow"
  run_known list
  assert_exit2 "no whole history"
}

test_one_protected_line_is_enough() {
  local line=$'systems/shop/list:list_lock_test\ttest\tnone\talways\t-\tNo word about a group.'
  write_known $'systems/shop/list:list_lock_test*\trandom\tnone\talways\t-\tA pattern.\n'"${line}"$'\n'"${BASE_LINES}"
  git_in init -q -b main
  git_commit first >/dev/null
  run_known list
  assert_eq "$RC" "0" "exit 0"
  local got
  got="$(printf '%s\n' "$OUT" | awk -F'\t' '$3=="systems/shop/list:list_lock_test" { print $4 "\t" $5 }')"
  assert_eq "$got" $'old_logs\ttest' "exact speaker, protected group"
}

test_the_number_is_the_one_of_the_answers() {
  write_file "rows.txt" $'check\tlib/ds/checkrule:rule_test\tx\n'
  write_known $'check:structure\tgate\tnone\talways\t-\tFunctions stay short.'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$OUT" $'1b64c2597f61a408\tlib/ds/checkrule:rule_test\tunknown' "nameno rule_test"
  write_file "rows.txt" $'check\tcheck:structure\tx\n'
  write_known $'check:clone\tgate\tnone\talways\t-\tClone.'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$OUT" $'44c54cce5a29d03b\tcheck:structure\tunknown' "nameno structure"
}

test_a_target_pattern_covers_no_rule() {
  write_file "rows.txt" $'check\tcheck:fresh\tx\ncheck\tlib/ds/alpha:order_testx\tx\ncheck\tlib/ds:rule_test\tx\n'
  write_known $'check:structure\tgate\tnone\talways\t-\tFunctions stay short.\nlib/d.:*\ttest\tnone\talways\t-\tLiteral dot.\nlib/ds/alpha:*\ttest\tnone\talways\t-\tAlpha.'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$OUT" "$(printf '%s\n%s' \
    $'f0fc9012441f8c31\tcheck:fresh\tunknown' \
    $'7c2ec753ee4d5322\tlib/ds:rule_test\tunknown')" "pattern covers"
  write_file "rows.txt" $'check\tcheck:fresh\tx\n'
  write_known "$BASE_LINES"$'\n'$'*:fresh\ttest\tnone\talways\t-\tTarget pattern.'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$OUT" $'f0fc9012441f8c31\tcheck:fresh\tunknown' "target pattern covers no check:"
}

test_gone_line_is_printed_with_its_commit() {
  git_in init -q -b main
  git_commit first >/dev/null
  write_file "tools/checks/gone.tsv" $'# how many\tday\n300\t2026-12-26\n'
  local second
  second="$(git_commit second)"
  run_known list
  assert_eq "$RC" "0" "exit 0"
  assert_eq "$(printf '%s\n' "$OUT" | wc -l)" "12" "12 lines"
  assert_eq "$(printf '%s\n' "$OUT" | sed -n '6p')" "gone	300	2026-12-26	$second" "gone line"
}

test_without_a_gone_line_the_list_is_the_same() {
  git_in init -q -b main
  git_commit first >/dev/null
  run_known list
  local before="$OUT"
  write_file "tools/checks/gone.tsv" $'# how many\tday\n300\t2026-12-26\n'
  git_commit second >/dev/null
  write_file "tools/checks/gone.tsv" $'# how many\tday\n'
  git_commit third >/dev/null
  run_known list
  assert_eq "$OUT" "$before" "same list after removal"
}

test_a_gone_line_not_committed_has_no_commit() {
  git_in init -q -b main
  git_commit first >/dev/null
  write_file "tools/checks/gone.tsv" $'# how many\tday\n300\t2026-12-26\n'
  run_known list
  assert_eq "$(printf '%s\n' "$OUT" | sed -n '6p')" $'gone\t300\t2026-12-26\t-' "uncommitted gone"
}

test_a_wrong_gone_line_gives_no_list() {
  git_in init -q -b main
  write_file "tools/checks/gone.tsv" $'0\t2026-12-26\n'
  git_commit first >/dev/null
  run_known list
  assert_exit2 "gone.tsv:1: a whole number above 0"
}

test_an_old_gone_line_is_still_printed() {
  git_in init -q -b main
  git_commit first >/dev/null
  write_file "tools/checks/gone.tsv" $'5\t2020-01-01\n'
  local second
  second="$(git_commit second)"
  run_known list
  assert_eq "$RC" "0" "exit 0"
  assert_contains "$OUT" "gone	5	2020-01-01	$second" "old gone present"
  case "$OUT" in *"a note"*) return 1 ;; esac
}

# --- InputTest (2 cases) ---
test_what_cannot_be_read_is_no_answer() {
  write_file "lib/ds/alpha/BUCK" $'c_test(name = \n'
  run_known check
  assert_exit2 "lib/ds/alpha/BUCK:1: cannot be read"
  write_file "lib/ds/alpha/BUCK" $'c_test(name = NAME)\n'
  run_known check
  assert_exit2 "a test without a plain name"
}

test_without_the_gate_there_is_no_answer() {
  rm -f "$ROOT/gate/gate/order.txt"
  run_known check
  assert_exit2 "order.txt: cannot be read"
}

# --- ProgramTest (3 cases) ---
test_the_program_says_good_and_wrong() {
  local copy="$ROOT/tools/checks/known.sh"
  cp "$KNOWN" "$copy"
  run_known_raw "$copy" "$FAKE_BIN:$PATH" check
  assert_eq "$RC" "0" "exit 0"
  assert_eq "$OUT" "known.sh: 4 lines, 3 tests, 2 checks of the gate: good" "good"
  assert_eq "$ERR" "" "empty stderr"
  write_file "tools/checks/stage.tsv" $'repair\t2026-12-26\n'
  run_known_raw "$copy" "$FAKE_BIN:$PATH" check
  assert_eq "$RC" "1" "exit 1"
  assert_eq "$OUT" "tools/checks/stage.tsv:1: 'record' must stand here" "wrong"
  assert_eq "$ERR" "" "empty stderr"
}

test_no_answer_is_one_line_and_exit_2() {
  local copy="$ROOT/tools/checks/known.sh"
  cp "$KNOWN" "$copy"
  run_known_raw "$copy" "$FAKE_BIN:$PATH"
  assert_exit2 "usage:"
  run_known_raw "$copy" "$FAKE_BIN:$PATH" check more
  assert_exit2 "usage:"
  run_known_raw "$copy" "$FAKE_BIN:$PATH" rows
  assert_exit2 "usage:"
  run_known_raw "$copy" "$FAKE_BIN:$PATH" rows not-there.txt
  assert_exit2 "cannot be read"
  run_known_raw "$copy" "$FAKE_BIN:$PATH" list --versions not-there.txt
  assert_exit2 "cannot be read"
  run_known_raw "$copy" "$FAKE_BIN:$PATH" list
  assert_exit2 "git:"
}

test_without_git_there_is_no_list() {
  local copy="$ROOT/tools/checks/known.sh"
  cp "$KNOWN" "$copy"
  run_known_raw "$copy" "$NOGIT_BIN" list
  assert_exit2 "git:"
}

# --- New fault cases (12 cases) ---
test_last_line_without_newline() {
  write_file "tools/checks/stage.tsv" "record	2026-12-26"
  write_file "tools/checks/gone.tsv" "5	2026-12-26"
  write_file "tools/checks/corners.tsv" $'1\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n4\ttools/checks\there'
  write_file "lib/ds/alpha/BUCK" 'c_test(name = "order_test") c_fuzz(name = "alpha_fuzz")'
  assert_green 4
  write_file "rows.txt" $'check\tcheck:fresh\tx'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$OUT" $'f0fc9012441f8c31\tcheck:fresh\tunknown' "rows no trailing newline"
}

test_spaces_in_names_and_paths() {
  write_file "rows.txt" $'check\tcheck:has space\tx\ncheck\tcheck:other one\tx\n'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$RC" "0" "exit 0"
  assert_eq "$(printf '%s\n' "$OUT" | wc -l)" "2" "two rows"
  assert_contains "$OUT" $'check:has space\tunknown'
  assert_contains "$OUT" $'check:other one\tunknown'
  write_file "lib/my pkg/BUCK" $'c_test(name = "space_test")\n'
  write_file "tools/checks/corners.tsv" "${CORNERS_BASE}"$'5\tlib/my pkg\there\n'
  run_known check
  assert_eq "$RC" "0" "check with spaces exit 0"
  assert_eq "$OUT" "known.sh: 4 lines, 4 tests, 2 checks of the gate: good" "green with spaces"
  git_in init -q -b main
  git_commit first >/dev/null
  run_known list
  assert_eq "$RC" "0" "list with spaces exit 0"
  assert_contains "$OUT" $'lib/my pkg:space_test'
}

test_lc_all_c_sort_order() {
  write_file "rows.txt" $'check\tcheck:b\tx\ncheck\tcheck:A\tx\ncheck\tcheck:a\tx\ncheck\tcheck:B\tx\n'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$RC" "0" "exit 0"
  local names
  names="$(printf '%s\n' "$OUT" | awk -F'\t' '{ print $2 }' | tr '\n' ' ')"
  assert_eq "$names" "check:A check:B check:a check:b " "LC_ALL=C order"
}

test_broken_before_file_is_exit_2() {
  run_known check --before "$CASE_DIR/missing.tsv"
  assert_exit2 "cannot be read"
  write_file "bad_before.tsv" $'1\tlib/wrong\there\n'
  run_known check --before "$ROOT/bad_before.tsv"
  assert_exit2 "number 1 is '.'"
}

test_broken_symlink_proof_and_unreadable_rows_dir() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:old_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  rm -f "$ROOT/tools/checks/proofs/$PROOF.tsv"
  ln -s "$ROOT/no-such-file" "$ROOT/tools/checks/proofs/$PROOF.tsv"
  assert_red "tools/checks/known.tsv:6: its proof is not there: tools/checks/proofs/$PROOF.tsv"
  run_known rows "$ROOT/tools/checks"
  assert_exit2 "cannot be read"
}

test_buck_comments_strings_and_nested_calls() {
  write_file "lib/ds/alpha/BUCK" "$(cat << 'BUCK'
load("@gate//rules:c.bzl", "c_test", "c_fuzz")
# c_test(name = "commented_out")
obj.c_test(name = "method_ignored")
c_test(
    srcs = ["a.c", "b.c"],
    name = 'order_test', # inline comment
)
c_fuzz(name = """alpha_fuzz""")
BUCK
)"
  assert_green 4
  write_file "lib/ds/alpha/BUCK" $'c_test(name = "a" + "b")\n'
  run_known check
  assert_exit2 "a test without a plain name"
  write_file "lib/ds/alpha/BUCK" $'c_test(name = "a", name = "b")\n'
  run_known check
  assert_exit2 "cannot be read"
  write_file "lib/ds/alpha/BUCK" $'c_test(name = "a"))\n'
  run_known check
  assert_exit2 "cannot be read"
}

test_known_seven_columns_and_empty_guards() {
  write_known "$BASE_LINES"$'\n'$'check:clone\tgate\tnone\talways\t-\textra\tcol\ncheck:structure\tgate\tnone\talways\t-\t'
  assert_red "$(printf '%s\n%s\n%s' \
    "tools/checks/known.tsv:6: 7 columns, 6 are needed" \
    "tools/checks/known.tsv:7: says not what it guards" \
    "tools/checks/known.tsv:7: this name has a line already")"
}

test_list_versions_extra_col_upper_hex_blank_line() {
  git_in init -q -b main
  git_commit first >/dev/null
  local pad="cccccccccccccccccccccccccccccccccccccccccccccccc"
  write_file "versions.txt" "check:clone"$'\t'"0000000000000001${pad}"$'\t'"extra"$'\n'
  run_known list --versions "$ROOT/versions.txt"
  assert_exit2 "versions.txt:1: a name and the 64 digits"
  write_file "versions.txt" "check:clone"$'\t'"000000000000000A${pad}"$'\n'
  run_known list --versions "$ROOT/versions.txt"
  assert_exit2 "versions.txt:1: a name and the 64 digits"
  write_file "versions.txt" $'\n'
  run_known list --versions "$ROOT/versions.txt"
  assert_exit2 "versions.txt:1: a name and the 64 digits"
}

test_symlink_dir_ignored_and_house_no_word() {
  mkdir -p "$ROOT/ext_dir/sub"
  ln -s "$ROOT/ext_dir/sub" "$ROOT/lib/sym_sub"
  write_file "tools/checks/corners.tsv" "${CORNERS_BASE}"$'5\text_dir/sub\there\n'
  write_known "$BASE_LINES"$'\n'$'check:evborders\thouse\tsecurity\talways\t-\tBorders.'
  write_file "tools/evborders.sh" ""
  write_file "tools/wave5-check.sh" "${WAVE5_BASE}"$'run_check tool "$tools/evborders.sh"\n'
  assert_green 5
}

test_broken_date_and_sha256sum_exit_2() {
  local bbin="$CASE_DIR/bbin"
  mkdir -p "$bbin"
  printf '#!/usr/bin/env bash\nprintf "not-a-date\\n"\n' > "$bbin/date"
  chmod +x "$bbin/date"
  run_known_raw "$KNOWN" "$bbin:$PATH" --root "$ROOT" check
  assert_exit2 "invalid date"
  mkdir -p "$CASE_DIR/sbin"
  printf '#!/usr/bin/env bash\nexit 1\n' > "$CASE_DIR/sbin/sha256sum"
  chmod +x "$CASE_DIR/sbin/sha256sum"
  run_known_raw "$KNOWN" "$CASE_DIR/sbin:$FAKE_BIN:$PATH" --root "$ROOT" check
  assert_exit2 "sha256sum failed"
}

test_leading_zero_corner_number() {
  write_file "tools/checks/corners.tsv" $'01\t.\there\n2\tlib/ds\there\n3\tsystems/shop\there\n4\ttools/checks\there\n'
  assert_red "$(printf '%s\n%s' \
    "tools/checks/corners.tsv:1: number 1, a path, and 'here' or 'gone' are needed" \
    "tools/checks/corners.tsv: '.' has no number")"
}

test_crlf_tables_are_accepted() {
  printf 'record\t2026-12-26\r\nrepair\t2027-01-25\r\n' > "$ROOT/tools/checks/stage.tsv"
  printf '# how many\tday\r\n42\t2026-12-26\r\n' > "$ROOT/tools/checks/gone.tsv"
  printf '1\t.\there\r\n2\tlib/ds\there\r\n3\tsystems/shop\there\r\n4\ttools/checks\there\r\n' > "$ROOT/tools/checks/corners.tsv"
  assert_green 4
}

# --- One case for each rule that no other case shows ---
test_house_word_is_an_exact_token() {
  write_known "$BASE_LINES"$'\n'"check:evlock-lin"$'\t'"house"$'\t'"old_logs"$'\t'"always"$'\t'"-"$'\t'"Part of a word."
  assert_red "tools/checks/known.tsv:6: 'check:evlock-lin' names nothing that exists"
}

test_a_hundred_year_has_no_leap_day() {
  write_file "tools/checks/stage.tsv" $'record\t2100-02-29\n'
  assert_red "tools/checks/stage.tsv:1: a stage and the day it began (YYYY-MM-DD) are needed"
}

test_the_year_zero_has_no_day() {
  write_file "tools/checks/stage.tsv" $'record\t0000-03-01\n'
  assert_red "tools/checks/stage.tsv:1: a stage and the day it began (YYYY-MM-DD) are needed"
}

test_a_mismatched_closer_is_not_read() {
  write_file "lib/ds/alpha/BUCK" $'c_test(name = "order_test"]\nc_fuzz(name = "alpha_fuzz")\n'
  run_known check
  assert_exit2 "lib/ds/alpha/BUCK:1: cannot be read"
}

test_pycache_at_the_top_is_not_ours() {
  write_file "__pycache__/x/a" ""
  assert_green 4
}

test_rows_refuses_a_bad_table() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:order_test"$'\t'"tset"$'\t'"none"$'\t'"always"$'\t'"-"$'\t'"The order."
  write_file "rows.txt" $'check\tlib/ds/alpha:order_test\tx\n'
  run_known rows "$ROOT/rows.txt"
  assert_exit2 "is not good"
}

test_dev_null_is_a_readable_input() {
  run_known rows /dev/null
  assert_eq "$RC" "0" "exit 0"
  assert_eq "$OUT" "" "no rows"
}

test_a_proof_symlink_to_a_directory_is_missing() {
  write_known "$BASE_LINES"$'\n'"lib/ds/alpha:old_test"$'\t'"test"$'\t'"none"$'\t'"removed"$'\t'"$PROOF"$'\t'"The order."
  rm -f "$ROOT/tools/checks/proofs/$PROOF.tsv"
  mkdir -p "$CASE_DIR/proof_target"
  ln -s "$CASE_DIR/proof_target" "$ROOT/tools/checks/proofs/$PROOF.tsv"
  assert_red "tools/checks/known.tsv:6: its proof is not there: tools/checks/proofs/$PROOF.tsv"
}

test_sort_runs_in_the_c_locale() {
  local lcbin="$CASE_DIR/lcbin" real_sort
  real_sort="$(command -v sort)"
  mkdir -p "$lcbin"
  cat > "$lcbin/sort" << SH
#!/usr/bin/env bash
[ "\${LC_ALL:-}" = "C" ] || { printf 'not C\\n' >&2; exit 1; }
exec "$real_sort" "\$@"
SH
  chmod +x "$lcbin/sort"
  write_file "rows.txt" $'check\tcheck:a\tx\n'
  RC=0
  LC_ALL=C.utf8 PATH="$lcbin:$FAKE_BIN:$PATH" bash "$KNOWN" --root "$ROOT" rows "$ROOT/rows.txt" > "$CASE_DIR/out" 2> "$CASE_DIR/err" || RC=$?
  OUT="$(cat "$CASE_DIR/out")"
  ERR="$(cat "$CASE_DIR/err")"
  assert_eq "$RC" "0" "exit 0"
  assert_contains "$OUT" $'check:a\tunknown' "row present"
}


test_names_with_spaces_sort_by_the_whole_name() {
  write_file "rows.txt" $'check\tcheck:a b\tx\ncheck\tcheck:c a\tx\n'
  run_known rows "$ROOT/rows.txt"
  assert_eq "$RC" "0" "exit 0"
  local names
  names="$(printf '%s\n' "$OUT" | awk -F'\t' '{ print $2 }' | tr '\n' ' ')"
  assert_eq "$names" "check:a b check:c a " "whole name order"
}

test_found_paths_are_sorted() {
  local findbin="$CASE_DIR/findbin" real_find
  real_find="$(command -v find)"
  mkdir -p "$findbin"
  cat > "$findbin/find" << SH
#!/usr/bin/env bash
"$real_find" "\$@" | awk 'BEGIN{RS="\\0"; ORS=""} {rows[NR]=\$0} END{for(place=NR;place>=1;place--) printf "%s%c", rows[place], 0}'
SH
  chmod +x "$findbin/find"
  write_file "alpha/x/a" ""
  write_file "zeta/x/a" ""
  RC=0
  PATH="$findbin:$FAKE_BIN:$PATH" bash "$KNOWN" --root "$ROOT" check > "$CASE_DIR/out" 2> "$CASE_DIR/err" || RC=$?
  OUT="$(cat "$CASE_DIR/out")"
  ERR="$(cat "$CASE_DIR/err")"
  assert_eq "$RC" "1" "exit 1"
  assert_eq "$OUT" "$(printf '%s\n%s' \
    "tools/checks/corners.tsv: 'alpha/x' has no number" \
    "tools/checks/corners.tsv: 'zeta/x' has no number")" "sorted paths"
}

# --- Run all 79 cases ---
for tc in \
  test_a_good_tree_is_green \
  test_a_line_that_names_nothing_is_red \
  test_a_house_rule_must_be_called \
  test_a_house_rule_is_called_with_its_word \
  test_unknown_words_are_red \
  test_an_unknown_kind_is_red \
  test_a_name_must_fit_its_kind \
  test_a_line_with_five_columns_or_twice_is_red \
  test_removed_needs_a_proof_and_one_name \
  test_a_removed_check_may_be_gone \
  test_the_table_of_a_proof_lies_beside \
  test_a_name_has_at_most_160_bytes \
  test_the_number_0_is_red \
  test_the_stages_follow_each_other \
  test_a_fifth_stage_is_red \
  test_recording_lasts_thirty_days \
  test_a_day_goes_never_back \
  test_a_stage_needs_a_real_day \
  test_a_folder_without_a_number_is_red \
  test_folders_that_are_not_ours_need_no_number \
  test_a_folder_that_is_gone_keeps_its_line \
  test_a_corner_is_here_or_gone \
  test_a_corner_has_a_path_of_two_parts \
  test_numbers_have_no_gap \
  test_number_1_is_the_whole_tree \
  test_a_path_has_one_number \
  test_a_number_never_changes_its_path \
  test_two_hundred_corners_are_enough \
  test_gone_an_empty_file_is_green \
  test_gone_a_line_is_green \
  test_gone_two_lines_are_red \
  test_gone_a_number_of_0_is_red \
  test_gone_a_day_that_does_not_exist_is_red \
  test_gone_an_old_line_is_a_note_and_not_red \
  test_gone_a_day_ahead_is_green \
  test_gone_without_the_file_there_is_no_answer \
  test_an_unknown_check_is_protected \
  test_a_check_row_without_a_name_is_refused \
  test_the_list_has_a_fixed_order_and_every_commit \
  test_the_list_takes_each_version_from_the_file \
  test_a_wrong_table_gives_no_list \
  test_a_line_that_came_by_a_merge_names_the_merge \
  test_a_shallow_copy_has_no_list \
  test_one_protected_line_is_enough \
  test_the_number_is_the_one_of_the_answers \
  test_a_target_pattern_covers_no_rule \
  test_gone_line_is_printed_with_its_commit \
  test_without_a_gone_line_the_list_is_the_same \
  test_a_gone_line_not_committed_has_no_commit \
  test_a_wrong_gone_line_gives_no_list \
  test_an_old_gone_line_is_still_printed \
  test_what_cannot_be_read_is_no_answer \
  test_without_the_gate_there_is_no_answer \
  test_the_program_says_good_and_wrong \
  test_no_answer_is_one_line_and_exit_2 \
  test_without_git_there_is_no_list \
  test_last_line_without_newline \
  test_spaces_in_names_and_paths \
  test_lc_all_c_sort_order \
  test_broken_before_file_is_exit_2 \
  test_broken_symlink_proof_and_unreadable_rows_dir \
  test_buck_comments_strings_and_nested_calls \
  test_known_seven_columns_and_empty_guards \
  test_list_versions_extra_col_upper_hex_blank_line \
  test_symlink_dir_ignored_and_house_no_word \
  test_broken_date_and_sha256sum_exit_2 \
  test_leading_zero_corner_number \
  test_crlf_tables_are_accepted \
  test_house_word_is_an_exact_token \
  test_a_hundred_year_has_no_leap_day \
  test_the_year_zero_has_no_day \
  test_a_mismatched_closer_is_not_read \
  test_pycache_at_the_top_is_not_ours \
  test_rows_refuses_a_bad_table \
  test_dev_null_is_a_readable_input \
  test_a_proof_symlink_to_a_directory_is_missing \
  test_sort_runs_in_the_c_locale \
  test_names_with_spaces_sort_by_the_whole_name \
  test_found_paths_are_sorted; do
  run_case "$tc"
done

printf 'test_known: %d passed, %d failed\n' "$PASSED" "$FAILED"
[ "$FAILED" -eq 0 ]
