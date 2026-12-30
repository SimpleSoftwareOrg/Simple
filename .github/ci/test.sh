#!/usr/bin/env bash
# .github/ci/test.sh MODE OUT PATTERN...: build and test PATTERN for toolchains//:linux_MODE on the runner, every action run there
# (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Everything but the test runs
# (<name>_results) builds first with all processors; the test runs then build $TEST_JOBS at a time. A test's fixed 10 s do not
# count the time it waits for a processor (gate/docs/ctest.md, "Time limits"), but the processors share cores and memory: beside two others a
# test computes slower. With three at a time a case of posting_others_system_test ran out of its 10 s on 30 December 2026 (#2352). The audits of the test programs (<name>_results[needed]: gate/rules/needed.bzl) have no such limit and build first,
# too: beside the test runs, $TEST_JOBS at a time, they took up to three quarters of that time (docs/ci.md, "Shards by time"). PATTERN is a package or a target; a target that MODE cannot build is skipped, as it is in a package.
# With TEST_REPORTS=off (ci.yml: a run that tests only what a change reaches) the gate's reports about the code (<name>_facts, <name>_structure) are not
# built: no test reads them, the ratchet in checks-debt scans the changed packages itself, and a full run of main builds them all (docs/ci.md).
# Writes OUT.phases (seconds of each phase), OUT.listing (the --show-full-output listing of the second build) and OUT.actions (the
# action-end events of both builds, for timings.sh); Buck2's console goes to stderr. When Buck2 cannot list what to build first, all is built in
# the second build, with a warning on stdout and no red. Exit status: that of the first build that failed.
set -uo pipefail
mode="$1" out="$2"
shift 2
flags=(--config-file .github/ci/local.buckconfig --target-platforms "toolchains//:linux_$mode" --console simple)
code=0
: > "$out.actions"
actions() { gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' >> "$out.actions" || true; }
start=$SECONDS
# %Ss is the set of all PATTERNs, which stay words of their own: in one word they can be more than the 131,071 bytes that Linux takes.
builds=() wanted=("$@") query="%Ss"
[ "${TEST_REPORTS:-}" != off ] || query="%Ss except kind('^(c_facts|c_san_facts|c_structure_rule)\$', %Ss)"
if gate/tools/buck2 cquery "$query" "${flags[@]}" "$@" > "$out.query" 2> "$out.query.err"; then
  mapfile -t builds < <(sed -E 's/ \(.*//' "$out.query" | grep -v -e '_results$' -e '^$')
  if [ "${TEST_REPORTS:-}" = off ]; then
    mapfile -t wanted < <(sed -E 's/ \(.*//' "$out.query" | grep -v '^$')
    left="$(printf '%s\n' "${builds[@]}" | grep -c -E '_(facts|facts_san|structure)$' || true)"
    [ "$left" = 0 ] || echo "::warning title=The $mode job builds reports that no test reads::$left targets are named like the gate's reports and are of another kind than .github/ci/test.sh leaves out: was a rule renamed?"
  fi
  # The audits, by the attribute that makes a test have one. Without this list they run beside the tests, as part of them.
  if gate/tools/buck2 cquery "attrfilter(audit_needed, True, %Ss)" "${flags[@]}" "$@" > "$out.query" 2> "$out.query.err"; then
    mapfile -t -O "${#builds[@]}" builds < <(sed -E 's/ \(.*//; /^$/d; s/$/[needed]/' "$out.query")
  else
    echo "::warning title=The $mode job audits beside its tests::Buck2 could not list the audits (.github/ci/test.sh); its last words are in the log of this step."
    tail -n 20 "$out.query.err" | sed 's/^/cquery: /'
  fi
else
  # The verdict stays right without the list, but then everything compiles beside the tests: slower, and on their 10 s.
  echo "::warning title=The $mode job compiles beside its tests::Buck2 could not list what to build first (.github/ci/test.sh); its last words are in the log of this step."
  tail -n 20 "$out.query.err" | sed 's/^/cquery: /'
fi
if [ "${#builds[@]}" -gt 0 ]; then
  "$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --skip-incompatible-targets "${builds[@]}" > /dev/null || code=$?
  actions
fi
built=$SECONDS
"$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" -j "$TEST_JOBS" --skip-incompatible-targets --show-full-output "${wanted[@]}" > "$out.listing" || { status=$?; [ "$code" != 0 ] || code=$status; }
tested=$SECONDS
actions
gate/tools/buck2 kill > /dev/null 2>&1 || true
echo "phases: build $((built - start)) s, test runs $((tested - built)) s, event log $((SECONDS - tested)) s" | tee "$out.phases" >&2
exit "$code"
