#!/usr/bin/env bash
# .github/ci/results-test.sh: what results.sh calls green and red, with made up listings and files: a file that is missing, empty or cut short is red
# and says which target and why, a target that the listing does not name is no finding, and nothing without a verdict passes for a good one.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0 cases=0
good='{"asserts":1,"id":"a/holds","reason":"","status":"pass"}' red='{"asserts":1,"id":"a/breaks","reason":"1 of 1 checks failed","status":"fail"}'
told() { echo "{\"summary\":{\"passed\":$1,\"total\":$1}}"; }
a='simple//made/up:a_test_results' b='simple//made/up:b_test_results'
file() { # file NAME LINE...: a file of a target in $work/out, and nothing else about it
  local name="$1"
  shift
  mkdir -p "$work/out/$(dirname "$name")"
  [ "$#" = 0 ] || printf '%s\n' "$@" > "$work/out/$name"
}
lists() { printf '%s %s\n' "$1" "$work/out/$2" >> "$work/listing"; } # lists TARGET FILE
expect() { # expect WHAT CODE REPORT: REPORT is report's lines, spaces for tabs, joined by " / "; the case starts anew after it
  local code=0 report
  cases=$((cases + 1))
  "$here/results.sh" "$work/listing" "$work/held" "$work/report" > "$work/log" 2>&1 || code=$?
  report="$(sed "s#$work/out/##g" "$work/report" 2> /dev/null | tr '\t' ' ' | sed 's/ *$//' | paste -sd'|' | sed 's#|# / #g')"
  if [ "$code $report" != "$2 $3" ]; then echo "results-test: $1: exit $code, report '$report'"; sed 's/^/  | /' "$work/log"; fail=1; fi
  anew
}
anew() { rm -rf "$work/out"; : > "$work/listing"; : > "$work/held"; }
anew

file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; lists simple//made/up:a_test a/a_test
expect "a whole file is green" 0 "counts 1 1 1 0"
file a/results.jsonl "$good" "$red" "$(told 2)"; lists $a a/results.jsonl
expect "a red test is red" 1 "fail $a a/breaks fail 1 of 1 checks failed / counts 1 2 1 0"
file a/results.jsonl "$good" "$red" "$(told 2)"; lists $a a/results.jsonl; echo "$a a/breaks a reason" > "$work/held"
expect "a held test is green and named" 0 "quarantined $a a/breaks fail / counts 1 2 1 1"
file a/results.jsonl "$good" "$(told 1)"; file b/other; lists $a a/results.jsonl
expect "a target that the mode skips is not listed and no finding" 0 "counts 1 1 1 0"
lists simple//made/up:a a/liba.a
expect "a leg without tests is green" 0 "counts 0 0 0 0"

file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; lists $b b/results.jsonl
expect "a missing file is red" 1 "fail $b no-whole-result unread no results in b/results.jsonl / counts 1 1 1 0"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; echo "$b " >> "$work/listing"
expect "a target listed without a file is red" 1 "fail $b no-whole-result unread no results in the listing / counts 1 1 1 0"
lists $b b/results.jsonl; echo "$b no-whole-result a reason" > "$work/held"
expect "no line holds a missing file" 1 "fail $b no-whole-result unread no results in b/results.jsonl / counts 0 0 0 0"
file b/results.jsonl; : > "$work/out/b/results.jsonl"; lists $b b/results.jsonl
expect "an empty file is red" 1 "fail $b no-whole-result unread no results in b/results.jsonl / counts 0 0 0 0"
file a/results.jsonl "$(told 0)"; lists $a a/results.jsonl
expect "a file without a test is red" 1 "fail $a no-whole-result unread no test / counts 1 0 0 0"
file a/results.jsonl "$good"; lists $a a/results.jsonl
expect "a file cut before its summary is red" 1 "fail $a no-whole-result unread cut short: 1 tests and no summary / counts 1 1 1 0"
file a/results.jsonl "$good" "$(told 2)"; lists $a a/results.jsonl
expect "a file with fewer tests than its summary says is red" 1 "fail $a no-whole-result unread cut short: 1 tests, the summary says 2 / counts 1 1 1 0"
file a/results.jsonl "$red" "$(cut -c 1-30 <<< "$good")"; lists $a a/results.jsonl
expect "a file cut in a line is red, and its red test is still named" 1 \
  "fail $a a/breaks fail 1 of 1 checks failed / fail $a no-whole-result unread a line that is no JSON object / counts 1 1 0 0"

model='simple//made/up:lock_results'
file m/result.json '{"action":null,"verdict":"proved"}'; lists $model m/result.json
expect "a model that is proved is green" 0 "counts 1 1 1 0"
file m/result.json '{"action":"take","verdict":"violated"}'; lists $model m/result.json
expect "a model that is violated is red" 1 "fail $model model fail violated / counts 1 1 0 0"
lists $model m/result.json
expect "a model without a result is red" 1 "fail $model no-whole-result unread no verdict in m/result.json / counts 0 0 0 0"
file m/result.json '{"action":nu'; lists $model m/result.json
expect "a model whose result is cut short is red" 1 "fail $model no-whole-result unread no verdict in m/result.json / counts 0 0 0 0"

world='simple//made/up:world'
file s/report.txt "steps 1"; file s/verdict pass; lists $world s/report.txt
expect "a simulation that passes is green" 0 "counts 1 1 1 0"
file s/report.txt "steps 1"; file s/verdict "fail sim-invariant"; lists $world s/report.txt
expect "a simulation that fails is red" 1 "fail $world verdict fail fail sim-invariant / counts 1 1 0 0"
file s/report.txt "steps 1"; lists $world s/report.txt
expect "a simulation without a verdict is red" 1 "fail $world no-whole-result unread no verdict in s/verdict / counts 0 0 0 0"
file s/verdict; : > "$work/out/s/verdict"; lists "$world[verdict]" s/verdict
expect "an empty verdict, listed by itself, is red" 1 "fail $world[verdict] no-whole-result unread no verdict in s/verdict / counts 0 0 0 0"
file p/perf.jsonl '{"n":1}'; lists simple//made/up:tree_perf p/perf.jsonl
expect "a c_perf that nobody judges is red" 1 "fail simple//made/up:tree_perf no-whole-result unread a c_perf, which nothing here judges / counts 0 0 0 0"
file u/report.json '{"mutants":[]}'; lists simple//made/up:tree_mutants u/report.json
expect "a c_mutants that nobody judges is red" 1 "fail simple//made/up:tree_mutants no-whole-result unread a c_mutants, which nothing here judges / counts 0 0 0 0"
file u/report.json '{"rows":[]}'; lists simple//made/up:a_table u/report.json
expect "another report.json is no finding" 0 "counts 0 0 0 0"
[ "$fail" = 0 ] && echo "results-test: $cases cases ok"
exit "$fail"
