#!/usr/bin/env bash
# .github/ci/green.sh REPORTS QUARANTINE NEEDS: the verdict of `ci green`. NEEDS is the JSON of the workflow's `needs`; every job in it
# must have succeeded (a test shard succeeds when every test that failed is in QUARANTINE, so quarantined tests are honoured there).
# REPORTS holds the test shards' reports (results.sh); this prints their totals, the quarantined failures and the quarantined tests that
# passed (their lines can go). Every line of QUARANTINE must name a target, a test id, a reason and an issue URL.
set -euo pipefail
reports="$1" quarantine="$2" needs="$3"
code=0
bad="$(grep -vE '^[[:space:]]*(#|$)' "$quarantine" | grep -vE '^simple//[^ ]+:[^ ]+_results [^ ]+ +[^ ].*https://github\.com/[^ ]+/issues/[0-9]+' || true)"
if [ -n "$bad" ]; then echo "quarantine: lines without a target, a test id, a reason and an issue URL:"; printf '  %s\n' "$bad"; code=1; fi
if compgen -G "$reports/*.report" > /dev/null; then
  cat "$reports"/*.report | awk -F'\t' '$1 == "counts" { files += $2; tests += $3; passed += $4; held += $5 }
    END { printf "tests: %d result files, %d tests, %d passed, %d quarantined failures\n", files, tests, passed, held }'
  cat "$reports"/*.report | awk -F'\t' '$1 == "quarantined" { print "  quarantined, failed: " $2 " " $3 }' | sort | uniq -c
  cat "$reports"/*.report | awk -F'\t' '$1 == "quarantine-passed" { print "  quarantined, passed (remove the line): " $2 " " $3 }' | sort | uniq -c
  cat "$reports"/*.report | awk -F'\t' '$1 == "fail" { print "  failed: " $2 " " $3 " " $4 " " $5 }' | sort | uniq -c | head -n 50
fi
if compgen -G "$reports/fuzz-*.reused" > /dev/null; then
  reused="$(awk '{ sum += $1 } END { print sum + 0 }' "$reports"/fuzz-*.reused)"
  [ "$reused" = 0 ] || printf 'fuzz: %d passed before\n' "$reused"
fi
jq -r 'to_entries[] | "\(.key): \(.value.result)"' <<< "$needs"
if ! jq -e 'all(.[]; .result == "success")' <<< "$needs" > /dev/null; then
  # A red job ends its merge group (ci.yml, stop-*), so most others then read `cancelled`: the red ones are named first, and apart from them.
  jq -r '[(["failure", "failed"], ["cancelled", "cancelled"], ["skipped", "skipped"]) as [$end, $word]
      | [to_entries[] | select(.value.result == $end) | .key] | if . != [] then "\($word): \(join(" "))" elif $end == "failure" then "none failed" else empty end]
    | "ci green: a required job did not succeed: " + join("; ")' <<< "$needs"
  code=1
fi
[ "$code" = 0 ] && echo "ci green: every required job succeeded"
exit "$code"
