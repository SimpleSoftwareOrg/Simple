#!/usr/bin/env bash
# .github/ci/full-runs.sh BRANCH: the full runs of BRANCH that GitHub knows, newest first, one a line: "CREATED RUN COMMIT END", END is success, failure,
# cancelled, ..., or `going` while it has not ended. A full run is a run of ci.yml that tests everything there: the nightly (a schedule) and what was
# started with the input `full` (its name is `full run`, ci.yml's run-name). Any other run by hand is none. Exits 1 without a word when GitHub
# does not answer or its answer is no list of runs. GH_TOKEN with actions: read. Used by full-run.sh and main-red.sh; tested by main-red-test.sh.
set -euo pipefail
branch="$1"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
all=""
for event in schedule workflow_dispatch; do
  list="$(gh api "repos/$repo/actions/workflows/ci.yml/runs?event=$event&branch=$branch&per_page=100" 2> /dev/null)" || exit 1
  lines="$(jq -r --arg branch "$branch" --arg event "$event" --arg repo "$repo" '
    if (.workflow_runs | type) != "array" then error("no list") else .workflow_runs[] end
    | select(.event == $event and .head_branch == $branch and .head_repository.full_name == $repo)
    | select($event == "schedule" or .display_title == "full run")
    | [.created_at, (.id | tostring), .head_sha, (if .status == "completed" then (.conclusion // "unknown") else "going" end)]
    | if (.[0] | test("^[0-9TZ:-]{20}$")) and (.[1] | test("^[0-9]+$")) and (.[2] | test("^[0-9a-f]{40}$")) then join(" ") else error("no run") end' \
    <<< "$list" 2> /dev/null)" || exit 1
  [ -z "$lines" ] || all+="$lines"$'\n'
done
printf '%s' "$all" | LC_ALL=C sort -r
