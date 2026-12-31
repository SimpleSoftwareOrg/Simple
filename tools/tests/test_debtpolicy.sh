#!/usr/bin/env bash
# Tests of tools/debtpolicy.sh and what tools/debtcheck.sh makes of callbacks.toml.
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)/debt_test_lib.sh"

POLICY_HEADER=$'#ifndef LIB_SCRATCH_SCRATCH_H\n#define LIB_SCRATCH_SCRATCH_H\n\n#include <stdint.h>\n\nstruct scratch_port {\n    uint32_t (*read)(uint32_t at);\n    uint32_t (*size)(void);\n};\n\nuint32_t scratch_first(const struct scratch_port *port) __attribute__((warn_unused_result));\n\n#endif\n'
CALLS_READ=$'#include "lib/scratch/scratch.h"\n\nuint32_t scratch_first(const struct scratch_port *port)\n{\n    return port->read(0u);\n}\n'
CALLS_BOTH="${CALLS_READ/port->read(0u)/port->read(port->size())}"
CALLS_NONE="${CALLS_READ/port->read(0u)/port == 0 ? 0u : 1u}"
CALLS_MUTABLE="${CALLS_READ/    return port->read(0u);/    struct scratch_port mine = *port;$'\n'    return mine.read(0u);}"

declared() {
  local target="//lib/scratch:scratch"
  if [ "${1:-}" = "--target" ]; then target="$2"; shift 2; fi
  printf '[module."%s"]\ncallbacks = [\n' "$target"
  local name
  for name in "$@"; do
    printf '    "%s",\n' "$name"
  done
  printf ']\n'
}

run_policy() {
  local text="$1" pkg="${2:-lib/scratch}"
  debt_write "$DEBT_ROOT" "lib/scratch/callbacks.toml" "$text"
  debt_rc=0
  debt_out="$(cd "$DEBT_ROOT" && bash "$DEBTPOLICY_SCRIPT" "$pkg" 2>&1)" || debt_rc=$?
}

test_the_tables_of_the_packages_below_are_printed_without_comments() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_commit_base
  local table
  table="$(declared scratch_port.read scratch_port.size)"$'\n'
  run_policy $'# why\n\n'"$table" "lib"
  [ "$debt_rc" = 0 ] && [ "$debt_out"$'\n' = "$table" ] || debt_fail "rc=$debt_rc out='$debt_out'"
}

test_what_is_no_declaration_of_this_package_is_refused() {
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_commit_base
  local table
  table="$(declared scratch_port.read)"$'\n'
  local bad_inputs=(
    "$(declared 'scratch_port.*')"$'\n'
    "$(declared scratch_port)"$'\n'
    "$(declared b.b a.a)"$'\n'
    "$(declared a.a a.a)"$'\n'
    "$(declared)"$'\n'
    "$(declared --target //lib/other:other a.a)"$'\n'
    "$(declared --target //lib/scratch/below:below a.a)"$'\n'
    $'[global]\nallow_unions = ["//lib/scratch:scratch"]\n'
    "${table}"$'discardable = []\n'
    "${table:0:${#table}-2}"
    "${table/callbacks/discardable}"
    "${table/]$'\n'call/]$'\n'allow_builtins = []$'\n'call}"
  )
  local text
  for text in "${bad_inputs[@]}"; do
    run_policy "$text"
    [ "$debt_rc" = 2 ] || debt_fail "expected rc=2, got $debt_rc for '$text': $debt_out"
    debt_assert_contains "debtpolicy: lib/scratch/callbacks.toml:"
  done
}

declared_verdict() {
  local source="$1"; shift
  debt_new_repo
  debt_write "$DEBT_ROOT" "lib/scratch/BUCK" "$DEBT_BUCK"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.h" "$POLICY_HEADER"
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$CALLS_NONE"
  debt_commit_base
  debt_write_baseline "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" lib/scratch
  debt_write "$DEBT_ROOT" "lib/scratch/scratch.c" "$source"
  if [ "$#" -gt 0 ]; then
    debt_write "$DEBT_ROOT" "lib/scratch/callbacks.toml" "$(declared "$@")"$'\n'
  fi
  debt_run_tc "$DEBT_ROOT" "$DEBT_SCRATCH/baseline.tsv" base
}

assert_red_policy() {
  local pattern="$1"
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex "remaining	$pattern"
  debt_assert_contains " 1 remaining"
}

test_a_call_through_a_declared_port_passes() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  declared_verdict "$CALLS_READ" scratch_port.read
  [ "$debt_rc" = 0 ] || debt_fail "rc=$debt_rc: $debt_out"
}

test_a_call_that_nobody_declared_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  declared_verdict "$CALLS_READ"
  assert_red_policy 'fnptr-not-constant	.*scratch_port\.read'
}

test_a_second_port_beside_a_declared_one_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  declared_verdict "$CALLS_BOTH" scratch_port.read
  assert_red_policy 'fnptr-not-constant	.*scratch_port\.size'
}

test_a_name_that_no_call_uses_fails() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  declared_verdict "$CALLS_READ" scratch_port.read scratch_port.size
  assert_red_policy 'stale-callback	.*scratch_port\.size'
}

test_a_declaration_does_not_cover_a_pointer_that_can_change() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  declared_verdict "$CALLS_MUTABLE" scratch_port.read
  [ "$debt_rc" = 1 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_regex 'remaining	fnptr-not-constant	.*"source":"mutable"'
}

test_a_name_that_the_target_does_not_define_is_no_result() {
  [ "$HAVE_TOOLCHAIN" = 1 ] || return 77
  declared_verdict "$CALLS_READ" scratch_port.write
  [ "$debt_rc" = 2 ] || debt_fail "rc=$debt_rc: $debt_out"
  debt_assert_contains "scratch_port.write, which none of its units defines"
}

trap debt_clean_repo EXIT
CASES=(
  test_the_tables_of_the_packages_below_are_printed_without_comments
  test_what_is_no_declaration_of_this_package_is_refused
  test_a_call_through_a_declared_port_passes
  test_a_call_that_nobody_declared_fails
  test_a_second_port_beside_a_declared_one_fails
  test_a_name_that_no_call_uses_fails
  test_a_declaration_does_not_cover_a_pointer_that_can_change
  test_a_name_that_the_target_does_not_define_is_no_result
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
  echo "test_debtpolicy: $passed passed, $skipped skipped, $failed failed"
else
  echo "test_debtpolicy: $passed passed, $failed failed"
fi
[ "$failed" -eq 0 ]
