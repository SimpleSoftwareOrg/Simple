#!/usr/bin/env bash
# .github/ci/when.sh [--here] NAME PATH... -- COMMAND [ARG]...: runs a slow check of the `checks` jobs unless nothing it reads differs. PATHs (as git
# takes them) are all that COMMAND reads of the repository. In a pull request and a merge group it is left out when git says that none of them
# differs between $BASE and HEAD, nor ci.yml, this script or only.sh. In every other run ($EVENT: a push that was not tested, the nightly, a run
# by hand), and when git cannot tell, it runs. It runs in a tree that holds the files of PATHs and no others (tools/realgit/only.sh), so a check that
# reads a file which is not named here is red the first time, and never left out by mistake. --here runs it in the checkout itself: only for a
# check that needs all of it, whose PATHs are then what decides its answer. A PATH that names no file is red. Tested by when-test.sh.
set -euo pipefail
usage() { echo "usage: .github/ci/when.sh [--here] NAME PATH... -- COMMAND [ARG]..." >&2; exit 2; }
here=""
[ "${1:-}" != --here ] || { here=1; shift; }
[ $# -ge 4 ] || usage
name="$1" paths=()
shift
while [ $# -gt 0 ] && [ "$1" != -- ]; do paths+=("$1"); shift; done
[ $# -ge 2 ] && [ "${#paths[@]}" -gt 0 ] || usage
shift
for path in "${paths[@]}"; do
  [ -n "$(git ls-files -- "$path")" ] || { echo "when: $name: $path names no file of the repository" >&2; exit 1; }
done
own=(.github/workflows/ci.yml .github/ci/when.sh tools/realgit/only.sh)
why="a run of '${EVENT:-}' leaves nothing out"
if [ "${EVENT:-}" = pull_request ] || [ "${EVENT:-}" = merge_group ]; then
  code=0
  git diff --ignore-submodules=none --no-renames --quiet "${BASE:-}" HEAD -- "${paths[@]}" "${own[@]}" || code=$?
  if [ "$code" = 0 ]; then
    echo "when: $name: not run, nothing it reads differs from $BASE: ${paths[*]}"
    exit 0
  fi
  why="git cannot tell what differs (exit $code)"
  [ "$code" != 1 ] || why="$(git diff --ignore-submodules=none --no-renames --name-only "$BASE" HEAD -- "${paths[@]}" "${own[@]}" | sed -n 1p) differs"
fi
echo "when: $name: runs, $why"
[ -z "$here" ] || exec "$@"
work="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/when.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
bash tools/realgit/only.sh "$work/tree" "${paths[@]}"
cd "$work/tree"
"$@"
