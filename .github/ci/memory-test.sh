#!/usr/bin/env bash
# .github/ci/memory-test.sh: what `facts.sh memory` runs and calls green, with stand-ins for plan.sh, in-image.sh and Buck2: the tests of its part and of no
# other, without those that reach a shared object or a library that is not for MemorySanitizer; a test that fails is red unless memory-left.txt names it and it ran out of its time, and
# so are a build that stops, a part that does not exist and a run without any result.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0 cases=0
ci="$work/ci"
mkdir -p "$ci" "$work/out"
cp "$here/facts.sh" "$here/results.sh" "$here/memory.jq" "$ci/"
: > "$ci/timings.tsv"
cat > "$ci/plan.sh" << 'PLAN'
#!/usr/bin/env bash
[ "$1" = 1,23 ] || exit 9
echo '{"include": [{"mode": "release", "shard": 2, "packages": "simple//wrong:"}, {"mode": "san", "shard": 2, "packages": "simple//a: simple//b:"},
  {"mode": "san", "shard": 3, "packages": "simple//c:"}, {"mode": "san", "shard": 4, "packages": "simple//empty:"}]}'
PLAN
# the stand-in for the image: the query gives the graph, the build writes down its targets and lists the results that a case has laid out
cat > "$ci/in-image.sh" << 'IMAGE'
#!/usr/bin/env bash
case " $* " in
  *" uquery "*) cat "$WORK/graph" ;;
  *" build "*) [ "${FUZZ_NAMES_ONLY-unset}" = "" ] || exit 9
    printf '%s\n' "$@" | grep '^simple//' > "$WORK/asked"
    while read -r target; do [ ! -f "$WORK/out/${target##*:}" ] || echo "$target $WORK/out/${target##*:}"; done < "$WORK/asked"
    exit "$(cat "$WORK/ends")" ;;
esac
IMAGE
chmod +x "$ci"/*.sh
library() { echo "\"simple//$1\": {\"buck.type\": \"$2\", \"buck.deps\": [$3], \"target_compatible_with\": $4}"; } # library NAME KIND DEPS FOR
tested() { library "$1" cxx_test "$2" '[]'; echo ,; library "$1_results" ctest_results "\"simple//$1\"" '[]'; } # tested NAME DEPS
not_msan='{"__type": "selector", "entries": {"DEFAULT": [], "toolchains//:msan": ["toolchains//:never"]}}'
{ echo '{'; library a:lib cxx_library '"toolchains//:cxx"' '[]'; echo ,; library a:file shared_object '"simple//a:lib"' '[]'; echo ,
  library a:bytes cxx_library '"simple//a:file (one#2)"' '[]'; echo ,; library c:screen cxx_library '' "$not_msan"; echo ,
  tested a:plain '"simple//a:lib"'; echo ,; tested a:loads '"simple//a:bytes"'; echo ,; tested b:slow '"simple//a:lib"'; echo ,
  tested b:shows '"simple//c:screen"'; echo ,; tested c:other '"simple//a:lib"'; echo '}'; } > "$work/graph"
held='simple//b:slow_results slow/long  a made up reason'
ended() { # ended TEST STATUS [REASON]: the results of a test program with one test
  echo "{\"asserts\":1,\"id\":\"${1%_results}/long\",\"reason\":\"${3:-}\",\"status\":\"$2\"}"; echo "{\"summary\":{\"passed\":0,\"total\":1}}"
}
anew() { rm -f "$work"/out/* "$work/asked"; echo 0 > "$work/ends"; echo "$held" > "$ci/memory-left.txt"
  local name
  for name in plain slow other; do ended "${name}_results" pass > "$work/out/${name}_results"; done; }
expect() { # expect WHAT CODE ASKED [PART]: ASKED is the names of the tests it builds; the case starts anew after it
  local code=0 asked
  cases=$((cases + 1))
  WORK="$work" "$ci/facts.sh" memory "$work/said" "${4:-2}" > "$work/log" 2>&1 || code=$?
  asked="$(sed 's/.*://' "$work/asked" 2> /dev/null | paste -sd' ')"
  if [ "$code $asked" != "$2 $3" ]; then echo "memory-test: $1: exit $code, asked for '$asked'"; sed 's/^/  | /' "$work/log"; fail=1; fi
  anew
}
anew
expect "the tests of the part, without the two that this mode cannot build" 0 "plain_results slow_results"
expect "another part" 0 "other_results" 3
ended plain_results fail > "$work/out/plain_results"
expect "a test that fails" 1 "plain_results slow_results"
ended slow_results fail "timeout after 120 s" > "$work/out/slow_results"
expect "a test of the list that runs out of its time" 0 "plain_results slow_results"
ended plain_results fail "timeout after 120 s" > "$work/out/plain_results"
expect "another test that runs out of its time" 1 "plain_results slow_results"
ended slow_results fail "1 of 3 checks failed" > "$work/out/slow_results"
expect "a test of the list that fails in another way" 1 "plain_results slow_results"
echo "simple//b:slow_results slow/longer  a made up reason" >> "$ci/memory-left.txt"
expect "a row whose test is gone" 1 "plain_results slow_results"
echo "simple//b:gone_results gone/long  a made up reason" >> "$ci/memory-left.txt"
expect "a row whose target is gone" 1 "plain_results slow_results"
echo "simple//c:other_results other/longer  a made up reason" >> "$ci/memory-left.txt"
expect "a row of another part is not looked at" 0 "plain_results slow_results"
echo 3 > "$work/ends"
expect "a build that stops" 3 "plain_results slow_results"
rm -f "$work"/out/*
expect "no result of any test" 1 "plain_results slow_results"
expect "a part without a test" 1 "" 4
expect "a part that does not exist" 1 "" 24
expect "a part that is no number" 1 "" two
[ "$fail" = 0 ] && echo "memory-test: $cases cases ok"
exit "$fail"
