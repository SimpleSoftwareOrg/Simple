#!/usr/bin/env bash
# .github/ci/compare.sh WARM COLD: the nightly's check of the build cache. WARM and COLD hold the *.verdicts files (results.sh) of the
# nightly's test shards, named MODE-SHARD.verdicts: WARM's built through main's cache, COLD's with no cache at all. Every result target
# that both sides have must give each test the same status; a target only one side has (a shard that did not finish) is listed, not
# judged. INJECT=true turns one passing test that both sides have into a failure on the warm side (the self-test of this check). Exit 0: equal; 1: a divergence
# (printed, at most 50 lines); 2: a side has no verdicts.
set -euo pipefail
export LC_ALL=C
warm="$1" cold="$2"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
gather() { # gather DIR: "MODE<TAB>TARGET<TAB>ID<TAB>STATUS" of every verdicts file of DIR
  local file
  for file in "$1"/*.verdicts; do
    [ -f "$file" ] || continue
    sed "s/^/$(basename "$file" | cut -d- -f1)\t/" "$file"
  done | sort -u
}
gather "$warm" > "$work/warm"
gather "$cold" > "$work/cold"
[ -s "$work/warm" ] && [ -s "$work/cold" ] || { echo "compare: no verdicts from the warm or the cold shards"; exit 2; }
cut -f1,2 "$work/warm" | sort -u > "$work/warm.targets"
cut -f1,2 "$work/cold" | sort -u > "$work/cold.targets"
comm -12 "$work/warm.targets" "$work/cold.targets" > "$work/both"
only() { awk -F'\t' 'NR == FNR { keep[$1 FS $2] = 1; next } ($1 FS $2) in keep' "$work/both" "$1"; }
only "$work/warm" > "$work/warm.both"
only "$work/cold" > "$work/cold.both"
if [ "${INJECT:-false}" = true ]; then
  awk -F'\t' -v OFS='\t' '!done && $4 == "pass" { $4 = "fail"; done = 1; print "compare: injected", $1, $2, $3 > "/dev/stderr" } { print }' \
    "$work/warm.both" > "$work/warm.injected"
  mv "$work/warm.injected" "$work/warm.both"
fi
echo "compare: $(wc -l < "$work/both") result targets on both sides, $(wc -l < "$work/warm.both") tests;" \
  "only warm: $(comm -23 "$work/warm.targets" "$work/cold.targets" | wc -l) targets, only cold: $(comm -13 "$work/warm.targets" "$work/cold.targets" | wc -l)"
if diff "$work/warm.both" "$work/cold.both" > "$work/diff"; then
  echo "compare: every test has the same status with and without the cache"
  exit 0
fi
echo "compare: DIVERGENCE: $(grep -c '^[<>]' "$work/diff") lines differ (< warm, through the cache; > cold, without it):"
grep '^[<>]' "$work/diff" | head -n 50
exit 1
