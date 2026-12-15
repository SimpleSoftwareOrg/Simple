#!/usr/bin/env bash
# .github/ci/tool-tests.sh BASE: runs tools/tests, the tests of evlock, evborders, evlimits, debtcheck, tagtypedefs and wave5-check, when
# something they read differs from BASE: a file directly in tools/ or under tools/tests/, lib/mod/http/catalog/, the gate pin, or this script.
# (tools/wave5-check.sh judges the repository itself on every change.) Every test_*.py runs, each in its own process, all at
# once. A module that fails, or that runs no test, fails the step with its whole output. Needs git, python3 and the gate (setup.sh).
set -euo pipefail
base="$1"
cd "$(dirname "${BASH_SOURCE[0]}")/../.."

changed="$(git diff --name-only --no-renames "$base" HEAD)"
if ! grep -qE '^(gate|tools/[^/]+|tools/tests/.+|lib/mod/http/catalog/.+|\.github/ci/tool-tests\.sh)$' <<< "$changed"; then
  echo "tool tests: no checker and no test of one changed"
  exit 0
fi
start=$SECONDS
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
declare -A running
for file in tools/tests/test_*.py; do
  module="$(basename "$file" .py)"
  (cd tools/tests && exec python3 -B -m unittest "$module") > "$work/$module" 2>&1 &
  running[$module]=$!
done
failed=0
for module in "${!running[@]}"; do
  status=0
  wait "${running[$module]}" || status=$?
  if [ "$status" -ne 0 ] || ! grep -qE '^Ran [1-9][0-9]* tests?' "$work/$module"; then
    echo "tool tests: $module failed (exit $status)"
    cat "$work/$module"
    failed=1
  else
    echo "tool tests: $module: $(grep -E '^Ran ' "$work/$module")"
  fi
done
echo "tool tests in $((SECONDS - start)) s"
exit "$failed"
