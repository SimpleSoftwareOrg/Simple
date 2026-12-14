#!/usr/bin/env bash
# .github/ci/supersede.sh REF RUN: in a merge group run (REF refs/heads/gh-readonly-queue/main/pr-<N>-<base>, run id RUN), cancels every
# older run of ci.yml for the same pull request's queue entry (head branch gh-readonly-queue/main/pr-<N>-...) that has not completed.
# When the queue rebuilds a group (an entry ahead of it left the queue, or one jumped), GitHub starts a run on the new base and leaves the
# old one running; the old run's jobs would wait in the same queue: max concurrency groups ahead of the live group's. Only older runs
# (smaller id) are cancelled, so a late old run never cancels a newer one. Never fails the job. GH_TOKEN with actions: write.
set -uo pipefail
ref="$1" run="$2"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
if ! [[ "$ref" =~ ^refs/heads/gh-readonly-queue/main/pr-([0-9]+)-[0-9a-f]{40}$ ]]; then
  echo "supersede: $ref is not an entry of main's merge queue: nothing to cancel"
  exit 0
fi
pr="${BASH_REMATCH[1]}"
[[ "$run" =~ ^[0-9]+$ ]] || { echo "supersede: '$run' is not a run id"; exit 0; }
list="$(gh api "repos/$repo/actions/workflows/ci.yml/runs?event=merge_group&per_page=100" 2> /dev/null)" ||
  { echo "supersede: the merge group runs could not be listed: nothing cancelled"; exit 0; }
old="$(jq -r --arg prefix "gh-readonly-queue/main/pr-$pr-" --argjson run "$run" '.workflow_runs[]
  | select(.head_branch | startswith($prefix)) | select(.id < $run and .status != "completed") | .id' <<< "$list" 2> /dev/null)"
[ -n "$old" ] || { echo "supersede: no older run of pull request #$pr's queue entry is still going"; exit 0; }
for id in $old; do
  if gh api -X POST "repos/$repo/actions/runs/$id/cancel" > /dev/null 2>&1; then
    echo "supersede: cancelled run $id, an older run of pull request #$pr's queue entry (this is run $run)"
  else
    echo "supersede: could not cancel run $id (it may have just completed)"
  fi
done
exit 0
