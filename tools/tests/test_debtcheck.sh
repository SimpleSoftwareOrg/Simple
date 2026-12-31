#!/usr/bin/env bash
# Tests of tools/debtcheck.sh: touched packages, exit codes, broken reports, second look, and toolchain ratchet.
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)/debt_test_lib.sh"

FINDING=$'stack-frame\t//lib/scratch:scratch\tlib/scratch/scratch.c:3\tscratch_total\t{}'
SECOND=$'plain-integer-type\t//lib/scratch:scratch\tlib/scratch/scratch.h:9\tscratch_state\t{"member":"small"}'
OLD_DEBT=$'1\t0\tstack-frame\t//lib/scratch:other\tlib/scratch/scratch.c\tscratch_total\t{}\n'

PLAIN_INT_HEADER="${DEBT_HEADER/    uint32_t total;/    uint32_t total;$'\n'    int small_count;}"
TWICE_PLAIN_INT_HEADER="${PLAIN_INT_HEADER/\};/\};$'\n'$'\n'struct scratch_other {$'\n'    int small_count;$'\n'\};}"
MORE_BUCK="${DEBT_BUCK}"$'\nc_library(\n    name = "more",\n    srcs = ["more.c"],\n    headers = ["more.h"],\n    deps = [":scratch"],\n    visibility = ["PUBLIC"],\n)\n'
MORE_HEADER=$'#ifndef LIB_SCRATCH_MORE_H\n#define LIB_SCRATCH_MORE_H\n\n#include "lib/scratch/scratch.h"\n\nuint32_t scratch_more(const struct scratch_state *state) __attribute__((warn_unused_result));\n\n#endif\n'
MORE_SOURCE=$'#include "lib/scratch/more.h"\n\nuint32_t scratch_more(const struct scratch_state *state)\n{\n    return state->total + 1u;\n}\n'
TWIN_SOURCE=$'#include <stdint.h>\n\nuint32_t scratch_total(const void *state);\n\nuint32_t scratch_total(const void *state)\n{\n    return state != 0 ? 1u : 0u;\n}\n'

WALK_BUCK="${DEBT_BUCK//scratch/walk}"
WALK_HEADER=$'#ifndef LIB_WALK_WALK_H\n#define LIB_WALK_WALK_H\n\n#include <stdint.h>\n\ntypedef void (*walk_step_fn)(uint32_t left);\n\nvoid walk_each(walk_step_fn step, uint32_t left);\n\n#endif\n'
WALK_SOURCE=$'#include "lib/walk/walk.h"\n\nvoid walk_each(walk_step_fn step, uint32_t left)\n{\n    if (step != 0) step(left);\n}\n'
CALLER_BUCK="${DEBT_BUCK/deps = \[\]/deps = [\"\/\/lib\/walk:walk\"]}"
CALLER_HEADER=$'#ifndef LIB_SCRATCH_SCRATCH_H\n#define LIB_SCRATCH_SCRATCH_H\n\n#include <stdint.h>\n\nvoid scratch_start(uint32_t left);\nuint32_t scratch_again(void) __attribute__((warn_unused_result));\nvoid scratch_keep(void);\n\n#endif\n'
CALLER_SOURCE=$'#include "lib/scratch/scratch.h"\n\n#include "lib/walk/walk.h"\n\ntypedef uint32_t (*scratch_count_fn)(void);\n\nstatic scratch_count_fn kept;\n\nstatic void step_end(uint32_t left)\n{\n    (void)left;\n}\n\nvoid scratch_start(uint32_t left)\n{\n    walk_each(step_end, left);\n}\n\nuint32_t scratch_again(void)\n{\n    scratch_start(0u);\n    return 0u;\n}\n\nvoid scratch_keep(void)\n{\n    kept = scratch_again;\n}\n'
CYCLE_REAL="${CALLER_SOURCE/    (void)left;/    if (left > 0u) scratch_start(left - 1u);}"
ENGINE_BUCK="${DEBT_BUCK//scratch/engine}"
ENGINE_HEADER=$'#ifndef LIB_ENGINE_ENGINE_H\n#define LIB_ENGINE_ENGINE_H\n\n#include <stdint.h>\n\nstruct engine_plan {\n    void (*step)(uint32_t left);\n    uint32_t left;\n};\n\nvoid engine_run(const struct engine_plan *plan);\n\n#endif\n'
ENGINE_SOURCE=$'#include "lib/engine/engine.h"\n\nvoid engine_run(const struct engine_plan *plan)\n{\n    if (plan->step != 0) plan->step(plan->left);\n}\n'
HANDS_ON_SOURCE=$'#include "lib/walk/walk.h"\n\n#include "lib/engine/engine.h"\n\nvoid walk_each(walk_step_fn step, uint32_t left)\n{\n    const struct engine_plan plan = {step, left};\n    engine_run(&plan);\n}\n'

cycle_line() {
  local line="$1" mid="$2" site="$3"
  printf 'indirect-cycle-possible\t//lib/scratch:scratch\tlib/scratch/scratch.c:%s\tscratch_again\t{"caller":"scratch_start","path":["scratch_again",%s"scratch_start"],"sites":["lib/scratch/scratch.c %s"]}' "$line" "$mid" "$site"
}

kept_line() {
  local line="$1" fn="$2"
  printf 'kept-stack-address\t//lib/scratch:scratch\tlib/scratch/scratch.c:%s\tscratch_total\t{"callee":"keep","into":"static storage","parameter":1,"path":["scratch_total","%s"]}' "$line" "$fn"
}

SEEN="$(cycle_line 18 "" "callback:walk_each")"
SEEN_ELSEWHERE="$(cycle_line 22 "" "callback:walk_each")"
OTHER_PATH="$(cycle_line 18 '"step",' "callback:walk_each")"
BY_POINTER="$(cycle_line 18 "" "pointer")"
ONE_CYCLE="$(debt_count indirect-cycle-possible 1)"

TWIN_PACKAGE_BUCK=$'load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "twin",\n    srcs = ["twin.c"],\n    headers = [],\n    deps = [],\n)\n'

twin_source() {
  printf '#include <stdint.h>\n'
  local name
  for name in "$@"; do
    printf '\nuint32_t %s(const void *state);\n\nuint32_t %s(const void *state)\n{\n    return state != 0 ? 1u : 0u;\n}\n' "$name" "$name"
  done
}

finder_setup() {
  debt_new_repo
  local pkg
  for pkg in lib/alpha lib/beta apps/gamma systems/delta lib/alpha/inner; do
    debt_write "$DEBT_ROOT" "$pkg/BUCK" ""
    debt_write "$DEBT_ROOT" "$pkg/${pkg##*/}.c" $'int value;\n'
  done
  debt_write "$DEBT_ROOT" "tools/other/BUCK" ""
  debt_write "$DEBT_ROOT" "tools/other/tool.c" $'int tool;\n'
  debt_write "$DEBT_ROOT" "README.md" $'x\n'
  debt_write "$DEBT_ROOT" "lib/loose.c" $'int loose;\n'
  debt_write "$DEBT_ROOT" "docs/BUCK" ""
  debt_commit_base
}

standin_setup() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$DEBT_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"
  debt_commit_base
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'\n'
  debt_write "$DEBT_SCRATCH" "baseline.tsv" "$OLD_DEBT"
  debt_setup_standin
}

standin_check() {
  local code="$1"
  shift
  local before="" out_file="" raw_text="" use_raw=0
  while [ "$#" -gt 0 ]; do
    case "$1" in
      --before) before="$2"; shift 2 ;;
      --output) out_file="$2"; shift 2 ;;
      --text) raw_text="$2"; use_raw=1; shift 2 ;;
      --) shift; break ;;
      *) break ;;
    esac
  done
  if [ "$use_raw" = 1 ]; then
    printf '%s' "$raw_text" > "$DEBT_SCRATCH/report"
  else
    : > "$DEBT_SCRATCH/report"
    local line
    for line in "$@"; do
      printf '%s\n' "$line" >> "$DEBT_SCRATCH/report"
    done
  fi
  debt_write "$DEBT_SCRATCH" "gate/tools/debt.sh" "$before"$'\ncat "'"$DEBT_SCRATCH"$'/report"\nexit '"$code"$'\n'
  chmod 755 "$DEBT_SCRATCH/gate/tools/debt.sh"
  if [ -z "$out_file" ]; then
    debt_run_standin "$DEBT_ROOT" base
  else
    debt_rc=0
    (cd "$DEBT_ROOT" && env \
      "RIGOR_GATE_DIR=$DEBT_SCRATCH/gate" \
      "RIGOR_CLANG=$DEBT_SCRATCH/clang" \
      "RIGOR_SYSROOT=$DEBT_SCRATCH/sysroot" \
      "DEBTCHECK_BASELINE=$DEBT_SCRATCH/baseline.tsv" \
      bash "$DEBTCHECK_SCRIPT" base > "$out_file" 2> "$DEBT_SCRATCH/run.err") || debt_rc=$?
    debt_out="$(cat "$DEBT_SCRATCH/run.err")"
  fi
}

twice_check() {
  local committed="$1" before="$2" base_code="$3"
  shift 3
  local now_lines=() base_lines=() in_base=0
  while [ "$#" -gt 0 ]; do
    if [ "$1" = "==" ]; then in_base=1; shift; continue; fi
    if [ "$in_base" = 0 ]; then now_lines+=("$1"); else base_lines+=("$1"); fi
    shift
  done
  if [ "$committed" = 1 ]; then
    debt_git "$DEBT_ROOT" checkout -q -b change
    debt_git "$DEBT_ROOT" commit -q -am change
  fi
  : > "$DEBT_SCRATCH/at_base"
  local line
  for line in "${base_lines[@]}"; do
    printf '%s\n' "$line" >> "$DEBT_SCRATCH/at_base"
  done
  local second
  second="case \"\$PWD\" in */base) ${before:-:}; cat \"$DEBT_SCRATCH/at_base\"; exit $base_code ;; esac"
  standin_check 1 --before "$second" -- "${now_lines[@]}"
}

# --- Finder ---
test_an_untouched_tree_passes_at_once() {
  finder_setup
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "no package touched"
}

test_files_outside_packages_and_outside_the_four_roots_touch_nothing() {
  finder_setup
  local rel
  for rel in README.md lib/loose.c tools/other/tool.py docs/other/tool.c docs/new.md; do
    debt_write "$DEBT_ROOT" "$rel" $'changed\n'
  done
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$debt_rc" = 0 ] && [ -z "$(debt_touched)" ] || debt_fail "rc=$debt_rc out=$debt_out"
}

test_an_uncommitted_edit_and_an_untracked_file_touch_their_packages() {
  finder_setup
  debt_write "$DEBT_ROOT" "lib/beta/beta.c" $'int changed;\n'
  debt_write "$DEBT_ROOT" "apps/gamma/new/file.c" $'int added;\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$debt_rc" = 2 ] && [ "$(debt_touched)" = "apps/gamma lib/beta" ] || debt_fail "rc=$debt_rc touched='$(debt_touched)'"
}

test_a_committed_change_counts_and_a_later_base_hides_it() {
  finder_setup
  debt_git "$DEBT_ROOT" checkout -q -b work
  debt_write "$DEBT_ROOT" "systems/delta/delta.c" $'int changed;\n'
  debt_git "$DEBT_ROOT" commit -q -am change
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "systems/delta" ] || debt_fail "got '$(debt_touched)'"
  debt_run_no_tc "$DEBT_ROOT" HEAD
  [ "$debt_rc" = 0 ] && [ -z "$(debt_touched)" ] || debt_fail "rc=$debt_rc out=$debt_out"
}

test_a_name_with_letters_beyond_ascii_touches_its_package() {
  finder_setup
  debt_write "$DEBT_ROOT" $'lib/beta/stra\xc3\x9fe.c' $'int added;\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/beta" ] || debt_fail "untracked: '$(debt_touched)'"
  debt_git "$DEBT_ROOT" add -A
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/beta" ] || debt_fail "staged: '$(debt_touched)'"
}

test_a_rename_touches_both_packages() {
  finder_setup
  debt_git "$DEBT_ROOT" mv lib/beta/beta.c apps/gamma/beta.c
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "apps/gamma lib/beta" ] || debt_fail "got '$(debt_touched)'"
}

test_a_deleted_file_touches_its_package_and_a_deleted_package_touches_nothing() {
  finder_setup
  debt_git "$DEBT_ROOT" rm -q lib/beta/beta.c
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/beta" ] || debt_fail "deleted file: '$(debt_touched)'"
  rm -rf -- "$DEBT_ROOT/systems/delta"
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/beta" ] || debt_fail "deleted pkg: '$(debt_touched)'"
}

test_a_nested_package_is_judged_with_its_parent_and_alone_when_only_it_changed() {
  finder_setup
  debt_write "$DEBT_ROOT" "lib/alpha/inner/inner.c" $'int changed;\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/alpha/inner" ] || debt_fail "inner: '$(debt_touched)'"
  debt_write "$DEBT_ROOT" "lib/alpha/alpha.c" $'int changed;\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/alpha" ] || debt_fail "parent: '$(debt_touched)'"
}

test_a_changed_buck_file_touches_its_package() {
  finder_setup
  debt_write "$DEBT_ROOT" "lib/beta/BUCK" $'# changed\n'
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$(debt_touched)" = "lib/beta" ] || debt_fail "got '$(debt_touched)'"
}

test_usage_errors_exit_2() {
  finder_setup
  debt_run_no_tc "$DEBT_ROOT"
  [ "$debt_rc" = 2 ] || debt_fail "no args: rc=$debt_rc"
  debt_run_no_tc "$DEBT_ROOT" no-such-revision
  [ "$debt_rc" = 2 ] || debt_fail "bad rev: rc=$debt_rc"
  debt_run_no_tc "${TMPDIR:-/tmp}" base
  [ "$debt_rc" = 2 ] || debt_fail "outside repo: rc=$debt_rc"
}

# --- MissingToolchain ---
test_each_missing_piece_exits_2_and_is_named() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$DEBT_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"
  debt_commit_base
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"$'\n'
  debt_write "$DEBT_SCRATCH" "baseline.tsv" ""
  local spec key msg
  for spec in "RIGOR_GATE_DIR:no gate directory" "RIGOR_CLANG:no clang" "RIGOR_SYSROOT:no sysroot" "DEBTCHECK_BASELINE:no baseline"; do
    key="${spec%%:*}"
    msg="${spec#*:}"
    local g="$GATE_DIR" c="$CLANG_BIN" s="$SYSROOT_DIR" b="$DEBT_SCRATCH/baseline.tsv"
    case "$key" in
      RIGOR_GATE_DIR) g=/nonexistent-gate ;;
      RIGOR_CLANG) c=/nonexistent-clang ;;
      RIGOR_SYSROOT) s=/nonexistent-sysroot ;;
      DEBTCHECK_BASELINE) b=/nonexistent-baseline.tsv ;;
    esac
    debt_run_check "$DEBT_ROOT" "RIGOR_GATE_DIR=$g" "RIGOR_CLANG=$c" "RIGOR_SYSROOT=$s" "DEBTCHECK_BASELINE=$b" -- base
    [ "$debt_rc" = 2 ] || debt_fail "$key: rc=$debt_rc"
    debt_assert_contains "$msg"
  done
}

test_nothing_touched_passes_even_without_a_toolchain() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$DEBT_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"
  debt_commit_base
  debt_run_no_tc "$DEBT_ROOT" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
}

# --- BrokenReport ---
test_a_whole_report_keeps_its_verdict() {
  standin_setup
  standin_check 0
  [ "$debt_rc" = 0 ] || debt_fail "empty 0: rc=$debt_rc"
  standin_check 0 "$(debt_count stack-frame 0 4)"
  [ "$debt_rc" = 0 ] || debt_fail "count 0: rc=$debt_rc"
  standin_check 1 "$FINDING" "$(debt_count stack-frame 1)"
  [ "$debt_rc" = 0 ] || debt_fail "credited: rc=$debt_rc $debt_out"
  debt_assert_contains "1 finding(s) beyond the baseline credited as old debt, 0 remaining"
  standin_check 1 "$FINDING" "$SECOND" "$(debt_count stack-frame 1)" "$(debt_count plain-integer-type 1)"
  [ "$debt_rc" = 1 ] || debt_fail "one remaining: rc=$debt_rc $debt_out"
  debt_assert_contains "1 finding(s) beyond the baseline credited as old debt, 1 remaining"
}

test_code_1_with_an_empty_report_is_no_result() {
  standin_setup
  standin_check 1
  debt_assert_invalid "the tool ended with 1 and reported no finding"
}

test_code_1_with_counts_and_other_text_alone_is_no_result() {
  standin_setup
  standin_check 1 "no space is left" "$(debt_count stack-frame 0 4)"
  debt_assert_invalid "the tool ended with 1 and reported no finding"
}

test_a_report_without_its_counts_is_no_result() {
  standin_setup
  standin_check 1 "$FINDING"
  debt_assert_invalid "the report is cut off: no count of stack-frame"
}

test_a_report_cut_in_the_middle_of_a_finding_is_no_result() {
  standin_setup
  standin_check 1 --text "${FINDING}"$'\n'"${SECOND:0:40}"
  debt_assert_invalid "the report is cut off: no count of stack-frame"
}

test_a_finding_that_is_missing_from_the_report_is_no_result() {
  standin_setup
  standin_check 1 "$FINDING" "$(debt_count stack-frame 1)" "$(debt_count plain-integer-type 1)"
  debt_assert_invalid "the report is not whole: 0 of 1 finding(s) of plain-integer-type"
}

test_code_0_with_a_finding_or_a_count_beyond_is_no_result() {
  standin_setup
  standin_check 0 "$SECOND" "$(debt_count plain-integer-type 1)"
  debt_assert_invalid "the tool ended with 0 and reported 1 finding(s)"
  standin_check 0 "$(debt_count plain-integer-type 1)"
  debt_assert_invalid "0 of 1 finding(s) of plain-integer-type"
}

test_a_tool_that_was_stopped_is_no_result() {
  standin_setup
  standin_check 0 --before 'kill -KILL $$'
  debt_assert_invalid "the tool ended with 137"
}

test_a_disk_that_the_scans_filled_is_no_result() {
  standin_setup
  local full='while [ $# -gt 0 ] && [ "$1" != --work ]; do shift; done
[ $# -gt 0 ] || exit 0
mkdir -p "$2"
ln -s /dev/full "${2%/*}/room"'
  standin_check 0 --before "$full"
  debt_assert_invalid "is full: the result is not valid"
}

test_a_result_that_cannot_be_printed_is_no_result() {
  standin_setup
  standin_check 1 --output /dev/full -- "$FINDING" "$(debt_count stack-frame 1)"
  [ "$debt_rc" = 2 ] || debt_fail "with finding: rc=$debt_rc"
  standin_check 0 --output /dev/full
  [ "$debt_rc" = 2 ] || debt_fail "empty: rc=$debt_rc"
}

# --- SecondLook ---
test_the_same_cycle_at_the_base_is_credited() {
  standin_setup
  twice_check 0 "" 1 "$SEEN" "$ONE_CYCLE" == "$SEEN_ELSEWHERE" "$ONE_CYCLE"
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "the same in the same packages of base"
}

test_a_cycle_that_the_base_does_not_have_fails() {
  standin_setup
  twice_check 0 "" 0 "$SEEN" "$ONE_CYCLE" ==
  [ "$debt_rc" = 1 ] || debt_fail "absent at base: rc=$debt_rc"
  twice_check 0 "" 1 "$SEEN" "$ONE_CYCLE" == "$OTHER_PATH" "$ONE_CYCLE"
  [ "$debt_rc" = 1 ] || debt_fail "other path: rc=$debt_rc"
}

test_a_cycle_not_only_through_unseen_callbacks_fails_even_when_the_base_has_it() {
  standin_setup
  local both="${SEEN/\"\]\}/\",\"lib\/scratch\/scratch.c pointer\"\]\}}"
  local pointer_first="${SEEN/\"sites\":\[\"/\"sites\":\[\"lib\/scratch\/scratch.c pointer\",\"}"
  local library
  library="$(cycle_line 18 "" "(library lib/other) callback:walk_each")"
  local line
  for line in "$BY_POINTER" "$both" "$pointer_first" "$library"; do
    twice_check 0 "" 1 "$line" "$ONE_CYCLE" == "$line" "$ONE_CYCLE"
    [ "$debt_rc" = 1 ] || debt_fail "line='$line': rc=$debt_rc"
  done
}

test_the_second_look_is_at_the_base_and_not_at_the_last_commit() {
  standin_setup
  debt_write "$DEBT_SCRATCH" "old.c" "$DEBT_SOURCE"
  local look="cmp -s lib/scratch/scratch.c \"$DEBT_SCRATCH/old.c\" || echo \"not the base\" >> \"$DEBT_SCRATCH/wrong\""
  twice_check 1 "$look" 1 "$SEEN" "$ONE_CYCLE" == "$SEEN" "$ONE_CYCLE"
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  [ ! -e "$DEBT_SCRATCH/wrong" ] || debt_fail "checked wrong commit"
}

test_the_second_look_takes_the_scans_of_the_first_run_from_a_tool_that_can() {
  standin_setup
  local first="case \"\$PWD\" in */base) ;; *) while [ \"\$1\" != --work ]; do shift; done; mkdir -p \"\$2/tree/units\" \"\$2/runs\"; echo \"\$2\" > \"$DEBT_SCRATCH/first\" ;; esac"
  local look="echo \"\$*\" > \"$DEBT_SCRATCH/said\"; ls \"\$(cat \"$DEBT_SCRATCH/first\")\" \"\$(cat \"$DEBT_SCRATCH/first\")/tree\" > \"$DEBT_SCRATCH/kept\" 2>&1"
  local second="case \"\$PWD\" in */base) $look; cat \"$DEBT_SCRATCH/at_base\"; exit 1 ;; esac"
  printf '%s\n%s\n' "$SEEN" "$ONE_CYCLE" > "$DEBT_SCRATCH/at_base"
  local able
  for able in 0 1; do
    if [ "$able" = 1 ]; then
      debt_write "$DEBT_SCRATCH" "gate/tools/debt_reuse.sh" ""
    fi
    standin_check 1 --before "$first"$'\n'"$second" -- "$SEEN" "$ONE_CYCLE"
    [ "$debt_rc" = 0 ] || debt_fail "able=$able rc=$debt_rc: $debt_out"
    local work said
    work="$(cat "$DEBT_SCRATCH/first")"
    said="$(cat "$DEBT_SCRATCH/said")"
    if [ "$able" = 1 ]; then
      [[ "$said" == *"--reuse $work "* ]] || debt_fail "expected --reuse $work in '$said'"
    else
      [[ "$said" != *"--reuse $work "* ]] || debt_fail "unexpected --reuse $work in '$said'"
    fi
  done
  grep -qx "units" "$DEBT_SCRATCH/kept" || debt_fail "units missing"
  ! grep -qx "runs" "$DEBT_SCRATCH/kept" || debt_fail "runs should not be kept"
}

test_a_base_that_cannot_be_laid_out_is_no_result() {
  standin_setup
  local blocked='while [ "$1" != --work ]; do shift; done; mkdir -p "${2%/*}/base"'
  : > "$DEBT_SCRATCH/at_base"
  standin_check 1 --before "$blocked" -- "$SEEN" "$ONE_CYCLE"
  debt_assert_invalid "cannot be laid out"
}

test_more_of_the_same_than_at_the_base_fails() {
  standin_setup
  twice_check 0 "" 1 "$SEEN" "$SEEN_ELSEWHERE" "$(debt_count indirect-cycle-possible 2)" == "$SEEN" "$ONE_CYCLE"
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc"
}

test_another_finding_beside_the_cycle_fails_whatever_the_base_has() {
  standin_setup
  twice_check 0 "" 1 "$SEEN" "$ONE_CYCLE" "$SECOND" "$(debt_count plain-integer-type 1)" == "$SEEN" "$ONE_CYCLE" "$SECOND" "$(debt_count plain-integer-type 1)"
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc"
  debt_assert_contains "1 finding(s) beyond the baseline credited as old debt, 1 remaining"
}

test_a_kept_address_that_the_base_has_too_is_credited_and_a_new_one_fails() {
  standin_setup
  local kept once kept31 kept_second
  kept="$(kept_line 18 first)"
  kept31="$(kept_line 31 first)"
  kept_second="$(kept_line 18 second)"
  once="$(debt_count kept-stack-address 1)"
  twice_check 0 "" 1 "$kept" "$once" == "$kept31" "$once"
  [ "$debt_rc" = 0 ] || debt_fail "same kept: rc=$debt_rc: $debt_out"
  twice_check 0 "" 0 "$kept" "$once" ==
  [ "$debt_rc" = 1 ] || debt_fail "missing kept: rc=$debt_rc"
  debt_assert_contains $'\nremaining\tkept-stack-address\t'
  twice_check 0 "" 1 "$kept" "$once" == "$kept_second" "$once"
  [ "$debt_rc" = 1 ] || debt_fail "other kept: rc=$debt_rc"
  debt_assert_contains $'\nremaining\tkept-stack-address\t'
}

test_a_finding_of_another_rule_gets_no_second_look() {
  standin_setup
  twice_check 0 "" 1 "$SECOND" "$(debt_count plain-integer-type 1)" == "$SECOND" "$(debt_count plain-integer-type 1)"
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc"
  debt_assert_not_contains "are judged as they are at"
  debt_assert_contains $'\nremaining\tplain-integer-type\t'
}

test_no_valid_result_at_the_base_is_no_result() {
  standin_setup
  twice_check 0 'kill -KILL $$' 0 "$SEEN" "$ONE_CYCLE" ==
  debt_assert_invalid "the tool ended with 137"
  twice_check 0 "" 1 "$SEEN" "$ONE_CYCLE" == \
    $'unit-not-scanned\t//lib/scratch:scratch\tlib/scratch/scratch.c:\t\t{}' "$(debt_count unit-not-scanned 1)" "$SEEN" "$ONE_CYCLE"
  debt_assert_invalid "a source did not scan"
  twice_check 0 "" 1 "$SEEN" "$ONE_CYCLE" == "$SEEN"
  debt_assert_invalid "the report is cut off"
  local full='while [ "$1" != --work ]; do shift; done; ln -sf /dev/full "${2%/*}/room"'
  twice_check 0 "$full" 1 "$SEEN" "$ONE_CYCLE" == "$SEEN" "$ONE_CYCLE"
  debt_assert_invalid "is full: the result is not valid"
}

# --- Toolchain-gated suites: Ratchet, CyclesOfTheGate, Duplicates ---
ratchet_setup() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$DEBT_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$DEBT_SOURCE"
  debt_commit_base
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch
}

ratchet_add_more() {
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$1"
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$MORE_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/more.h" "$MORE_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/more.c" "$MORE_SOURCE"
}

test_ratchet_a_new_target_including_an_old_header_finding_passes() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$PLAIN_INT_HEADER"
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch
  ratchet_add_more "$PLAIN_INT_HEADER"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'credited	plain-integer-type	//lib/scratch:more	.*small_count.*old debt of //lib/scratch:scratch'
  debt_assert_contains "1 finding(s) beyond the baseline credited"
}

test_ratchet_a_new_finding_in_a_touched_header_still_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  ratchet_add_more "$PLAIN_INT_HEADER"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "small_count"
  debt_assert_not_contains $'credited\t'
  debt_assert_contains "0 finding(s) beyond the baseline credited as old debt, 2 remaining"
}

test_ratchet_a_count_above_the_largest_baseline_count_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$PLAIN_INT_HEADER"
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch
  ratchet_add_more "$TWICE_PLAIN_INT_HEADER"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_not_contains $'credited\tplain-integer-type'
  debt_assert_regex 'plain-integer-type	//lib/scratch:more	.*small_count'
}

test_ratchet_a_duplicate_definition_is_still_keyed_with_its_locations() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  local twin_buck="${DEBT_BUCK}"$'\nc_library(\n    name = "twin",\n    srcs = ["twin.c"],\n    headers = [],\n    deps = [],\n)\n'
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$twin_buck"
  debt_write "$DEBT_ROOT" "lib/scratch/twin.c" "$TWIN_SOURCE"
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch
  rm -f -- "$DEBT_ROOT/lib/scratch/twin.c"
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "${twin_buck/twin.c/twin_moved.c}"
  debt_write "$DEBT_ROOT" "lib/scratch/twin_moved.c" "$TWIN_SOURCE"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'duplicate-definition	.*scratch_total.*twin_moved\.c'
  debt_assert_not_contains $'credited\tduplicate-definition'
}

test_ratchet_a_change_that_adds_nothing_passes() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" $'\n'"$DEBT_SOURCE"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "1 package(s) touched"
}

test_ratchet_a_plain_int_struct_member_fails_and_is_printed() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$PLAIN_INT_HEADER"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "plain-integer-type"
  debt_assert_contains "small_count"
}

test_ratchet_a_source_that_does_not_scan_exits_2() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "${DEBT_SOURCE}"$'this is not C;\n'
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 2 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "unit-not-scanned"
}

test_ratchet_the_same_member_in_the_baseline_passes() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  ratchet_setup
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$PLAIN_INT_HEADER"
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
}

cycle_verdict() {
  local before="$1" after="$2" walk="${3:-$WALK_SOURCE}"
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/walk/BUCK" "${WALK_BUCK/deps = \[\]/deps = [\"\/\/lib\/engine:engine\"]}"
  debt_write "$DEBT_ROOT" "lib/walk/walk.h" "$WALK_HEADER"
  debt_write "$DEBT_ROOT" "lib/walk/walk.c" "$walk"
  debt_write "$DEBT_ROOT" "lib/engine/BUCK" "$ENGINE_BUCK"
  debt_write "$DEBT_ROOT" "lib/engine/engine.h" "$ENGINE_HEADER"
  debt_write "$DEBT_ROOT" "lib/engine/engine.c" "$ENGINE_SOURCE"
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$CALLER_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$CALLER_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$before"
  debt_commit_base
  debt_write "$DEBT_SCRATCH" "baseline.tsv" ""
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$after"
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  debt_assert_contains $'\nindirect-cycle-possible'
  debt_assert_contains "are judged as they are at base"
  if [ "$debt_rc" = 0 ]; then
    debt_assert_contains "0 remaining"
  else
    debt_assert_contains "1 remaining"
  fi
}

test_cycles_a_cycle_that_only_the_narrow_view_has_is_not_of_the_change() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  cycle_verdict "$CALLER_SOURCE" "$CALLER_SOURCE"$'\n'
  [ "$debt_rc" = 0 ] && [[ "$debt_out" == *$'\ncredited\tindirect-cycle-possible'* ]] || debt_fail "rc=$debt_rc"
}

test_cycles_a_real_cycle_of_the_change_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  [ "$CYCLE_REAL" != "$CALLER_SOURCE" ] || debt_fail "the source with the cycle is the source without it"
  cycle_verdict "${CALLER_SOURCE/kept = scratch_again;/kept = 0;}" "${CYCLE_REAL/kept = scratch_again;/kept = 0;}"
  [ "$debt_rc" = 1 ] && [[ "$debt_out" != *$'\ncredited\tindirect-cycle-possible'* ]] || debt_fail "rc=$debt_rc"
}

test_cycles_a_real_cycle_fails_when_the_callback_is_handed_on_in_a_struct() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  cycle_verdict "${CALLER_SOURCE/kept = scratch_again;/kept = 0;}" "${CYCLE_REAL/kept = scratch_again;/kept = 0;}" "$HANDS_ON_SOURCE"
  [ "$debt_rc" = 1 ] && [[ "$debt_out" != *$'\ncredited\tindirect-cycle-possible'* ]] || debt_fail "rc=$debt_rc"
}

test_cycles_a_real_cycle_beside_the_one_of_the_narrow_view_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  cycle_verdict "$CALLER_SOURCE" "$CYCLE_REAL"
  [ "$debt_rc" = 1 ] && [[ "$debt_out" == *$'\ncredited\tindirect-cycle-possible'* ]] || debt_fail "rc=$debt_rc"
}

dup_setup() {
  debt_new_repo
  local pkg
  for pkg in lib/scratch/core lib/scratch/left lib/scratch/right; do
    debt_write "$DEBT_ROOT" "$pkg/BUCK" "$TWIN_PACKAGE_BUCK"
    debt_write "$DEBT_ROOT" "$pkg/twin.c" "$(twin_source scratch_twin)"
  done
  debt_commit_base
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch/core lib/scratch/left lib/scratch/right
  grep -qF 'scratch_twin	{"locations":["lib/scratch/core/twin.c","lib/scratch/left/twin.c","lib/scratch/right/twin.c"]}' "$DEBT_SCRATCH/baseline.tsv" || debt_fail "baseline wrong"
}

dup_touch() {
  local pkg="$1"; shift
  debt_write "$DEBT_ROOT" "$pkg/BUCK" "$TWIN_PACKAGE_BUCK"
  debt_write "$DEBT_ROOT" "$pkg/twin.c" "$(twin_source "$@")"$'\n'
}

dup_first_together() {
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch/core
  ! grep -qF "duplicate-definition" "$DEBT_SCRATCH/baseline.tsv" || debt_fail "unexpected dup in baseline"
  debt_write "$DEBT_ROOT" "lib/scratch/core/notes.txt" $'touched\n'
  debt_write "$DEBT_ROOT" "lib/scratch/left/notes.txt" $'touched\n'
}

test_dup_a_duplicate_seen_in_part_is_credited() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  dup_setup
  dup_touch lib/scratch/core scratch_twin
  dup_touch lib/scratch/left scratch_twin
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'credited	duplicate-definition	.*scratch_twin	\{"locations":\["lib/scratch/core/twin.c","lib/scratch/left/twin.c"\]\}	covered by the baseline locations .*right/twin.c'
}

test_dup_a_duplicate_with_a_new_location_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  dup_setup
  dup_touch lib/scratch/core scratch_twin
  dup_touch lib/scratch/added scratch_twin
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'duplicate-definition	.*scratch_twin	.*lib/scratch/added/twin.c'
  debt_assert_not_contains $'credited\tduplicate-definition'
}

test_dup_a_new_duplicate_name_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  dup_setup
  dup_touch lib/scratch/core scratch_twin scratch_fresh
  dup_touch lib/scratch/left scratch_twin scratch_fresh
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'credited	duplicate-definition	.*scratch_twin	'
  debt_assert_regex '^duplicate-definition	.*scratch_fresh	'
  debt_assert_not_contains $'credited\tduplicate-definition\t\t:\tscratch_fresh'
}

test_dup_an_old_duplicate_seen_together_for_the_first_time_is_credited() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  dup_setup
  dup_first_together
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'credited	duplicate-definition	.*scratch_twin	\{"locations":\["lib/scratch/core/twin.c","lib/scratch/left/twin.c"\]\}	unchanged since base'
  debt_assert_contains "1 finding(s) beyond the baseline credited as old debt, 0 remaining"
}

test_dup_a_duplicate_in_an_edited_file_still_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  dup_setup
  dup_first_together
  debt_write "$DEBT_ROOT" "lib/scratch/left/twin.c" "$(twin_source scratch_twin)"$'\n'
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_not_contains $'credited\tduplicate-definition'
}

test_dup_a_duplicate_after_a_buck_change_still_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  dup_setup
  dup_first_together
  debt_write "$DEBT_ROOT" "lib/scratch/left/BUCK" "${TWIN_PACKAGE_BUCK}"$'\n'
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_not_contains $'credited\tduplicate-definition'
}

trap debt_clean_repo EXIT
CASES=(
  test_an_untouched_tree_passes_at_once
  test_files_outside_packages_and_outside_the_four_roots_touch_nothing
  test_an_uncommitted_edit_and_an_untracked_file_touch_their_packages
  test_a_committed_change_counts_and_a_later_base_hides_it
  test_a_name_with_letters_beyond_ascii_touches_its_package
  test_a_rename_touches_both_packages
  test_a_deleted_file_touches_its_package_and_a_deleted_package_touches_nothing
  test_a_nested_package_is_judged_with_its_parent_and_alone_when_only_it_changed
  test_a_changed_buck_file_touches_its_package
  test_usage_errors_exit_2
  test_each_missing_piece_exits_2_and_is_named
  test_nothing_touched_passes_even_without_a_toolchain
  test_a_whole_report_keeps_its_verdict
  test_code_1_with_an_empty_report_is_no_result
  test_code_1_with_counts_and_other_text_alone_is_no_result
  test_a_report_without_its_counts_is_no_result
  test_a_report_cut_in_the_middle_of_a_finding_is_no_result
  test_a_finding_that_is_missing_from_the_report_is_no_result
  test_code_0_with_a_finding_or_a_count_beyond_is_no_result
  test_a_tool_that_was_stopped_is_no_result
  test_a_disk_that_the_scans_filled_is_no_result
  test_a_result_that_cannot_be_printed_is_no_result
  test_the_same_cycle_at_the_base_is_credited
  test_a_cycle_that_the_base_does_not_have_fails
  test_a_cycle_not_only_through_unseen_callbacks_fails_even_when_the_base_has_it
  test_the_second_look_is_at_the_base_and_not_at_the_last_commit
  test_the_second_look_takes_the_scans_of_the_first_run_from_a_tool_that_can
  test_a_base_that_cannot_be_laid_out_is_no_result
  test_more_of_the_same_than_at_the_base_fails
  test_another_finding_beside_the_cycle_fails_whatever_the_base_has
  test_a_kept_address_that_the_base_has_too_is_credited_and_a_new_one_fails
  test_a_finding_of_another_rule_gets_no_second_look
  test_no_valid_result_at_the_base_is_no_result
  test_ratchet_a_new_target_including_an_old_header_finding_passes
  test_ratchet_a_new_finding_in_a_touched_header_still_fails
  test_ratchet_a_count_above_the_largest_baseline_count_fails
  test_ratchet_a_duplicate_definition_is_still_keyed_with_its_locations
  test_ratchet_a_change_that_adds_nothing_passes
  test_ratchet_a_plain_int_struct_member_fails_and_is_printed
  test_ratchet_a_source_that_does_not_scan_exits_2
  test_ratchet_the_same_member_in_the_baseline_passes
  test_cycles_a_cycle_that_only_the_narrow_view_has_is_not_of_the_change
  test_cycles_a_real_cycle_of_the_change_fails
  test_cycles_a_real_cycle_fails_when_the_callback_is_handed_on_in_a_struct
  test_cycles_a_real_cycle_beside_the_one_of_the_narrow_view_fails
  test_dup_a_duplicate_seen_in_part_is_credited
  test_dup_a_duplicate_with_a_new_location_fails
  test_dup_a_new_duplicate_name_fails
  test_dup_an_old_duplicate_seen_together_for_the_first_time_is_credited
  test_dup_a_duplicate_in_an_edited_file_still_fails
  test_dup_a_duplicate_after_a_buck_change_still_fails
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
  echo "test_debtcheck: $passed passed, $skipped skipped, $failed failed"
else
  echo "test_debtcheck: $passed passed, $failed failed"
fi
[ "$failed" -eq 0 ]
