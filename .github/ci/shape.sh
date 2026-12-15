#!/usr/bin/env bash
# .github/ci/shape.sh BASE: judges the club's shape lock at HEAD against the one at BASE (docs/architecture.md 6.4). club_shape_test
# compares the build with the lock of the same tree, so a change that regenerates the lock hides an unsafe route from it; this step does
# not. Additions and growing catalog counts pass. A removed, renamed, renumbered or shrunk row, or a known kind newly routed into a known
# system, fails with the row and the step to take, unless the pull request carries the label oneway:ok, which the lead sets after reading
# it, and which holds only for the commits read: it must be newer than the last push. The label does not touch the deploy gate, which rehearses the build on the live file and keeps its own approval. The judge is
# apps/club/app/club_shape_compare.c, the one club_shape_test uses; club_shape_evlink_test holds it to what evlink refuses.
# Environment: EVENT, PR (a pull request's number), REF, SHA, GITHUB_REPOSITORY, GH_TOKEN. Needs git, cc and gh; no Buck2.
set -euo pipefail
base="$1"
label=oneway:ok
lock=apps/club/app/tests/club_shape.lock
source="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

number() { # the pull request under test: the event's, the merge queue entry's (its ref), else the one HEAD merged
  case "${EVENT:-}" in
    pull_request) echo "${PR:-}" ;;
    merge_group) sed -nE 's|^refs/heads/gh-readonly-queue/.+/pr-([0-9]+)-.*$|\1|p' <<< "${REF:-}" ;;
    *) gh api "repos/$GITHUB_REPOSITORY/commits/$SHA/pulls" --jq '.[0].number // empty' ;;
  esac
}

if git diff --quiet "$base" HEAD -- "$lock"; then echo "shape: the lock did not change"; exit 0; fi
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
git cat-file -e "HEAD:$lock" 2> /dev/null || { echo "shape: $lock is gone; restore it"; exit 1; }
git cat-file -e "$base:$lock" 2> /dev/null || { echo "shape: $base has no lock, so there is nothing to judge"; exit 0; }
git show "$base:$lock" > "$work/before"
git show "HEAD:$lock" > "$work/after"
cc -std=c17 -O1 -I"$source" -o "$work/judge" "$source"/apps/club/app/club_shape_{diff,compare}.c "$source"/lib/base/core/src/{buf,str}.c
code=0
"$work/judge" "$work/before" "$work/after" || code=$?
[ "$code" != 0 ] || exit 0
[ "$code" = 1 ] || { echo "shape: the judge failed (exit $code)"; exit 1; }

pr="$(number || true)"
if ! [[ "$pr" =~ ^[0-9]+$ ]]; then
  echo "shape: refused; no pull request found to read the label $label from"
  exit 1
fi
# Read now, not from the event: adding a label starts no run, and a re-run repeats the old event.
if ! labels="$(gh api "repos/$GITHUB_REPOSITORY/issues/$pr/labels?per_page=100" --jq '.[].name')"; then
  echo "shape: refused; the labels of #$pr could not be read"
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
    echo "shape: refused; could not tell whether $label on #$pr is newer than its last push (pushed '$pushed', labeled '$labeled')"
    exit 1
  fi
  if ! [[ "$labeled" > "$pushed" ]]; then
    echo "shape: refused; #$pr was pushed at $pushed, after $label was set at $labeled; the lead reads it again, removes the label and sets it anew"
    exit 1
  fi
  echo "shape: let through by the label $label on #$pr, set at $labeled, after the last push at $pushed; the deploy gate still decides at deploy time"
  exit 0
fi
echo "shape: refused; if this is intended, the lead sets the label $label on #$pr, then this job is run again"
exit 1
