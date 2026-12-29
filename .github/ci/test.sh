#!/usr/bin/env bash
# .github/ci/test.sh MODE OUT PATTERN...: build and test PATTERN for toolchains//:linux_MODE on the runner, every action run there
# (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Everything but the test runs
# (<name>_results) builds first with all processors; the test runs then build $TEST_JOBS at a time, so a test's fixed 10 s limit is not
# spent waiting for a processor. PATTERN is a package or a target; a target that MODE cannot build is skipped, as it is in a package.
# Writes OUT.phases (seconds of each phase), OUT.listing (the --show-full-output listing of the second build) and OUT.actions (the
# action-end events of both builds, for timings.sh); Buck2's console goes to stderr. Exit status: that of the first build that failed.
set -uo pipefail
mode="$1" out="$2"
shift 2
flags=(--config-file .github/ci/local.buckconfig --target-platforms "toolchains//:linux_$mode" --console simple)
code=0
: > "$out.actions"
actions() { gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' >> "$out.actions" || true; }
start=$SECONDS
mapfile -t builds < <(gate/tools/buck2 cquery "set($*)" "${flags[@]}" 2> /dev/null | sed -E 's/ \(.*//' | grep -v -e '_results$' -e '^$')
if [ "${#builds[@]}" -gt 0 ]; then
  gate/tools/buck2 build "${flags[@]}" --skip-incompatible-targets "${builds[@]}" > /dev/null || code=$?
  actions
fi
built=$SECONDS
gate/tools/buck2 build "${flags[@]}" -j "$TEST_JOBS" --skip-incompatible-targets --show-full-output "$@" > "$out.listing" || { status=$?; [ "$code" != 0 ] || code=$status; }
tested=$SECONDS
actions
gate/tools/buck2 kill > /dev/null 2>&1 || true
echo "phases: build $((built - start)) s, test runs $((tested - built)) s, event log $((SECONDS - tested)) s" | tee "$out.phases" >&2
exit "$code"
