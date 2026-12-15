#!/usr/bin/env bash
# .github/ci/plan.sh SHARDS [TIMINGS]: the matrix of the test jobs, as JSON on stdout (SHARDS is N for N shards per mode, or
# R,S for R release and S san shards):
#   {"include": [{"mode": M, "shard": N, "packages": "simple//a: simple//b: ...", "seconds": S}, ...]}
# Every package of Simple (a directory with a BUCK file, gate/ excluded) is put into SHARDS shards per mode (release, san), the heaviest
# first, each to the lightest shard. A package weighs its seconds of action time in TIMINGS (lines "MODE<TAB>PACKAGE<TAB>SECONDS", from
# timings.sh, merged by the main runs); a package TIMINGS does not have weighs its C files (one more than their number) times the
# seconds per C file of the packages it has. Without TIMINGS every package weighs one more than its number of C files.
# Run from the root of Simple. A summary per mode goes to stderr.
set -euo pipefail
export LC_ALL=C
[ $# -ge 1 ] && [ $# -le 2 ] && [[ "$1" =~ ^[1-9][0-9]*(,[1-9][0-9]*)?$ ]] || { echo "usage: .github/ci/plan.sh SHARDS|R,S [TIMINGS]" >&2; exit 2; }
release_count="${1%,*}"
san_count="${1#*,}"
timings="${2:-/dev/null}"
[ -r "$timings" ] || timings=/dev/null

packages="$(git ls-files '*BUCK' | grep -v '^gate/' | sed -n 's#/BUCK$##p' | sort -u)"
# C files per package: each C file belongs to the nearest directory above it that is a package
cfiles="$(git ls-files '*.c' | grep -v '^gate/' | awk 'NR == FNR { package[$0] = 1; next }
  { path = $0; while (index(path, "/") > 0) { sub(/\/[^\/]*$/, "", path); if (path in package) { count[path]++; next } } }
  END { for (p in count) print p "\t" count[p] }' <(printf '%s\n' "$packages") -)"

shard() { # shard MODE COUNT: "SHARD<TAB>PACKAGE<TAB>WEIGHT" lines
  awk -F'\t' -v mode="$1" -v count="$2" '
    FILENAME == ARGV[1] { if ($1 == mode && $3 + 0 > 0) seconds[$2] = $3 + 0; next }
    FILENAME == ARGV[2] { cfiles[$1] = $2; next }
    { name[++n] = $0 }
    END {
      timed = 0; files = 0
      for (i = 1; i <= n; i++) if (name[i] in seconds) { timed += seconds[name[i]]; files += 1 + cfiles[name[i]] }
      rate = files > 0 ? timed / files : 1
      for (i = 1; i <= n; i++) weight[i] = (name[i] in seconds) ? seconds[name[i]] : (1 + cfiles[name[i]]) * rate
      for (i = 1; i <= n; i++) order[i] = i
      for (i = 2; i <= n; i++) { k = order[i]; j = i - 1; while (j > 0 && weight[order[j]] < weight[k]) { order[j + 1] = order[j]; j-- } order[j + 1] = k }
      for (i = 1; i <= n; i++) {
        k = order[i]; best = 1
        for (s = 2; s <= count; s++) if (load[s] < load[best]) best = s
        load[best] += weight[k]
        printf "%d\t%s\t%.1f\n", best, name[k], weight[k]
      }
    }' "$timings" <(printf '%s\n' "$cfiles") <(printf '%s\n' "$packages")
}

for mode in release san; do
  count="$release_count"
  [ "$mode" = release ] || count="$san_count"
  shard "$mode" "$count" | jq -R -s -c --arg mode "$mode" '
    [split("\n")[] | select(. != "") | split("\t") | {shard: (.[0] | tonumber), package: .[1], weight: (.[2] | tonumber)}]
    | group_by(.shard)
    | map({mode: $mode, shard: .[0].shard, packages: (map("simple//" + .package + ":") | join(" ")), seconds: (map(.weight) | add | floor)})'
done | jq -s -c '{include: add}' | tee >(jq -r '.include | group_by(.mode)[] |
  "plan: \(.[0].mode): \(length) shards, \(map(.packages | split(" ") | length) | add) packages, estimated seconds per shard: max \(map(.seconds) | max), min \(map(.seconds) | min), total \(map(.seconds) | add)"' >&2)
