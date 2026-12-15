#!/usr/bin/env bash
# .github/ci/tested.sh EVENT REF SHA: prints tested=true when EVENT is a push of SHA to refs/heads/main and main's merge queue already
# tested exactly SHA: a merge_group run of .github/workflows/ci.yml in this repository whose head_sha is SHA, on the queue's branch
# (gh-readonly-queue/main/...), concluded success, and its job `ci green` concluded success. That push then runs no test, checks or
# fuzz legs (the merge group ran them on the same tree); the nightly still runs every test at full width on main. Anything else (another
# event or ref, no such run, a different SHA, an API error) prints tested=false and the push runs everything. Never fails the job.
# GH_TOKEN with actions: read.
set -uo pipefail
event="$1" ref="$2" sha="$3"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
no() { echo "tested: $1: this run runs every test, checks and fuzz leg" >&2; echo tested=false; exit 0; }
[ "$event" = push ] || no "a $event run"
[ "$ref" = refs/heads/main ] || no "a push to $ref"
[[ "$sha" =~ ^[0-9a-f]{40}$ ]] || no "'$sha' is not a commit"
list="$(gh api "repos/$repo/actions/workflows/ci.yml/runs?event=merge_group&head_sha=$sha&status=success&per_page=20" 2> /dev/null)" ||
  no "the runs of $sha could not be listed"
runs="$(jq -r --arg sha "$sha" --arg repo "$repo" '[.workflow_runs[]
    | select(.event == "merge_group" and .head_sha == $sha and .conclusion == "success")
    | select(.path == ".github/workflows/ci.yml" and .repository.full_name == $repo and .head_repository.full_name == $repo)
    | select(.head_branch | startswith("gh-readonly-queue/main/"))
    | .id] | .[]' <<< "$list" 2> /dev/null)" || no "the runs of $sha could not be read"
for id in $runs; do
  [[ "$id" =~ ^[0-9]+$ ]] || continue
  green="$(gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --paginate \
    --jq '.jobs[] | select(.name == "ci green" and .conclusion == "success") | .name' 2> /dev/null)" || continue
  if [ -n "$green" ]; then
    echo "tested: merge group run $id tested $sha and passed ci green: no test, checks or fuzz legs on this push" >&2
    echo tested=true
    exit 0
  fi
done
no "no merge group run of $sha passed ci green"
