#!/usr/bin/env bash
# .github/ci/timings-fetch.sh OUT: the timings plan.sh shards by ("MODE<TAB>PACKAGE<TAB>SECONDS"), into OUT: the newest good artifact
# `timings` of main or of main's merge queue, never a fork's (GH_TOKEN with actions: read), else .github/ci/timings.tsv (a measured seed), else nothing
# (plan.sh then weighs packages by their C files). Good means that it can be fetched and timings-ok.sh takes it; the newest 5 are tried.
# Never fails the job.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
out="$1"
: > "$out"
zip="$(mktemp)"
trap 'rm -f "$zip"' EXIT
urls="$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=timings&per_page=30" \
  --jq '[.artifacts[] | select(.expired | not)
    | select(.workflow_run.head_repository_id == .workflow_run.repository_id)
    | select(.workflow_run.head_branch == "main" or ((.workflow_run.head_branch // "") | startswith("gh-readonly-queue/main/")))
    | .archive_download_url][0:5][]' 2> /dev/null)" || urls=
for url in $urls; do
  if gh api "$url" > "$zip" 2> /dev/null && unzip -p "$zip" timings.tsv > "$out" 2> /dev/null && "$here/timings-ok.sh" "$out"; then
    echo "timings: $(wc -l < "$out") lines from a run on main or in its queue"
    exit 0
  fi
  echo "timings: $url is not usable"
done
if "$here/timings-ok.sh" .github/ci/timings.tsv; then
  cp .github/ci/timings.tsv "$out"
  echo "timings: no run has them; $(wc -l < "$out") lines of .github/ci/timings.tsv"
else
  : > "$out"
  echo "timings: none; packages weigh their C files"
fi
exit 0
