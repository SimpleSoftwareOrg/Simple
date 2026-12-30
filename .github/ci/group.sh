#!/usr/bin/env bash
# .github/ci/group.sh SHA: prints ID BASE of the merge group run of .github/workflows/ci.yml in this repository, on the queue's branch, that tested exactly SHA
# and passed: its `ci green` succeeded, and no job failed, was cancelled or still runs. BASE is the commit the group was built on. The jobs that sign the
# club's application (`club-app`, `club-app-missing`) and `fuzz passed` are the exceptions: `ci green` does not wait for them, so main has moved while they
# still run, and the run then has no conclusion; what they make of the files says nothing about the commit. Exit 1 when there is none, or for any doubt.
# Asked by tested.sh and chain.sh. GH_TOKEN with actions: read. Tested by way-test.sh.
set -uo pipefail
sha="$1"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
no() { echo "group: $1" >&2; exit 1; }
[[ "$sha" =~ ^[0-9a-f]{40}$ ]] || no "'$sha' is not a commit"
list="$(gh api "repos/$repo/actions/workflows/ci.yml/runs?event=merge_group&head_sha=$sha&per_page=20" 2> /dev/null)" || no "the runs of $sha could not be listed"
runs="$(jq -r --arg sha "$sha" --arg repo "$repo" '.workflow_runs[]
    | select(.event == "merge_group" and .head_sha == $sha and .path == ".github/workflows/ci.yml")
    | select(.repository.full_name == $repo and .head_repository.full_name == $repo)
    | {id, base: (.head_branch | capture("^gh-readonly-queue/main/pr-[0-9]+-(?<base>[0-9a-f]{40})$").base)} | "\(.id) \(.base)"' <<< "$list" 2> /dev/null)" ||
  no "the runs of $sha could not be read"
while read -r id base; do
  [[ "$id" =~ ^[0-9]+$ ]] || continue
  jobs="$(gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --paginate \
    --jq '.jobs[] | select(.name != "club-app" and .name != "club-app-missing" and .name != "fuzz passed") | "\(.conclusion) \(.name)"' 2> /dev/null)" || continue
  grep -qx 'success ci green' <<< "$jobs" || { echo "group: merge group run $id of $sha did not pass ci green" >&2; continue; }
  ! grep -vE '^(success|skipped) ' <<< "$jobs" | sed "s/^/group: merge group run $id: /" >&2 || continue
  echo "$id $base"
  exit 0
done <<< "$runs"
no "no merge group run of $sha passed"
