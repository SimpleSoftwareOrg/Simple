#!/usr/bin/env bash
# .github/ci/base.sh EVENT BEFORE: the commit a run checks HEAD against, on stdout. A pull request's and a merge group's commit is a merge
# whose first parent is the base branch; a push to main is checked against the commit it replaced (BEFORE, fetched shallow); a new branch
# or a manual run against the first parent. Needs a checkout with fetch-depth 2.
set -euo pipefail
event="$1" before="${2:-}"
base="$(git rev-parse HEAD^1)"
if [ "$event" = push ] && [ -n "$before" ] && [ "$before" != 0000000000000000000000000000000000000000 ] &&
  git -c protocol.version=2 fetch -q --depth 1 --no-tags "https://github.com/${GITHUB_REPOSITORY}" "$before"; then
  base="$before"
fi
echo "$base"
