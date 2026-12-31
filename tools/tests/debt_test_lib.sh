# Shared helpers for tools/tests/test_debtcheck.sh, test_debtlists.sh, test_debtpolicy.sh and test_house.sh.

TESTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
TOOLS_DIR="$(cd "$TESTS_DIR/.." && pwd -P)"
DEBTCHECK_SCRIPT="$TOOLS_DIR/debtcheck.sh"
DEBTPOLICY_SCRIPT="$TOOLS_DIR/debtpolicy.sh"
HOUSE_SCRIPT="$TOOLS_DIR/house.sh"

GATE_DIR="${RIGOR_GATE_DIR:-/data/simple-cache/gate-debt}"
CLANG_BIN="${RIGOR_CLANG:-/data/simple-cache/gate-tc/llvm/bin/clang-19}"
SYSROOT_DIR="${RIGOR_SYSROOT:-/data/simple-cache/gate-tc/sysroot}"

HAVE_TOOLCHAIN=0
if [ -f "$GATE_DIR/tools/debt.sh" ] && [ -f "$CLANG_BIN" ] && [ -d "$SYSROOT_DIR" ]; then
  HAVE_TOOLCHAIN=1
fi

DEBT_BUCK='load("@gate//rules:c.bzl", "c_library")

c_library(
    name = "scratch",
    srcs = ["scratch.c"],
    headers = ["scratch.h"],
    deps = [],
    visibility = ["PUBLIC"],
)
'

DEBT_HEADER='#ifndef LIB_SCRATCH_SCRATCH_H
#define LIB_SCRATCH_SCRATCH_H

#include <stdint.h>

struct scratch_state {
    uint32_t total;
};

uint32_t scratch_total(const struct scratch_state *state) __attribute__((warn_unused_result));

#endif
'

DEBT_SOURCE='#include "lib/scratch/scratch.h"

uint32_t scratch_total(const struct scratch_state *state)
{
    return state->total;
}
'

debt_count() {
  local rule="$1" beyond="$2" total="${3:-$2}"
  printf 'count\t%s\t%s findings, %s beyond the baseline' "$rule" "$total" "$beyond"
}

debt_write() {
  local base="$1" rel="$2" content="$3"
  local full="$base/$rel"
  mkdir -p "$(dirname "$full")"
  printf '%s' "$content" > "$full"
}

debt_git() {
  local root="$1"
  shift
  GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 \
    GIT_AUTHOR_NAME=fixture GIT_AUTHOR_EMAIL=fixture@example.invalid \
    GIT_COMMITTER_NAME=fixture GIT_COMMITTER_EMAIL=fixture@example.invalid \
    git -C "$root" "$@"
}

debt_new_repo() {
  DEBT_SCRATCH="$(mktemp -d "${TMPDIR:-/tmp}/debt-test.XXXXXX")"
  DEBT_ROOT="$DEBT_SCRATCH/repo"
  mkdir -p "$DEBT_ROOT"
  debt_scopes apps lib
}

debt_scopes() { # debt_scopes CHECKED EXEMPT: the folders of the rules of the house, one of each
  debt_write "$DEBT_ROOT" "tools/evscopes.toml" $'[limits]\nchecked = ["'"$1"$'"]\nexempt = ["'"$2"$'"]\n'
}

debt_commit_base() {
  debt_git "$DEBT_ROOT" init -q -b base
  debt_git "$DEBT_ROOT" add -A
  debt_git "$DEBT_ROOT" commit -q -m base
}

debt_clean_repo() {
  if [ -n "${DEBT_SCRATCH:-}" ] && [ -d "$DEBT_SCRATCH" ]; then
    rm -rf -- "$DEBT_SCRATCH"
  fi
  DEBT_SCRATCH=""
}

debt_setup_standin() {
  debt_write "$DEBT_SCRATCH" "gate/out/release/rigor" $'#!/bin/sh\n'
  debt_write "$DEBT_SCRATCH" "clang" $'#!/bin/sh\n'
  chmod 755 "$DEBT_SCRATCH/gate/out/release/rigor" "$DEBT_SCRATCH/clang"
  mkdir -p "$DEBT_SCRATCH/sysroot"
}

debt_run_check() {
  local cwd="$1"
  shift
  local env_args=()
  while [ "$#" -gt 0 ] && [ "$1" != "--" ]; do
    env_args+=("$1")
    shift
  done
  [ "${1:-}" != "--" ] || shift
  debt_rc=0
  (cd "$cwd" && env "${env_args[@]}" bash "$DEBTCHECK_SCRIPT" "$@") > "$DEBT_SCRATCH/run.out" 2>&1 || debt_rc=$?
  debt_out="$(cat "$DEBT_SCRATCH/run.out")"
}

debt_run_no_tc() {
  local cwd="$1"
  shift
  debt_run_check "$cwd" \
    "RIGOR_GATE_DIR=/nonexistent-gate" \
    "RIGOR_CLANG=/nonexistent-clang" \
    "RIGOR_SYSROOT=/nonexistent-sysroot" \
    "DEBTCHECK_BASELINE=/nonexistent-baseline.tsv" \
    -- "$@"
}

debt_run_standin() {
  local cwd="$1"
  shift
  debt_run_check "$cwd" \
    "RIGOR_GATE_DIR=$DEBT_SCRATCH/gate" \
    "RIGOR_CLANG=$DEBT_SCRATCH/clang" \
    "RIGOR_SYSROOT=$DEBT_SCRATCH/sysroot" \
    "DEBTCHECK_BASELINE=$DEBT_SCRATCH/baseline.tsv" \
    -- "$@"
}

debt_run_tc() {
  local cwd="$1" baseline="$2"
  shift 2
  debt_run_check "$cwd" \
    "RIGOR_GATE_DIR=$GATE_DIR" \
    "RIGOR_CLANG=$CLANG_BIN" \
    "RIGOR_SYSROOT=$SYSROOT_DIR" \
    "DEBTCHECK_BASELINE=$baseline" \
    -- "$@"
}

debt_write_baseline() {
  local cwd="$1" baseline="$2" code=0
  shift 2
  rm -f -- "$baseline"
  (cd "$cwd" && env "RIGOR_GATE_DIR=$GATE_DIR" "RIGOR_CLANG=$CLANG_BIN" "RIGOR_SYSROOT=$SYSROOT_DIR" \
    bash "$GATE_DIR/tools/debt.sh" --cell simple --write-baseline "$baseline" "$@") > "$DEBT_SCRATCH/baseline.out" 2>&1 || code=$?
  { [ "$code" -le 1 ] && [ -f "$baseline" ]; } || debt_fail "debt.sh wrote no baseline (exit $code): $(tail -n 2 "$DEBT_SCRATCH/baseline.out")"
}

debt_touched() {
  sed -nE 's/.*package\(s\) touched against [^:]+: (.*)/\1/p' <<< "$debt_out" | tail -n 1
}

debt_fail() {
  echo "FAIL: $current_case: $*" >&2
  exit 1
}

debt_assert_contains() {
  local needle="$1"
  [[ "$debt_out" == *"$needle"* ]] || debt_fail "missing '$needle' in output:\n$debt_out"
}

debt_assert_not_contains() {
  local needle="$1"
  [[ "$debt_out" != *"$needle"* ]] || debt_fail "unexpected '$needle' in output:\n$debt_out"
}

debt_assert_regex() {
  local pattern="$1"
  grep -qE -- "$pattern" <<< "$debt_out" || debt_fail "missing regex '$pattern' in output:\n$debt_out"
}

debt_assert_invalid() {
  local words="$1"
  [ "$debt_rc" = 2 ] || debt_fail "expected rc=2, got $debt_rc:\n$debt_out"
  debt_assert_contains "$words"
  debt_assert_not_contains "no finding beyond the baseline"
}
