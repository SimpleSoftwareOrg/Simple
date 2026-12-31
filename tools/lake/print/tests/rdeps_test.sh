#!/usr/bin/env bash
# Only tools/lake and the tests of tools/e2e/app depend on the lake's code, and no other BUCK file names it. Needs Buck2, so it is run by hand:
#   bash tools/lake/print/tests/rdeps_test.sh
set -euo pipefail
export LC_ALL=C GIT_DIR=/nonexistent-for-buck2-identity
cd "$(dirname "${BASH_SOURCE[0]}")/../../../.."
fail() { echo "rdeps_test: $*" >&2; exit 1; }
for package in tools/lake/print tools/lake/parquet; do [ -f "$package/README.md" ] || fail "$package has no README.md"; done
naming="$(find . \( -name buck-out -o -name .git -o -path ./tools/lake \) -prune -o -name BUCK -type f -exec grep -lF tools/lake {} + | sort)"
[ "$naming" = ./tools/e2e/app/BUCK ] || fail "other BUCK files than the one of tools/e2e/app name the lake: $naming"
targets="$(timeout 600 gate/tools/buck2 cquery 'rdeps(//..., //tools/lake/...)' --target-platforms toolchains//:linux_release --console simple)" ||
  fail "Buck2 did not answer"
targets="$(awk 'NF { print $1 }' <<< "$targets")"
grep -q '//tools/lake/print:print$' <<< "$targets" || fail "the answer of Buck2 has not the lake itself"
outside="$(grep -vE '//(tools/lake/|tools/e2e/app:)' <<< "$targets" || true)"
[ -z "$outside" ] || fail "these depend on the lake: $outside"
echo "rdeps_test: $(wc -l <<< "$targets") targets, ok"
