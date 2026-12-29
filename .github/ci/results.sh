#!/usr/bin/env bash
# .github/ci/results.sh LISTING QUARANTINE REPORT: the test results of a build's --show-full-output LISTING. Every <name>_results file holds
# one JSON object per line; a line with "summary" is not a test. A file that is missing, empty, cut short (its summary counts other tests than it
# holds) or without a test is a finding with the id "no-whole-result": the listing names only what was built, never a target that the mode skips.
# A c_model's result counts as one test, which passes when it says "proved"; so does the verdict beside the report of a c_sim, which passes when it
# says "pass". What a c_perf or c_mutants leaves holds numbers and no verdict: nothing here judges it, so it is a finding too.
# A test that did not pass is quarantined when QUARANTINE has a line
# "<target> <test id> ..." for it (.github/ci/quarantine.txt); no line holds a "no-whole-result". Writes REPORT, one line per finding, tab-separated:
#   fail TARGET ID STATUS REASON | quarantined TARGET ID STATUS | quarantine-passed TARGET ID | counts FILES TESTS PASSED QUARANTINED
# prints the counts and every failure, and exits 1 when a test that is not quarantined did not pass.
set -euo pipefail
listing="$1" quarantine="$2" report="$3"
files=0 total=0 passed=0
all="$(mktemp)"
trap 'rm -f "$all"' EXIT
unread() { printf '%s\tno-whole-result\tunread\t%s\n' "$1" "$2" >> "$all"; } # unread TARGET WHY
one() { # one TARGET ID WORD GOOD PATH: a verdict of one word as one test
  if [ -z "$3" ]; then unread "$1" "no verdict in $5"; return; fi
  files=$((files + 1))
  if [ "$3" = "$4" ]; then printf '%s\t%s\tpass\t\n' "$1" "$2"; else printf '%s\t%s\tfail\t%s\n' "$1" "$2" "${3:0:300}"; fi >> "$all"
}
while read -r target path; do
  case "$target ${path##*/}" in
    *" result.json") one "$target" model "$(jq -r '.verdict // ""' "$path" 2> /dev/null | tr '\t\n' '  ' | sed 's/ *$//' || true)" proved "$path"; continue ;;
    *" report.txt" | *" verdict") one "$target" verdict "$(tr '\t\n' '  ' 2> /dev/null < "${path%/*}/verdict" | sed 's/ *$//' || true)" pass "${path%/*}/verdict"; continue ;;
    *" perf.jsonl") unread "$target" "a c_perf, which nothing here judges"; continue ;;
    *" report.json") if [ ! -s "$path" ] || grep -q '"mutants"' "$path"; then unread "$target" "a c_mutants, which nothing here judges"; fi; continue ;;
    *_results\ *) ;;
    *) continue ;;
  esac
  [ -s "$path" ] || { unread "$target" "no results in ${path:-the listing}"; continue; }
  files=$((files + 1))
  jq -R -n -r --arg target "$target" '[inputs | select(. != "") | (fromjson? // null)] as $rows
    | [$rows[] | objects | select(has("summary") | not)] as $tests | [$rows[] | objects | select(has("summary")) | .summary.total] as $told
    | ($tests[] | [$target, .id, .status, (.reason // "" | .[0:300] | gsub("[\t\n]"; " "))]),
      (if any($rows[]; type != "object") then "a line that is no JSON object" elif $tests == [] then "no test"
       elif $told == [] then "cut short: \($tests | length) tests and no summary" elif $told != [$tests | length] then "cut short: \($tests | length) tests, the summary says \($told | map(tostring) | join(", "))"
       else empty end | [$target, "no-whole-result", "unread", .])
    | @tsv' "$path" >> "$all"
done < "$listing"
total="$(awk -F'\t' '$2 != "no-whole-result"' "$all" | wc -l)"
passed="$(awk -F'\t' '$3 == "pass"' "$all" | wc -l)"
awk -F'\t' -v OFS='\t' '
  FILENAME == ARGV[1] { if ($0 !~ /^[[:space:]]*(#|$)/) { split($0, word, /[[:space:]]+/); held[word[1] SUBSEP word[2]] = 1 }; next }
  { key = $1 SUBSEP $2
    if ((key in held) && $2 != "no-whole-result") { if ($3 == "pass") print "quarantine-passed", $1, $2; else print "quarantined", $1, $2, $3 }
    else if ($3 != "pass") print "fail", $1, $2, $3, $4 }' "$quarantine" "$all" > "$report"
quarantined="$(grep -c '^quarantined' "$report" || true)"
printf 'counts\t%s\t%s\t%s\t%s\n' "$files" "$total" "$passed" "$quarantined" >> "$report"
echo "result files $files, tests $total, passed $passed, not passed $((total - passed)), of them quarantined $quarantined"
{ grep -v '^counts' "$report" || true; } | head -n 40 | sed 's/^/  /'
! grep -q '^fail' "$report"
