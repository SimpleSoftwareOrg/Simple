#!/usr/bin/env bash
# .github/ci/test.sh MODE OUT PATTERN...: build and test PATTERN for toolchains//:linux_MODE on the runner. Run inside the worker image
# (in-image.sh). With CI_CACHE=on every action is looked up in the job's build cache first and its result uploaded (cache.sh wrote
# .buckconfig.local); otherwise every action runs with no cache (.github/ci/local.buckconfig). Everything but the test runs
# (<name>_results) builds first with all processors; the test runs then build $TEST_JOBS at a time, so a test's fixed 10 s limit is not
# spent waiting for a processor. Neither build asks for a cxx_test whose results run <name>__bin instead (cache-only mode, except san once the gate drops its twin there); any other cxx_test links in the first build. A build that failed on a download from the cache is built again by a fresh daemon, then once more with no
# cache (cache_off), so a bad cache costs time, never a verdict. Writes OUT.phases (seconds of each
# phase), OUT.listing (the --show-full-output listing of the second build) and OUT.actions (the action-end events of both builds, for
# timings.sh); Buck2's console goes to stderr. Exit status: that of the first build that failed.
set -uo pipefail
mode="$1" out="$2"
shift 2
flags=(--target-platforms "toolchains//:linux_$mode" --console simple)
[ "${CI_CACHE:-off}" = on ] || flags=(--config-file .github/ci/local.buckconfig "${flags[@]}")
cache_off() { # from here on no cache: a fresh daemon without cache.sh's .buckconfig.local, keeping [rbe] cache_only (the same targets)
  gate/tools/buck2 kill > /dev/null 2>&1 || true
  [ ! -f .buckconfig.local ] || mv .buckconfig.local .buckconfig.local.off
  flags=(--config-file .github/ci/local.buckconfig -c rbe.cache_only=true --target-platforms "toolchains//:linux_$mode" --console simple)
}
code=0
: > "$out.actions"
actions() { gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' >> "$out.actions" || true; }
build() { # build LISTING ARG...: buck2 build ARG... with stdout to LISTING; once more if it failed on a download from the cache
  local listing="$1" status try
  shift
  for try in 1 2 3; do
    status=0
    gate/tools/buck2 build "${flags[@]}" "$@" > "$listing" 2> "$out.try" || status=$?
    cat "$out.try" >&2
    if [ "$status" = 0 ] || [ "$try" = 3 ] || ! grep -q -E 'materialize_inputs_failed|Error downloading digest' "$out.try"; then break; fi
    actions
    if [ "$try" = 1 ]; then
      echo "test.sh: a download from the build cache failed (exit $status); building again" | tee -a "$out.retries" >&2
      gate/tools/buck2 kill > /dev/null 2>&1 || true
    else
      echo "test.sh: a download from the build cache failed again (exit $status); building with no cache" | tee -a "$out.retries" >&2
      cache_off
    fi
  done
  return "$status"
}
start=$SECONDS
mapfile -t targets < <(gate/tools/buck2 cquery "set($*)" "${flags[@]}" 2> /dev/null | sed -E 's/ \(.*//' |
  awk '{ name[NR] = $0; seen[$0] = 1 } END { for (i = 1; i <= NR; i++) if (!((name[i] "__bin") in seen)) print name[i] }')
mapfile -t builds < <(printf '%s\n' "${targets[@]}" | grep -v -e '_results$' -e '^$')
if [ "${#builds[@]}" -gt 0 ]; then
  build /dev/null --skip-incompatible-targets "${builds[@]}" || code=$?
  actions
fi
built=$SECONDS
# A cxx_test's own link is never uploaded, so where <name>__bin exists asking for the cxx_test would link every test once more.
if [ "${#targets[@]}" -gt 0 ]; then set -- --skip-incompatible-targets "${targets[@]}"; fi
build "$out.listing" -j "$TEST_JOBS" --show-full-output "$@" || { status=$?; [ "$code" != 0 ] || code=$status; }
tested=$SECONDS
actions
gate/tools/buck2 kill > /dev/null 2>&1 || true
echo "phases: build $((built - start)) s, test runs $((tested - built)) s, event log $((SECONDS - tested)) s" | tee "$out.phases" >&2
exit "$code"
