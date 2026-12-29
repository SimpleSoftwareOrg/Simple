#!/usr/bin/env bash
# .github/ci/fuzz-tries.sh ALL SELECTED NEAR SECONDS/MOST SECONDS RUNS OUT: when the fuzz jobs of a selection would take longer than they shall, fewer
# tries for its programs that stand far from the change (docs/ci.md, "Fewer tries"). ALL, SELECTED and SECONDS/MOST are those of fuzz-cut.sh; NEAR (select.sh)
# are the programs near the change: they always make all RUNS tries. Writes to stdout a line "TARGET<TAB>TRIES" for each program that makes fewer,
# none when the jobs fit anyhow, and into OUT the table SECONDS as this run has it, by which fuzz-seeds.sh and fuzz-cut.sh then divide.
# A far program gets as many tries as fit into a number of seconds that is the same for all, the most with which each job ends in SECONDS, or as late as
# the slowest near program alone. It is never fewer than KEEP seconds, so the quick two thirds of the programs make all their tries whatever changed, and no
# program makes fewer than FLOOR tries; where these two hold, the jobs take longer. Both come from the failures of December 2026. Says on stderr what it did.
set -euo pipefail
export LC_ALL=C
[ $# = 7 ] && [[ "$4" =~ ^[1-9][0-9]*/[1-9][0-9]*$ ]] && [[ "$6" =~ ^[1-9][0-9]*$ ]] || { echo "usage: .github/ci/fuzz-tries.sh ALL SELECTED NEAR SECONDS/MOST SECONDS RUNS OUT" >&2; exit 2; }
KEEP=8 FLOOR=4000
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
all="$1" selected="$2" near="$3" shards="$4" seconds="$5" runs="$6" out="$7"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
share() { # share LIMIT: OUT, and the lines for stdout, when a far program has LIMIT seconds (0: all it needs)
  awk -F'\t' -v OFS='\t' -v limit="$1" -v runs="$runs" -v floor="$FLOOR" -v short="$work/short" -v near="$near" '
    BEGIN { while ((getline line < near) > 0) close_by[line] = 1; printf "" > short }
    input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) { known[$1] = $2; sum += $2; count++ } next }
    $1 == "" { next }
    { time = ($1 in known) ? known[$1] : (count ? sum / count : 0); tries = runs
      if (limit && time > limit && !($1 in close_by)) { tries = runs * limit / time; if (tries < floor) tries = floor; tries = int((tries + 999) / 1000) * 1000 }
      if (tries < runs) print $1, tries > short; else tries = runs
      known[$1] = sprintf("%.1f", time * tries / runs) }
    END { for (target in known) print target, known[target] }' input=seconds "$seconds" input=selected "$selected" | sort > "$out"
}
longest() { FUZZ_SAY=1 "$here/fuzz-cut.sh" "$all" "$selected" "$shards" "$out" 2>&1 > /dev/null | sed -n 's/^fuzz-cut: .* at most \([0-9]*\) s .*/\1/p'; } # the seconds of the longest job
share 0
before="$(longest)"
want="$(awk -F'\t' -v want="${shards%/*}" -v near="$near" 'BEGIN { while ((getline line < near) > 0) close_by[line] = 1 }
  ($1 in close_by) && $2 + 101 > want { want = $2 + 101 } END { printf "%d\n", want + 0.999 }' "$out")"
after="$before"
for limit in 500 400 300 250 200 160 130 100 80 65 50 40 32 25 20 16 13 10 "$KEEP"; do
  [ "$after" -gt "$want" ] || break
  share "$limit"
  after="$(longest)"
done
cat "$work/short"
echo "fuzz-tries: $(grep -c . "$near" || true) of $(grep -c . "$selected") programs near the change; $(awk -F'\t' '{ if (!n++ || $2 < low) low = $2; if ($2 > high) high = $2 }
  END { if (n) printf "%d far ones make %d to %d tries", n, low, high; else printf "none makes fewer tries" }' "$work/short"), all others $runs; the jobs would take up to $before s and now take up to $after s (calculated)" >&2
