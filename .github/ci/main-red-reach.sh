#!/usr/bin/env bash
# .github/ci/main-red-reach.sh GREEN RED TARGETS: which merges on main after GREEN, up to RED, reach a target that a full run found red. TARGETS is a
# file with lines "MODE TARGET" (MODE release, san or fuzz); the first 8 are asked for. Buck2 hashes each of them, with all it depends on, in the tree
# of every merge (as select.sh does), and a merge that changes a hash reaches that target. Prints "COMMIT NUMBER", the number of targets reached, for
# each such merge, oldest first. All trees are read with the gate of the checkout; a merge that moved the gate's pin counts as one that reaches
# every target. Exits 1 without a word on stdout when it cannot tell. Run from Simple's root after setup.sh, with the commits fetched; it leaves
# a Buck2 daemon running (a throwaway runner). It builds nothing, so no code of the merges runs. Tested by main-red-test.sh.
set -euo pipefail
export LC_ALL=C
green="$1" red="$2"
most="${REACH_MOST:-60}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
client="$PWD/gate/tools/buck2"
mapfile -t targets < <(sed -n -E 's#^(release|san|fuzz) (simple//[A-Za-z0-9_./-]*:[A-Za-z0-9_.+=,@~-]+)$#\1 \2#p' "$3" | head -n 8)
[ "${#targets[@]}" -gt 0 ] || { echo "main-red-reach: no failed target to ask for" >&2; exit 1; }
git rev-list --first-parent --reverse "$green..$red" > "$work/merges"
[ -s "$work/merges" ] && [ "$(wc -l < "$work/merges")" -le "$most" ] || { echo "main-red-reach: $(wc -l < "$work/merges") merges, 1 to $most can be asked for" >&2; exit 1; }
tree="$work/tree"
git worktree add -q --detach "$tree" "$green" >&2
trap 'git worktree remove --force "$tree" > /dev/null 2>&1 || true; rm -rf "$work"' EXIT
hashes() { # hashes COMMIT: one line for each target, its hash in the tree of COMMIT, or "none" where COMMIT does not have it
  local item
  git -C "$tree" checkout -q --detach --force "$1"
  rm -rf "$tree/gate" && cp -a gate "$tree/gate"
  for item in "${targets[@]}"; do
    (cd "$tree" && GIT_DIR=/nonexistent-for-buck2-identity "$client" targets --config-file .github/ci/local.buckconfig --target-platforms "toolchains//:linux_${item%% *}" \
      --show-target-hash --target-hash-function strong --target-hash-recursive true "${item#* }" 2> /dev/null) | sed -n '1s/.* //p' | grep . || echo none
  done
}
hashes "$green" > "$work/before"
while read -r commit; do
  hashes "$commit" > "$work/after"
  if git diff --quiet "$commit^1" "$commit" -- gate; then reached="$(paste -d ' ' "$work/before" "$work/after" | awk '$1 != $2' | wc -l)"; else reached="${#targets[@]}"; fi
  [ "$reached" = 0 ] || echo "$commit $reached" >> "$work/reached"
  mv "$work/after" "$work/before"
done < "$work/merges"
! grep -q -x none "$work/before" || { echo "main-red-reach: Buck2 does not know every failed target at $red" >&2; exit 1; }
[ ! -s "$work/reached" ] || cat "$work/reached"
