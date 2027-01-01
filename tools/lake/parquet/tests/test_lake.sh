#!/usr/bin/env bash
# test_lake.sh: lake.sh and merge.sh on invented raw files, by hand: LAKEPRINT and LAKEGEN name the built programs, LAKE_DUCKDB names DuckDB 2.0.1.
set -uo pipefail
export LC_ALL=C TZ=UTC
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd) parquet=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
for name in LAKEPRINT LAKEGEN LAKE_DUCKDB; do [ -x "${!name:-}" ] || { echo "test_lake: $name names no program" >&2; exit 2; }; done
work=$(mktemp -d "${LAKE_TEST_TMP:-${TMPDIR:-/tmp}}/lake-it's.XXXXXX")
trap 'rm -rf -- "${work:?}"' EXIT
passed=0 failed=0 name='' count=0 code=0
good() { passed=$((passed + 1)); }
bad() { echo "FAIL: $name: $1" >&2; failed=$((failed + 1)); }
same() { if [ "$1" = "$2" ]; then good; else bad "wanted '${2:0:300}', got '${1:0:300}'"; fi; }
holds() { if "$@"; then good; else bad "$*"; fi; }
fresh() { name=$1 count=$((count + 1)) room=$work/$count raw=$work/$count/raw/events lake=$work/$count/lake; mkdir -p "$room/raw"; }
run() { code=0; "$@" > "$room/said" 2>&1 || code=$?; }
sql() { "$LAKE_DUCKDB" -no-init -no-agent -batch -bail -noheader -list -separator $'\t' -nullvalue NONE; }
text() { printf "'%s'" "${1//\'/\'\'}"; }
more() { "$LAKEGEN" "$raw" "$1" > "$room/gen" || bad "lakegen failed"; } # more GROUPS: the raw file holds this many groups now
grow() { run "$parquet/lake.sh" "$LAKEPRINT" "$raw" "$lake"; same "$code" 0; }
merged() { run "$parquet/merge.sh" "$lake" --today "$1"; }
from() { echo "read_parquet($(text "$lake/*/*/*/*.parquet"), filename = true, union_by_name = true)"; }
rows() { # rows [FIELDS]: each row as lakeprint prints it, in the order of sort, and with a word more its file
  sql <<< "SELECT system, kind, seq, cause, time_us, received::INT, origin_system, origin_seq, lower(hex(payload)), ifnull(version, 0)
    ${1:+, filename[$((${#lake} + 2)):]} FROM $(from);" | sort
}
printed() { : > "$room/none"; "$LAKEPRINT" "$raw" "$room/none" | grep '^[0-9]' | sort; }
day_of() { # day_of TIME: the day, reckoned in another way than lake.sql does
  local day
  [ "$1" != -9223372036854775808 ] || { echo unknown; return; }
  day=$(($1 / 86400000000))
  [ "$1" -ge 0 ] || [ $(($1 % 86400000000)) = 0 ] || day=$((day - 1))
  date -u -d "@$((day * 86400))" +%F
}

fresh "DuckDB reads every column back"
more 11; grow
same "$(rows)" "$(printed)"
same "$(sql <<< "SELECT string_agg(column_name || ' ' || column_type, ', ') FROM (DESCRIBE SELECT * EXCLUDE (filename) FROM $(from));")" \
  "system USMALLINT, kind USMALLINT, seq UBIGINT, cause UBIGINT, time_us BIGINT, received BOOLEAN, origin_system USMALLINT, origin_seq UBIGINT, payload BLOB, version USMALLINT"
rows file > "$room/rows"
wrong=0
while IFS=$'\t' read -r system kind seq _ time _ _ _ rest; do
  file=${rest##*$'\t'}
  [[ $file =~ ^$system/$kind/$(day_of "$time")/part-([0-9]+)-([0-9]+)\.parquet$ ]] && [ "${BASH_REMATCH[1]}" -le "$seq" ] && [ "$seq" -le "${BASH_REMATCH[2]}" ] || wrong=$((wrong + 1))
done < "$room/rows"
same "$wrong rows in a wrong place" "0 rows in a wrong place"
for place in /unknown/ /1969-12-31/; do holds grep -q "$place" "$room/rows"; done
holds awk -F '\t' '$6 == 1 { got = 1 } $9 == "" { empty = 1 } END { exit !(got && empty) }' "$room/rows"

tools() { # tools FOLDER: mv, sync and duckdb, which count their calls and kill the whole run at call number LAKE_CRASH_AT
  local tool real
  mkdir -p "$1"
  for tool in mv sync duckdb; do
    if [ "$tool" = duckdb ]; then real=$LAKE_DUCKDB; else real=$(command -v "$tool"); fi
    printf '#!/bin/sh\ncount=$(($(cat "%s") + 1))\necho "$count" > "%s"\n[ "$count" -ne "$LAKE_CRASH_AT" ] || kill -KILL 0\nexec "%s" "$@"\n' "$1/count" "$1/count" "$real" > "$1/$tool"
    chmod 755 "$1/$tool"
  done
  echo 0 > "$1/count"
}
crash() { # crash PROGRAM... : as LAKE_CRASH_AT says, in a session of its own
  code=0
  { PATH="$room/tools:$PATH" LAKE_DUCKDB="$room/tools/duckdb" setsid -w "$@" > "$room/said" 2>&1 || code=$?; } 2> /dev/null
}
after_crash() { # after_crash CALL: $steps calls were made, and $kept is what the lake holds after a run more and one over a longer raw file
  export LAKE_CRASH_AT=$1
  tools "$room/tools"; more 5
  crash "$parquet/lake.sh" "$LAKEPRINT" "$raw" "$lake"
  steps=$(cat "$room/tools/count")
  [ "$1" = 0 ] || [ "$code" != 0 ] || bad "call $1 did not stop it"
  grow; more 9; grow
  holds test ! -e "$lake/.batch"
  kept=$(rows file)
}
fresh "a run after a crash gives each row once"
after_crash 0; reference=$kept all=$steps
same "$code" 0
holds test "$all" -gt 7
same "$(cut -f 1,3 <<< "$reference" | sort | uniq -d)" ""
for ((at = 1; at <= all; at += 1)); do fresh "a crash at call $at of $all"; after_crash "$at"; same "$kept" "$reference"; done

fresh "old days have no version, and the lake goes on"
more 5; grow
cp "$lake/marks" "$room/marks"
find "$lake" -name '*.parquet' > "$room/old"
while IFS= read -r file; do
  sql <<< "COPY (SELECT * EXCLUDE (version) FROM read_parquet($(text "$file"))) TO $(text "$file.old") (FORMAT parquet);" && mv -f "$file.old" "$file"
done < "$room/old"
more 9; grow
same "$(head -n 1 "$room/marks")" "lakemarks 1"
same "$(sql <<< "SELECT version, count(*) FROM $(from) GROUP BY 1 ORDER BY 1 NULLS FIRST;")" $'NONE\t17\n1\t1\n7\t4\n65535\t2'
same "$(rows file | cut -f 10,11 | awk -F '\t' -v room="$room/old" -v lake="$lake/" 'BEGIN { while ((getline line < room) > 0) old[line] = 1 } (lake $2) in old && $1 != 0' | wc -l)" 0
same "$(rows | cut -f 1-9)" "$(printed | cut -f 1-9)"

mapfile -d '' -t question < <(awk '/^```sql$/ { on = 1; next } /^```$/ { if (on) printf "%c", 0; on = 0 } on' "$here/../README.md")
first=$(printf 'aa%.0s' {1..32}) second=$(printf 'bb%.0s' {1..32}) third=$(printf 'cc%.0s' {1..32}) fourth=$(printf 'dd%.0s' {1..32})
version() { printf '%d\t2\t%d\t0\t0\t0\t0\t0\t%s%s010000000000\t0\n' "$1" "$2" "$4" "$3"; } # version SYSTEM SEQ INDEX DIGEST: the index as four hex digits, low byte first
event() { printf '%d\t4097\t%d\t0\t0\t0\t0\t0\t\t%d\n' "$1" "$2" "$3"; }
lines() { # lines NAME < ROWS: a lake of them, as if lakeprint had printed them
  lake=$room/$1
  { cat; echo "lakemarks 1"; } > "$room/$1.printed"
  printf '#!/bin/sh\nexec cat "%s"\n' "$room/$1.printed" > "$room/$1.sh"; chmod 755 "$room/$1.sh"
  run "$parquet/lake.sh" "$room/$1.sh" unused "$lake"; same "$code" 0
}
programs() { # programs QUESTION LAKE [LAKE]: the view of the README over these lakes
  local wanted="'<lake>/*/*/*/*.parquet', '<other lake>/*/*/*/*.parquet'" listed
  [[ ${question[0]} == *"$wanted"* ]] || bad "the view in the README has another form"
  listed=$(text "$2/*/*/*/*.parquet")${3:+, $(text "$3/*/*/*/*.parquet")}
  { printf '%s\n' "${question[0]/"$wanted"/"$listed"}" "$1"; } | sql
}
each="SELECT parse_filename(lake), system, seq, ifnull(version, 0), ifnull(version_digest, '-') FROM lake_programs ORDER BY lake, system, seq;"

fresh "the view of the README takes the number out of the payload"
{ version 1 1 0100 "$first"; event 1 2 1; event 1 3 2; event 1 4 1; version 1 5 0100 "$second"; event 1 6 1; event 1 7 0
  version 1 8 0201 "$third"; event 1 9 258; version 2 3 0100 "$fourth"; event 2 4 1; } | lines one
same "$(programs "$each" "$room/one")" "$(printf 'one\t%s\t%s\t%s\t%s\n' 1 1 0 - 1 2 1 "$first" 1 3 2 - 1 4 1 "$first" 1 5 0 - 1 6 1 "$second" 1 7 0 - 1 8 0 - 1 9 258 "$third" 2 3 0 - 2 4 1 "$fourth")"

fresh "the same number in two files is two programs"
{ version 1 1 0100 "$first"; event 1 3 1; } | lines one
{ version 1 2 0100 "$second"; event 1 3 1; version 1 4 0200 "$first"; event 1 5 2; } | lines two
same "$(programs "$each" "$room/one" "$room/two" | grep -v -- '-$')" "$(printf '%s\t1\t%s\t%s\t%s\n' one 3 1 "$first" two 3 1 "$second" two 5 2 "$first")"
same "$(programs "${question[1]}" "$room/one" "$room/two" | sort)" "$(printf '%s\t%s\t%s\n' NONE 2 3 "$first" 2 2 "$second" 1 1)"

two_batches() { more 40; LAKE_MEMORY=500MB grow; more 80; grow; before=$(rows); }
files() { (cd "$lake" && find . -name '*.parquet' "$@" | sort); }
fullest() { find "$lake" -name '*.parquet' -printf '%h\n' | sort | uniq -c | sort -rn | awk 'NR == 1 { sub(/^ *[0-9]+ /, ""); print }'; }

fresh "a merge keeps every row of the closed days"
two_batches
open=$(files -path '*/1969-12-31/*')
holds test "$(files -not -path '*/1969-12-31/*' -printf '%h\n' | uniq -d | wc -l)" -gt 0
LAKE_MEMORY=500MB merged 1969-12-31; same "$code $(cat "$room/said")" "0 "
same "$(rows)" "$before"
same "$(files -path '*/1969-12-31/*')" "$open"
same "$(files -not -path '*/1969-12-31/*' -printf '%h\n' | uniq -d)" ""
same "$(find "$lake" -name '.merge*' -o -name 'merging.tmp')" ""
files > "$room/once"; merged 1969-12-31; same "$code $(files | cmp - "$room/once" 2>&1)" "0 "
more 90; grow; same "$(rows)" "$(printed)"

fresh "a merge that was stopped is finished or undone"
two_batches
folder=$(fullest); place=${folder#"$lake"/}
journal() { # journal MADE PART...: as merge.sh and the older merge.py write it
  local made=$1 list; shift
  list=$(printf ', "%s"' "$@"); printf '{"folder": "%s", "made": "%s", "old": [%s]}' "$place" "$made" "${list#, }" > "$lake/.merge"
}
mapfile -t parts < <(cd "$folder" && ls)
holds test "${#parts[@]}" -gt 1
echo half > "$folder/merging.tmp"; journal part-0-0.parquet "${parts[@]}"
merged another-day; same "$code" 0; same "$(rows)" "$before"; holds test ! -e "$folder/merging.tmp"
mapfile -t parts < <(cd "$folder" && ls)
cp "$folder/${parts[0]}" "$folder/part-0-0.parquet"; journal part-0-0.parquet "${parts[@]}"
merged another-day; same "$code" 0; same "$(rows)" "$before"; same "$(ls -A "$folder")" part-0-0.parquet

fresh "a merge is killed at each call"
export LAKE_CRASH_AT=0
two_batches; cp -a "$lake" "$room/kept"; tools "$room/tools"
crash "$parquet/merge.sh" "$lake" --today another-day; same "$code" 0
all=$(cat "$room/tools/count"); step=$(((all + 30) / 30)) lake=$room/again
for ((at = 1; at <= all; at += at < 14 ? 1 : step)); do
  rm -rf -- "${room:?}/again"; cp -a "$room/kept" "$lake"; echo 0 > "$room/tools/count"; export LAKE_CRASH_AT=$at
  crash "$parquet/merge.sh" "$lake" --today another-day
  [ "$code" != 0 ] || bad "call $at of $all did not stop it"
  merged another-day; same "$at: $code" "$at: 0"; same "$(rows)" "$before"
done

fresh "what merge.sh refuses"
two_batches; folder=$(fullest); place=${folder#"$lake"/}
mapfile -t parts < <(cd "$folder" && ls)
run "$parquet/merge.sh"; same "$code" 1
run "$parquet/merge.sh" "$lake" --now x; same "$code" 1
run "$parquet/merge.sh" "$room"; same "$code $(cat "$room/said")" "2 merge.sh: $room is no lake"
for names in "../../../raw/events" "part-1-2.parquet/../../x"; do
  journal part-0-0.parquet "$names"; merged another-day; same "$code $(cat "$room/said")" "1 merge.sh: $lake/.merge names another file"
done
place=../raw; journal part-0-0.parquet part-1-1.parquet; merged another-day; same "$code $(cat "$room/said")" "1 merge.sh: $lake/.merge names another folder"
place=${folder#"$lake"/}; journal "${parts[0]}" "${parts[@]}"; merged another-day
same "$code $(cat "$room/said")" "1 merge.sh: $lake/.merge names ${parts[0]} as old and as new"
journal part-0-0.parquet "${parts[@]}"; whole=$(cat "$lake/.merge")
for cut in "${whole%\}}" "${whole%, *}" half; do
  printf %s "$cut" > "$lake/.merge"; merged another-day; same "$code $(cat "$room/said")" "1 merge.sh: $lake/.merge cannot be read"
done
rm "$lake/.merge"; same "$(rows)" "$before"
mkdir -p "$room/lap/1/2/2026-01-01"; : > "$room/lap/marks"; lake=$room/lap
for span in 18446744073709551614-18446744073709551615 7-18446744073709551614; do cp "$folder/${parts[0]}" "$lake/1/2/2026-01-01/part-$span.parquet"; done
merged another-day; same "$code $(cat "$room/said")" "3 merge.sh: the files of $lake/1/2/2026-01-01 overlap"; same "$(files | wc -l)" 2
mv "$lake/1/2/2026-01-01/part-7-18446744073709551614.parquet" "$lake/1/2/2026-01-01/part-9-18446744073709551613.parquet"
merged another-day; same "$code $(files)" "0 ./1/2/2026-01-01/part-9-18446744073709551615.parquet"

fresh "another DuckDB is refused before anything is written"
more 5; printf '#!/bin/sh\necho "v2.0.2 (Other) 0"\n' > "$room/other"; chmod 755 "$room/other"
for other in "$room/other" "$room/none"; do
  LAKE_DUCKDB=$other run "$parquet/lake.sh" "$LAKEPRINT" "$raw" "$lake"; same "$code $(cat "$room/said")" "1 $other is not DuckDB 2.0.1: set LAKE_DUCKDB to its program"
done
holds test ! -e "$lake"
echo "test_lake: $passed passed, $failed failed"
[ "$failed" = 0 ]
