#!/usr/bin/env bash
# .github/ci/chain.sh BASE BEFORE: exit 0 when main stood tested at BASE, the commit that a green merge group was built on: BASE is BEFORE, where main stood
# before the push, or the commit of a merge group that passed `ci green` itself and was built on such a commit. With the queue selecting
# (way.sh) a group tested only what differs from its base, so its own `ci green` says nothing about the base: when several entries merge in one push,
# every one of them has to be green. With the grouping ALLGREEN GitHub sees to that; this finds the push for which it did not. Says on stderr what it
# found; exit 1 for any doubt, and the push then tests and builds everything itself (tested.sh, promote.sh). GH_TOKEN with actions: read.
set -uo pipefail
at="$1" before="$2"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
no() { echo "chain: $1" >&2; exit 1; }
[[ "$at" =~ ^[0-9a-f]{40}$ && "$before" =~ ^[0-9a-f]{40}$ ]] || no "'$at' or '$before' is not a commit"
for _ in 1 2 3 4 5 6 7 8 9 10; do # the queue merges at most 5 at once
  [ "$at" != "$before" ] || { echo "chain: main stood at $before, and every entry since is green" >&2; exit 0; }
  read -r id base < <(gh api "repos/$repo/actions/workflows/ci.yml/runs?event=merge_group&head_sha=$at&status=success&per_page=20" 2> /dev/null | jq -r --arg sha "$at" '
    [.workflow_runs[] | select(.event == "merge_group" and .head_sha == $sha and .conclusion == "success") | {id, base: (.head_branch | capture("^gh-readonly-queue/main/pr-[0-9]+-(?<base>[0-9a-f]{40})$").base)}][0]
    | select(. != null) | "\(.id) \(.base)"' 2> /dev/null)
  [[ "${id:-}" =~ ^[0-9]+$ && "${base:-}" =~ ^[0-9a-f]{40}$ ]] || no "no green merge group run of $at, which this push brings along"
  green="$(gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --paginate --jq '.jobs[] | select(.name == "ci green" and .conclusion == "success") | .name' 2> /dev/null)" ||
    no "the jobs of merge group run $id could not be read"
  [ -n "$green" ] || no "merge group run $id of $at did not pass ci green"
  echo "chain: merge group run $id tested $at against $base" >&2
  at="$base"
done
no "more than 10 entries since $before"
