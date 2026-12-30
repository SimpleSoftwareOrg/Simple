#!/usr/bin/env bash
# .github/ci/fuzz-tries.sh ALL SELECTED NEAR SECONDS/MOST SECONDS RUNS OUT: when the fuzz jobs of a selection would take longer than they shall, fewer
# tries for the slow ones, first for those far from the change (docs/ci.md, "Fewer tries"). ALL, SELECTED and SECONDS/MOST are those of fuzz-cut.sh; NEAR
# (select.sh) are the programs near the change. Writes to stdout a line "TARGET<TAB>TRIES" for each program that makes fewer than RUNS,
# none when the jobs fit anyhow, and into OUT the table SECONDS as this run has it, by which fuzz-seeds.sh and fuzz-cut.sh then divide.
# A near program gets as many tries as fit into CLOSE seconds, with which it ends in SECONDS when it is alone in its job. A far one gets as many as fit into
# a number of seconds that is the same for all, the most with which each job ends in SECONDS or with the slowest near program, but never fewer than KEEP seconds, so the quick two thirds
# of the programs make all their tries whatever changed. No program makes fewer than FLOOR (5000) ordinary tries. Where these limits hold, the jobs take
# longer. KEEP, FLOOR and LONG_SHARE follow the mix of December 2026 (15000 ordinary, 5000 for slow ones; long runs stay 2000).
# For a combined table (long > 0), LONG_SHARE=0.6 keeps the long part whole (covers 53 of 54 slowest programs in measured.tsv; worst -0.9% at 5000 tries). Says on stderr what it did.
set -euo pipefail
export LC_ALL=C
[ $# = 7 ] && [[ "$4" =~ ^[1-9][0-9]*/[1-9][0-9]*$ ]] && [[ "$6" =~ ^[1-9][0-9]*$ ]] || { echo "usage: .github/ci/fuzz-tries.sh ALL SELECTED NEAR SECONDS/MOST SECONDS RUNS OUT" >&2; exit 2; }
KEEP=8 CLOSE=140 FLOOR=5000 LONG_SHARE=0.6
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
all="$1" selected="$2" near="$3" shards="$4" seconds="$5" runs="$6" out="$7"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
share() { # share LIMIT: OUT, and the lines for stdout, when a far program has LIMIT seconds and a near one CLOSE (0: each all it needs)
  awk -F'\t' -v OFS='\t' -v limit="$1" -v close_limit="$CLOSE" -v runs="$runs" -v floor="$FLOOR" -v long_share="$LONG_SHARE" -v short="$work/short" -v near="$near" '
    BEGIN { table_ord = 20000; table_long = 0; while ((getline line < near) > 0) close_by[line] = 1; printf "" > short }
    FNR == 1 && input == "seconds" && /^# mix ordinary=[1-9][0-9]* long=(0|[1-9][0-9]*)$/ {
      header = $0; sub(/^# mix ordinary=/, "", header); split(header, parts, / long=/)
      table_ord = parts[1] + 0; table_long = parts[2] + 0; next
    }
    input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) { known[$1] = $2; sum += $2; count++ } next }
    $1 == "" { next }
    { time = ($1 in known) ? known[$1] : (count ? sum / count : 0); tries = runs
      own = limit && ($1 in close_by) ? close_limit : limit
      share_long = (table_long > 0) ? long_share : 0
      if (own && time > own) { tries = table_ord * own / time; if (tries < floor) tries = floor; tries = int((tries + 999) / 1000) * 1000 }
      if (tries < runs) { print $1, tries > short; known[$1] = sprintf("%.1f", time * (share_long + (1 - share_long) * tries / table_ord)) }
      else { tries = runs; known[$1] = sprintf("%.1f", (table_ord < runs) ? time * (share_long + (1 - share_long) * runs / table_ord) : time) } }
    END { for (target in known) print target, known[target] }' input=seconds "$seconds" input=selected "$selected" | sort > "$out"
}
longest() { FUZZ_SAY=1 "$here/fuzz-cut.sh" "$all" "$selected" "$shards" "$out" 2>&1 > /dev/null | sed -n 's/^fuzz-cut: .* at most \([0-9]*\) s .*/\1/p'; } # the seconds of the longest job
share 0
before="$(longest)"
want="${shards%/*}"
after="$before"
for limit in 500 400 300 250 200 160 130 100 80 65 50 40 32 25 20 16 13 10 "$KEEP"; do
  [ "$after" -gt "$want" ] || break
  share "$limit"
  after="$(longest)"
  [ "$limit" != 500 ] || want="$(awk -F'\t' -v want="$want" -v near="$near" 'BEGIN { while ((getline line < near) > 0) close_by[line] = 1 }
    input == "seconds" { known[$1] = $2; next } ($1 in close_by) && known[$1] + 101 > want { want = known[$1] + 101 } END { printf "%d\n", want + 0.999 }' \
    input=seconds "$out" input=selected "$selected")" # no job ends before its slowest near program does
done
cat "$work/short"
echo "fuzz-tries: $(grep -c . "$near" || true) of $(grep -c . "$selected") programs near the change; $(awk -F'\t' '{ if (!n++ || $2 < low) low = $2; if ($2 > high) high = $2 }
  END { if (n) printf "%d make %d to %d tries", n, low, high; else printf "none makes fewer tries" }' "$work/short"), all others $runs; the jobs would take up to $before s and now take up to $after s (calculated)" >&2
