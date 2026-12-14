#!/usr/bin/env bash
# .github/ci/twins.sh: with the build cache, CI runs each c_test's <name>__bin (the gate's c_test declares it in cache-only mode, a
# cxx_binary whose link may go to the cache) and never the cxx_test <name> itself. Fails unless every cxx_test of simple//... has its
# <name>__bin and the two have the same srcs, deps, compiler_flags, linker_flags and target_compatible_with, as declared (unconfigured, by
# uquery), so the binary CI tests is the test's binary. Needs $BUCK2 (setup.sh).
set -euo pipefail
attributes='^(buck\.type|srcs|deps|compiler_flags|linker_flags|target_compatible_with)$'
json="$("$BUCK2" uquery -c rbe.cache_only=true --json --output-attribute "$attributes" 'kind("^cxx_(test|binary)$", simple//...)' 2> /dev/null)"
"$BUCK2" kill > /dev/null 2>&1 || true
jq -r '. as $all
  | [to_entries[] | select(.value["buck.type"] == "cxx_test") | .key] as $tests
  | ($tests | length) as $count
  | [$tests[] | . as $test | ($test + "__bin") as $twin
      | if $all[$twin] == null then "twins: \($test) has no \($twin)"
        elif ($all[$twin] | del(.["buck.type"])) != ($all[$test] | del(.["buck.type"])) then "twins: \($twin) differs from \($test)"
        else empty end] as $bad
  | if ($bad | length) == 0 then "twins: \($count) tests, each with an identical __bin"
    else ($bad[0:50][]), "twins: \($bad | length) of \($count) tests have no identical __bin" end' <<< "$json" | tee /dev/stderr \
  | tail -n 1 | grep -q 'each with an identical __bin'
