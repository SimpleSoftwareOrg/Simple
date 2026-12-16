#!/usr/bin/env bash
# .github/ci/approved.sh WHO LABEL: exit 0 when the pull request under test carries LABEL and the label is newer than its last push, else 1
# with the reason; WHO starts each line. The lead sets such a label after reading the change; it holds only for the commits read.
# shape.sh and reads.sh call it. Environment: EVENT, PR (a pull request's number), REF, SHA, GITHUB_REPOSITORY, GH_TOKEN. Needs gh.
set -euo pipefail
who="$1" label="$2"

number() { # the pull request under test: the event's, the merge queue entry's (its ref), else the one HEAD merged
  case "${EVENT:-}" in
    pull_request) echo "${PR:-}" ;;
    merge_group) sed -nE 's|^refs/heads/gh-readonly-queue/.+/pr-([0-9]+)-.*$|\1|p' <<< "${REF:-}" ;;
    *) gh api "repos/$GITHUB_REPOSITORY/commits/$SHA/pulls" --jq '.[0].number // empty' ;;
  esac
}

pr="$(number || true)"
if ! [[ "$pr" =~ ^[0-9]+$ ]]; then
  echo "$who: refused; no pull request found to read the label $label from"
  exit 1
fi
# Read now, not from the event: adding a label starts no run, and a re-run repeats the old event.
if ! labels="$(gh api "repos/$GITHUB_REPOSITORY/issues/$pr/labels?per_page=100" --jq '.[].name')"; then
  echo "$who: refused; the labels of #$pr could not be read"
  exit 1
fi
if grep -qxF "$label" <<< "$labels"; then
  # A commit's own dates are its author's to choose, so the push is dated by GitHub: each push starts a pull_request run of the new head,
  # and a re-run keeps its created_at. No such run (a [skip ci] commit) means no date, so no approval.
  head="$(gh api "repos/$GITHUB_REPOSITORY/pulls/$pr" --jq .head.sha || true)"
  pushed="$(gh api "repos/$GITHUB_REPOSITORY/actions/runs?head_sha=$head&event=pull_request&per_page=100" \
    --jq '.workflow_runs[].created_at' | sort | tail -n 1 || true)"
  labeled="$(gh api --paginate "repos/$GITHUB_REPOSITORY/issues/$pr/events?per_page=100" \
    --jq ".[] | select(.event == \"labeled\" and .label.name == \"$label\") | .created_at" | sort | tail -n 1 || true)"
  stamp='^[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z$'
  if ! [[ "$head" =~ ^[0-9a-f]{40}$ && "$pushed" =~ $stamp && "$labeled" =~ $stamp ]]; then
    echo "$who: refused; could not tell whether $label on #$pr is newer than its last push (pushed '$pushed', labeled '$labeled')"
    exit 1
  fi
  if ! [[ "$labeled" > "$pushed" ]]; then
    echo "$who: refused; #$pr was pushed at $pushed, after $label was set at $labeled; the lead reads it again, removes the label and sets it anew"
    exit 1
  fi
  echo "$who: let through by the label $label on #$pr, set at $labeled, after the last push at $pushed"
  exit 0
fi
echo "$who: refused; if this is intended, the lead sets the label $label on #$pr, then this job is run again"
exit 1
