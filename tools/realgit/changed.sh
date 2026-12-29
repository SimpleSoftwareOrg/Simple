#!/usr/bin/env bash
# tools/realgit/changed.sh BASE TARGET...: which of the targets are not what they were at the commit BASE, one on each line. Buck2 hashes a
# target with its attributes, its source files' contents and all it depends on (as .github/ci/select.sh asks it), here and in a tree of BASE, for the
# platform that build.sh builds for. Fails when it cannot tell, also for a target that BASE does not have: then run.sh takes them all.
# Both trees get this one's gate; run.sh does not ask when its pin differs. Only after .github/ci/setup.sh.
set -euo pipefail
export LC_ALL=C
base="$1"
shift
work="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/realgit-base.XXXXXX")"
here="$PWD" client="$PWD/gate/tools/buck2"
buck() { GIT_DIR=/nonexistent-for-buck2-identity "$client" "$@"; } # no version control lookups by Buck2
done_() {
  [ ! -d "$work/tree/gate/tools" ] || (cd "$work/tree" && buck kill > /dev/null 2>&1) || true
  buck kill > /dev/null 2>&1 || true # its memory is for the build
  git -C "$here" worktree remove --force "$work/tree" > /dev/null 2>&1 || true
  rm -rf -- "$work"
}
trap done_ EXIT
hashes() { # hashes TARGET...: "TARGET HASH" of each, in the current tree
  buck targets --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --show-target-hash \
    --target-hash-function strong --target-hash-recursive true "$@" 2> "$work/err" | sort
}
git worktree add -q --detach "$work/tree" "$base" >&2
rm -rf -- "$work/tree/gate"
cp -a gate "$work/tree/gate"
hashes "$@" > "$work/head" || { tail -n 5 "$work/err" >&2; exit 1; }
(cd "$work/tree" && hashes "$@") > "$work/base" || { tail -n 5 "$work/err" >&2; exit 1; }
for side in head base; do
  [ "$(grep -cE '^simple//[^ ]+ [0-9a-f]{32,}$' "$work/$side")" = "$#" ] || { echo "changed: not one hash for each target ($side)" >&2; exit 1; }
done
comm -23 "$work/head" "$work/base" | sed 's/^simple//; s/ .*//'
