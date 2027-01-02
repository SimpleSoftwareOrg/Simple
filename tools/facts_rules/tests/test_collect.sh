#!/usr/bin/env bash
# tools/facts_rules/tests/test_collect.sh: what .github/ci/facts.sh takes from the test jobs of a full run and how it joins it, with made-up facts.
# reads: .github/ci/facts.sh tools/facts_rules
set -euo pipefail
export LC_ALL=C
program="$(cd "$(dirname "$0")/../../../.github/ci" && pwd)/facts.sh"
work="$(mktemp -d "${TMPDIR:-/tmp}/collect.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
cd "$work"
passed=0 failed=0
same() { # same NAME WANT HAVE
  if [ "$2" = "$3" ]; then passed=$((passed + 1)); else failed=$((failed + 1)); printf 'test_collect: %s: want\n%s\nhave\n%s\n' "$1" "$2" "$3"; fi
}
ends() { # ends NAME CODE WORDS COMMAND...: the exit status, and words that it says
  local name="$1" code="$2" words="$3" said have=0
  shift 3
  said="$("$@" 2>&1)" || have=$?
  [[ "$said" == *"$words"* ]] || have="$have without '$words': $said"
  same "$name" "$code" "$have"
}
made() { # made PATH TEXT: a file as Buck2 leaves it
  mkdir -p "$(dirname "$1")"
  printf '%s\n' "$2" > "$1"
}
made buck-out/a/__x_facts__/facts.json '{"label":"//a:x"}'
made buck-out/b/__y_facts__/facts.json '{"label":"//b:y"}'
made buck-out/b/__posting_facts__/libposting_facts.a 'a library of that name'
made buck-out/b/__y_test_results__/results.json '{}'
cat > one.listing <<E2
simple//a:x_facts $work/buck-out/a/__x_facts__/facts.json
simple//b:posting_facts $work/buck-out/b/__posting_facts__/libposting_facts.a
simple//b:y_test_results $work/buck-out/b/__y_test_results__/results.json
E2
cat > two.listing <<E2
simple//a:x_facts buck-out/a/__x_facts__/facts.json
simple//b:y_facts buck-out/b/__y_facts__/facts.json
E2
ends "a job with one module of facts, a library named like facts and a test" 0 'facts: 1 modules' "$program" pack one.listing left/facts-1
ends "a job with two" 0 'facts: 2 modules' "$program" pack two.listing left/facts-2
ends "two jobs" 0 'facts: 2 modules from 2 test jobs' "$program" join left out
same "each module once, in the order of the jobs" 'simple//a:x_facts simple//b:y_facts' "$(cut -d' ' -f1 out/listing | paste -sd' ')"
same "its facts are there" '{"label":"//a:x"} {"label":"//b:y"}' "$(cut -d' ' -f2 out/listing | xargs cat | paste -sd' ')"
mkdir empty
ends "no job left facts" 1 'no test job has left facts' "$program" join empty out-empty
: > none.listing
ends "a job without facts" 0 'facts: 0 modules' "$program" pack none.listing bare/facts-1
ends "only such jobs" 1 'hold no facts' "$program" join bare out-bare
echo 'simple//a:z_facts buck-out/a/__z_facts__/facts.json' > gone.listing
ends "a file that is gone" 2 'facts.json' "$program" pack gone.listing gone
mkdir -p cut/facts-1
head -c 60 left/facts-2/facts.tar.zst > cut/facts-1/facts.tar.zst
"$program" join cut out-cut > cut.log 2>&1 && same "an archive that is cut short" red green || same "an archive that is cut short" red red
ends "a word too few" 2 'usage' "$program" join left
# threads: facts.sh beside a stand-in for the image, which names the tests and leaves what each one said
mkdir ci
cp "$program" "$(dirname "$program")/results.sh" ci/
: > ci/quarantine.txt
cat > ci/in-image.sh <<'E2'
#!/usr/bin/env bash
case "$*" in
  *uquery*) cat named; exit "$(cat query-code)" ;;
  *) cp made "$3.listing"; exit "$(cat build-code)" ;;
esac
E2
chmod +x ci/in-image.sh
made good.jsonl '{"id":"s/a","status":"pass"}
{"summary":{"passed":1,"total":1}}'
made bad.jsonl '{"id":"s/b","status":"fail","reason":"data race"}
{"summary":{"passed":0,"total":1}}'
tried() { # tried NAMED MADE QUERY-CODE BUILD-CODE
  printf "$1" > named; printf "$2" > made; echo "$3" > query-code; echo "$4" > build-code
  ci/facts.sh threads "$work/run"
}
both='simple//a:x_results\nsimple//a:y_results\n'
ends "two tests with threads pass" 0 'under ThreadSanitizer: simple//a:y_results' tried "$both" "simple//a:x_results $work/good.jsonl\nsimple//a:y_results $work/good.jsonl\n" 0 0
ends "one finds a race" 1 'data race' tried "$both" "simple//a:x_results $work/good.jsonl\nsimple//a:y_results $work/bad.jsonl\n" 0 0
ends "one did not run" 1 'not every test with threads has run' tried "$both" "simple//a:x_results $work/good.jsonl\n" 0 0
ends "one does not build" 3 '' tried "$both" "simple//a:x_results $work/good.jsonl\nsimple//a:y_results $work/good.jsonl\n" 0 3
ends "no test has threads" 1 'no test declares threads' tried '' '' 0 0
ends "Buck2 cannot name them" 1 'could not name' tried "$both" '' 2 0
echo "test_collect: $passed passed, $failed failed"
[ "$failed" = 0 ]
