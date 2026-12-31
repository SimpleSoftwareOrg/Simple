#!/usr/bin/env bash
# .github/ci/fuzz-report.sh OUT DIR SHARD TARGET=SEEDS[@TRIES][+KIND]...: what a fuzz job of a full run leaves for main-red.sh and for the table of seconds, from the files
# that fuzz.sh wrote (OUT.verdicts) and ci.yml's fuzz step (OUT.seconds): DIR/fuzz-SHARD.red, the targets of which not every run passed, only their names;
# and DIR/fuzz-SHARD.seconds, lines "TARGET<TAB>SECONDS" as in fuzz-seconds.tsv (none in the nightly, whose times say nothing). When there is no
# verdict at all, the build broke, and no target is named. Tested by main-red-test.sh.
set -euo pipefail
out="$1" dir="$2" shard="$3"
shift 3
mkdir -p "$dir"
[ ! -s "$out.seconds" ] || cp "$out.seconds" "$dir/fuzz-$shard.seconds"
[ ! -s "$out.passed" ] || cp "$out.passed" "$dir/fuzz-$shard.passed"
[ -s "$out.verdicts" ] || exit 0
reused="$(awk -F'\t' '$3 ~ /^passed before \(run [1-9][0-9]*\)$/ { n++ } END { print n + 0 }' "$out.verdicts")"
[ "$reused" = 0 ] || printf '%s\n' "$reused" > "$dir/fuzz-$shard.reused"
for item in "$@"; do
  target="${item%%=*}"
  spec=1
  [ "$target" = "$item" ] || spec="${item#*=}"
  kind=ordinary
  if [ "${spec#*+}" != "$spec" ]; then
    kind="${spec##*+}"
    spec="${spec%+*}"
  fi
  item_tries=""
  if [ "${spec#*@}" != "$spec" ]; then
    item_tries="${spec##*@}"
    spec="${spec%@*}"
  fi
  if [ -n "$item_tries" ]; then
    want_tries="$item_tries"
  elif [ "$kind" = long ]; then
    want_tries=2000
  else
    want_tries="${FUZZ_RUNS:-15000}"
  fi
  ok="$(awk -F'\t' -v target="$target" -v kind="$kind" -v seeds_csv="$spec" -v want_tries="$want_tries" '
    BEGIN {
      count = split(seeds_csv, list, ",")
      bad = (count == 0)
      for (idx = 1; idx <= count; idx++) {
        if (list[idx] in want) bad = 1
        want[list[idx]] = 1
      }
    }
    $1 != target { next }
    {
      if (NF != 3 && NF != 5) { bad = 1; next }
      row_kind = (NF == 5) ? $4 : "ordinary"
      if (row_kind != kind) next
      seed = $2
      seen[seed]++
      if (!(seed in want) || seen[seed] > 1) bad = 1
      if (NF == 5 && $5 != want_tries) bad = 1
      if ($3 != "pass" && $3 !~ /^passed before \(run [1-9][0-9]*\)$/) bad = 1
    }
    END {
      for (seed in want) if (seen[seed] != 1) bad = 1
      print (bad ? 0 : 1)
    }' "$out.verdicts")"
  [ "$ok" = 1 ] || echo "$target"
done | sort -u > "$dir/fuzz-$shard.red"
