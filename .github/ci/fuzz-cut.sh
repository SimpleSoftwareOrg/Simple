#!/usr/bin/env bash
# .github/ci/fuzz-cut.sh ALL SELECTED SHARDS SECONDS: the fuzz smokes of SELECTED (a file, one target a line, a part of ALL or all of it, each
# with the number of its seeds after a tab, or 1, fuzz-seeds.sh) cut into at most SHARDS jobs of about equal work, as lines
# "SHARD<TAB>TARGET" on stdout, shards from 1 without a gap. The targets stay in order, so neighbours, which share most of what they build,
# stay together. A target weighs its seconds in SECONDS (lines "TARGET<TAB>SECONDS", measured by a hosted run with one seed, docs/ci.md), or
# their mean when it has none there or no number, once for each seed, and 4 for its build. A selection takes as many jobs as its weight needs at the
# weight a job of all targets with one seed has.
set -euo pipefail
export LC_ALL=C
[ $# = 4 ] && [[ "$3" =~ ^[1-9][0-9]*$ ]] || { echo "usage: .github/ci/fuzz-cut.sh ALL SELECTED SHARDS SECONDS" >&2; exit 2; }
awk -F'\t' -v shards="$3" '
  input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) { seconds[$1] = $2; sum += $2; known++ } next }
  $0 == "" { next }
  { weight = (($1 in seconds) ? seconds[$1] : (known ? sum / known : 0)) * (input == "selected" && $2 ? $2 : 1) + 4 }
  input == "all" { whole += weight; next }
  { name[++count] = $1; load[count] = weight; part += weight }
  END {
    if (count == 0) exit
    jobs = whole > 0 ? part * shards / whole : 1
    jobs = jobs == int(jobs) ? jobs : int(jobs) + 1
    if (jobs > shards) jobs = shards
    for (at = 1; at <= count; at++) {
      slot = int((before + load[at] / 2) * jobs / part)
      before += load[at]
      if (slot != last || at == 1) { shard++; last = slot }
      printf "%d\t%s\n", shard, name[at]
    }
  }' input=seconds "$4" input=all "$1" input=selected "$2"
