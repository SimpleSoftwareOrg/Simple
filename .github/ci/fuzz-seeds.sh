#!/usr/bin/env bash
# .github/ci/fuzz-seeds.sh ALL SELECTED SHARDS SECONDS: how many seeds each fuzz smoke of a selection gets, as lines "TARGET<TAB>SEEDS" in the
# order of SELECTED: the most, from 5 down to 1, with which no job of fuzz-cut.sh takes over FUZZ_EXTRA (120) seconds longer by the clock
# than the longest job of the same selection with one seed each. A target whose one run takes longer than FUZZ_EXTRA always gets one seed,
# and so does every target when all are selected. The time of a job is calculated: seed 1 of all its targets on 4 processors, then the other
# seeds; neither part is shorter than its longest run. A target without measured seconds, or with no number there, counts their mean, as in fuzz-cut.sh.
# With SHARDS as "SECONDS/MOST" there is room for more jobs, so each target gets its own number: the most, from 5 down to 1, with which no job
# of fuzz-cut.sh, by the time that calculates, takes over SECONDS + 60, or over the longest job with one seed each when that is more.
set -euo pipefail
export LC_ALL=C
[ $# = 4 ] || { echo "usage: .github/ci/fuzz-seeds.sh ALL SELECTED SHARDS|SECONDS/MOST SECONDS" >&2; exit 2; }
here="$(dirname "${BASH_SOURCE[0]}")"
all="$1" selected="$2" shards="$3" seconds="$4" slow="${FUZZ_EXTRA:-120}" limit=0
extra="$slow"
clock=0 # the fixed seconds of a job, where SHARDS asks for a time
[ "${shards#*/}" = "$shards" ] || clock=100
table() { # table SEEDS [LIMIT]: SELECTED with SEEDS for each target that is short enough, or with as many as let it end alone in LIMIT seconds
  awk -F'\t' -v seeds="$1" -v slow="$slow" '
    input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) { known[$1] = $2; sum += $2; count++ } next }
    $0 == "" { next }
    { time = ($1 in known) ? known[$1] : (count ? sum / count : 0); number = time > slow ? 1 : seeds
      while (limit && number > 1 && 101 + time + time * (number - 1) / 4 + time * 3 / 4 > limit) number--
      print $1 "\t" number }' \
    limit="${2:-0}" input=seconds "$seconds" input=selected "$selected"
}
longest() { # longest TABLE: calculated seconds of the longest job
  "$here/fuzz-cut.sh" "$all" "$1" "$shards" "$seconds" | awk -F'\t' -v clock="$clock" '
    function part(work, floor) { work = work / 4; return clock ? work + floor * 3 / 4 : work > floor ? work : floor }
    input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) { known[$1] = $2; sum += $2; count++ } next }
    input == "table" { seeds[$1] = $2; next }
    { time = ($2 in known) ? known[$2] : (count ? sum / count : 0); first[$1] += time + (clock ? 4 : 0); if (time > top[$1]) top[$1] = time
      more = seeds[$2] - 1; rest[$1] += time * more; if (more > 0 && time > next_top[$1]) next_top[$1] = time }
    END { for (job in first) { time = clock + part(first[job], top[job]) + part(rest[job], next_top[job]); if (time > most) most = time }
          printf "%d\n", most + 0.5 }' input=seconds "$seconds" input=table "$1" input=cut -
}
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
table 1 > "$work/1"
seeds=1
if [ "$(sort -u "$all")" != "$(cut -f1 "$work/1" | sort -u)" ]; then
  base="$(longest "$work/1")"
  if [ "$clock" != 0 ]; then extra=$((${shards%/*} + 60 > base ? ${shards%/*} + 60 - base : 0)) limit=$((base + extra)); fi
  for try in 5 4 3 2; do
    table "$try" "$limit" > "$work/$try"
    more=$(($(longest "$work/$try") - base))
    if [ "$more" -le "$extra" ]; then seeds="$try"; echo "fuzz-seeds: up to $try seeds, longest job $base s and $more s more (calculated)" >&2; break; fi
  done
fi
[ "$seeds" != 1 ] || echo "fuzz-seeds: 1 seed" >&2
cat "$work/$seeds"
