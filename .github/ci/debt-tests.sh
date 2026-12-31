#!/usr/bin/env bash
# .github/ci/debt-tests.sh: the tests of tools/debtcheck.sh, tools/debtpolicy.sh, tools/house.sh, tools/evlock.sh and tools/wave5-check.sh with the
# gate and the compiler that debt-tools.sh fetched (RIGOR_GATE_DIR, RIGOR_CLANG, RIGOR_SYSROOT, RIGOR_MBEDTLS). tool-tests.sh runs them too, but in a
# job without a compiler, where many of their cases say "skipped". So here a skipped case is red: a test is green only when it ends with 0 and its
# last line is "test_x: N passed, 0 failed".
# They run side by side. Run from the root of Simple.
set -euo pipefail
work="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/debt-tests.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
tests=(test_debtcheck test_debtpolicy test_house test_evlock test_wave5_check) running=() red=0
for name in "${tests[@]}"; do
  timeout -k 10 600 bash "tools/tests/$name.sh" > "$work/$name" 2>&1 < /dev/null &
  running+=("$!")
done
for at in "${!tests[@]}"; do
  name="${tests[at]}" code=0
  wait "${running[at]}" || code=$?
  last="$(awk 'NF { line = $0 } END { print line }' "$work/$name")"
  if [ "$code" = 0 ] && [[ "$last" =~ ^$name:\ [1-9][0-9]*\ passed,\ 0\ failed$ ]]; then
    echo "debt tests: $last"
  else
    cat "$work/$name"
    echo "debt tests: $name is red (exit $code): every case must run and pass here"
    red=1
  fi
done
exit "$red"
