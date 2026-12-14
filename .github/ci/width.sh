#!/usr/bin/env bash
# .github/ci/width.sh BASE: the test shards per mode for the change from BASE to HEAD, on stdout: 16, or 32 when the change is wide. Wide:
# a file that no package owns and that can change many actions (the gate pin, the root configuration, the worker image, anything else
# outside lib, apps, systems, tools and the CI scripts), or changed packages whose reverse dependencies hold a quarter or more of all
# test results (`<name>_results`, by cquery in release). The cache makes a narrow change cheap in every shard; a wide one needs the processors.
# A file of a package belongs to the nearest directory above it with a BUCK file. Reasons go to stderr. Run from Simple's root after
# setup.sh. Measured: a typical change reaches 11% of the results, the 90th percentile 19% (design 2026-12-14, section 3).
set -euo pipefail
narrow=16 wide=32
say() { echo "width: $1: $2 shards per mode" >&2; echo "$2"; }
mapfile -t files < <(git diff --name-only "$1" HEAD -- . ':!docs' ':!plan' ':!*.md' ':!LICENSE' ':!NOTICE' ':!.github' ':!.gitignore' \
  && git diff --name-only "$1" HEAD -- .github/ci/worker-image)
[ "${#files[@]}" -gt 0 ] || { say "no file that a build reads changed" "$narrow"; exit 0; }
packages="$(git ls-files '*BUCK' | grep -v '^gate/' | sed -n 's#/BUCK$##p' | sort -u)"
owners="$(printf '%s\n' "${files[@]}" | awk 'NR == FNR { package[$0] = 1; next }
  { path = $0; while (index(path, "/") > 0) { sub(/\/[^\/]*$/, "", path); if (path in package) { print path; next } } print "-" }' \
  <(printf '%s\n' "$packages") - | sort -u)"
if grep -qx -- - <<< "$owners"; then
  say "$(printf '%s\n' "${files[@]}" | head -n 3 | tr '\n' ' ')and others: a file outside every package" "$wide"
  exit 0
fi
results() { "$BUCK2" cquery --target-platforms toolchains//:linux_release "$1" 2> /dev/null | grep -c '_results (' || true; }
total="$(results 'simple//...')"
reached="$(results "rdeps(simple//..., set($(sed 's#^\(.*\)$#simple//\1:#' <<< "$owners" | tr '\n' ' ')))")"
"$BUCK2" kill > /dev/null 2>&1 || true
[ "$total" -gt 0 ] || { say "no test result found by cquery" "$wide"; exit 0; }
share=$((100 * reached / total))
if [ "$share" -ge 25 ]; then
  say "$(wc -l <<< "$owners") changed packages reach $reached of $total test results ($share%)" "$wide"
else
  say "$(wc -l <<< "$owners") changed packages reach $reached of $total test results ($share%)" "$narrow"
fi
