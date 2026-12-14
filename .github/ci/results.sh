#!/usr/bin/env bash
# .github/ci/results.sh LISTING QUARANTINE REPORT [VERDICTS]: the test results of a build's --show-full-output LISTING. Every <name>_results file holds
# one JSON object per line; a line with "summary" is not a test. A test that did not pass is quarantined when QUARANTINE has a line
# "<target> <test id> ..." for it (.github/ci/quarantine.txt). Writes REPORT, one line per finding, tab-separated:
#   fail TARGET ID STATUS REASON | quarantined TARGET ID STATUS | quarantine-passed TARGET ID | counts FILES TESTS PASSED QUARANTINED
# prints the counts and every failure, and exits 1 when a test that is not quarantined did not pass. VERDICTS, when given, gets every test's
# verdict, sorted, one per line "TARGET<TAB>ID<TAB>STATUS" (the nightly compares them, compare.sh).
set -euo pipefail
listing="$1" quarantine="$2" report="$3" verdicts="${4:-}"
files=0 total=0 passed=0
all="$(mktemp)"
trap 'rm -f "$all"' EXIT
while read -r target path; do
  case "$target" in *_results) ;; *) continue ;; esac
  [ -f "$path" ] || continue
  files=$((files + 1))
  jq -r -c --arg target "$target" 'select(has("summary") | not) | [$target, .id, .status, (.reason // "" | .[0:300] | gsub("[\t\n]"; " "))] | @tsv' "$path" >> "$all"
done < "$listing"
total="$(wc -l < "$all")"
[ -z "$verdicts" ] || cut -f1-3 "$all" | LC_ALL=C sort > "$verdicts"
passed="$(awk -F'\t' '$3 == "pass"' "$all" | wc -l)"
awk -F'\t' -v OFS='\t' '
  FILENAME == ARGV[1] { if ($0 !~ /^[[:space:]]*(#|$)/) { split($0, word, /[[:space:]]+/); held[word[1] SUBSEP word[2]] = 1 }; next }
  { key = $1 SUBSEP $2
    if (key in held) { if ($3 == "pass") print "quarantine-passed", $1, $2; else print "quarantined", $1, $2, $3 }
    else if ($3 != "pass") print "fail", $1, $2, $3, $4 }' "$quarantine" "$all" > "$report"
quarantined="$(grep -c '^quarantined' "$report" || true)"
printf 'counts\t%s\t%s\t%s\t%s\n' "$files" "$total" "$passed" "$quarantined" >> "$report"
echo "result files $files, tests $total, passed $passed, not passed $((total - passed)), of them quarantined $quarantined"
{ grep -v '^counts' "$report" || true; } | head -n 40 | sed 's/^/  /'
! grep -q '^fail' "$report"
