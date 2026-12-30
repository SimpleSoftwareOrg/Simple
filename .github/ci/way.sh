#!/usr/bin/env bash
# .github/ci/way.sh EVENT: what a run tests, as lines for $GITHUB_OUTPUT: `way=everything`, `way=selected` (what the change reaches against HEAD^1,
# select.sh), `way=quick` (the checks, no test and no fuzz smoke) or `way=queue` (nothing: the merge queue does all of it), and `switch=on` or `switch=`.
# The reason goes to stderr. Never fails the job.
# The switch is the repository variable CI_QUEUE_SELECTS (QUEUE_SELECTS here). Not exactly `on`: a pull request tests what it reaches, the merge queue
# everything, as before 29 December 2026. `on`:
#   - A merge group tests what differs from the entry before it (its first parent). That is enough because the queue groups with ALLGREEN: GitHub
#     merges an entry only when its own group and the group of every entry before it are green, and builds every group behind an entry that leaves or
#     jumps anew, on its new first parent. So main got there by steps that were each tested. Both are asked here, in every run: the rules of main must say
#     ALLGREEN and nothing else, and the first parent, the event's base and the base in the name of the queue's branch must be one commit. With
#     HEADGREEN an entry could merge though the one before it is red. chain.sh asks once more when main has moved.
#   - A ready pull request leaves the checks and the tests to the queue: CHECKS is `false`, the value of the condition under which the checks jobs of
#     ci.yml start, so this script and they cannot disagree. That condition reads the event, and it is true in a draft, with the label tests:run, in a
#     pull request from a fork or to another branch than main, in every re-run, and when the repository variable CI_READY has a value.
#   - Where the checks run, a draft, or one with the label tests:run, also tests what it reaches. The label starts no run: re-run the run, or push. Draft
#     and label are read now, not from the event, so a re-run sees them. Any other does what CI_READY (READY here) says: `selected` tests what it
#     reaches, everything else is `quick`.
# Every doubt is the old way: everything in a merge group, what it reaches in a pull request.
# Environment: QUEUE_SELECTS, GITHUB_REPOSITORY, GH_TOKEN; PR (its number), CHECKS, READY; REF and BASE (of the merge group). Tested by way-test.sh.
set -uo pipefail
event="$1"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
switch=""
[ "${QUEUE_SELECTS:-}" != on ] || switch=on
go() { echo "way: $1: $2" >&2; printf 'way=%s\nswitch=%s\n' "$1" "$switch"; exit 0; }

case "$event $switch" in
  "merge_group on")
    base="$(git rev-parse --verify -q 'HEAD^1')" && [[ "$base" =~ ^[0-9a-f]{40}$ ]] || go everything "the commit before this group is not known"
    [ "${BASE:-}" = "$base" ] || go everything "the event's base '${BASE:-}' is not the first parent $base"
    [[ "${REF:-}" =~ ^refs/heads/gh-readonly-queue/main/pr-[0-9]+-([0-9a-f]{40})$ ]] && [ "${BASH_REMATCH[1]}" = "$base" ] ||
      go everything "the branch '${REF:-}' is not one of main's queue on $base"
    rule="$(gh api "repos/$repo/rules/branches/main" --jq '[.[] | select(.type == "merge_queue") | .parameters.grouping_strategy | tostring] | join(" ")' 2> /dev/null)" ||
      go everything "the rules of main could not be read"
    [ "$rule" = ALLGREEN ] || go everything "the queue groups with '$rule', not ALLGREEN: the entry before this one may merge red"
    go selected "against the entry before it, $base; the queue merges an entry only when each one before it is green" ;;
  "pull_request on")
    [ "${CHECKS:-}" != false ] || go queue "a ready pull request"
    now="$(gh api "repos/$repo/pulls/${PR:-}" --jq '(.draft | tostring), .labels[].name' 2> /dev/null)" || go selected "whether it is a draft could not be read"
    case "$(sed -n 1p <<< "$now")" in
      true) go selected "a draft" ;;
      false) ;;
      *) go selected "whether it is a draft was not said" ;;
    esac
    if grep -qxF tests:run <<< "$(sed 1d <<< "$now")"; then go selected "it has the label tests:run"; fi
    [ "${READY:-}" != selected ] || go selected "CI_READY says so"
    go quick "a ready pull request; for the tests before the queue: a draft, or the label tests:run and a re-run" ;;
  "pull_request ") go selected "a pull request" ;;
  *) go everything "a $event run" ;;
esac
