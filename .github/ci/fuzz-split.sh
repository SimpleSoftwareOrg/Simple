#!/usr/bin/env bash
# .github/ci/fuzz-split.sh SELECTED SECONDS RUNS OUT SEEDS: in a run of everything in the merge queue a slow fuzz smoke makes its ordinary RUNS tries on
# several processors at once: a smoke of over SLOW seconds has as many seeds as it needs for SLOW seconds each, at most MOST (4) and never giving fewer
# than FLOOR (5000) tries to a seed (so 15000 splits into at most 3 seeds of 5000). Long runs stay one seed of 2000 (fuzz-plan). Writes to stdout a line
# "TARGET<TAB>TRIES" for each such smoke, into SEEDS every smoke of SELECTED with the number of its seeds, and into OUT the table SECONDS with the
# seconds of one seed, by which fuzz-cut.sh divides. Without a time in SECONDS a smoke keeps one seed. Says on stderr what it did.
set -euo pipefail
export LC_ALL=C
[ $# = 5 ] && [[ "$3" =~ ^[1-9][0-9]*$ ]] || { echo "usage: .github/ci/fuzz-split.sh SELECTED SECONDS RUNS OUT SEEDS" >&2; exit 2; }
SLOW=120 MOST=4 FLOOR=5000
awk -F'\t' -v OFS='\t' -v runs="$3" -v out="$4" -v seeds="$5" -v slow="$SLOW" -v most="$MOST" -v floor="$FLOOR" '
  BEGIN { table_ord = 20000; table_long = 0; printf "" > out; printf "" > seeds; max_parts = int(runs / floor); if (max_parts < 1) max_parts = 1; if (max_parts > most) max_parts = most }
  FNR == 1 && input == "seconds" && /^# mix ordinary=[1-9][0-9]* long=(0|[1-9][0-9]*)$/ {
    header = $0; sub(/^# mix ordinary=/, "", header); split(header, parts_hdr, / long=/)
    table_ord = parts_hdr[1] + 0; table_long = parts_hdr[2] + 0; next
  }
  input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) known[$1] = $2; next }
  $1 == "" { next }
  { count++; parts = 1
    if (($1 in known) && known[$1] > slow) { parts = int(known[$1] / slow); if (parts * slow < known[$1]) parts++; if (parts > max_parts) parts = max_parts }
    print $1, parts > seeds
    if (parts > 1) {
      part_tries = int((runs + parts - 1) / parts)
      print $1, part_tries
      scaled = known[$1] * part_tries / table_ord
      divided = known[$1] / parts
      known[$1] = sprintf("%.1f", scaled > divided ? scaled : divided)
      split_++
    } }
  END { for (target in known) print target, known[target] > out
    printf "fuzz-split: %d of %d smokes share their %d tries among 2 to %d seeds\n", split_, count, runs, max_parts > "/dev/stderr" }' \
  input=seconds "$2" input=selected "$1"
