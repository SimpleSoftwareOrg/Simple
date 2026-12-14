#!/usr/bin/env bash
# .github/ci/timings-fetch.sh OUT: the timings plan.sh shards by ("MODE<TAB>PACKAGE<TAB>SECONDS"), into OUT: the artifact `timings` of
# the newest run on main that has one (GH_TOKEN with actions: read), else .github/ci/timings.tsv (a measured seed), else nothing (plan.sh
# then weighs packages by their C files). Never fails the job.
set -uo pipefail
out="$1"
: > "$out"
zip="$(mktemp)"
url="$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=timings&per_page=30" \
  --jq '[.artifacts[] | select(.expired | not) | select(.workflow_run.head_branch == "main")][0].archive_download_url // empty' 2> /dev/null)"
if [ -n "$url" ] && gh api "$url" > "$zip" 2> /dev/null && unzip -p "$zip" timings.tsv > "$out" 2> /dev/null && [ -s "$out" ]; then
  echo "timings: $(wc -l < "$out") lines from the last main run"
elif [ -s .github/ci/timings.tsv ]; then
  cp .github/ci/timings.tsv "$out"
  echo "timings: no main run has them yet; $(wc -l < "$out") lines of .github/ci/timings.tsv"
else
  : > "$out"
  echo "timings: none; packages weigh their C files"
fi
rm -f "$zip"
exit 0
