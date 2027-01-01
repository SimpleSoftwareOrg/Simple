#!/usr/bin/env bash
# test_figures.sh: figures.sh on invented machines. Where LAKE_DUCKDB names no DuckDB 2.0.1, the tests that write and read real Parquet files
# are left out and counted as skipped; the others use a program that only writes down what it is told.
set -uo pipefail
export LC_ALL=C
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd) tool=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/figures.sh
. "$here/../../../testtime/until.sh"
real=${LAKE_DUCKDB:-}
work=$(mktemp -d "${LAKE_TEST_TMP:-${TMPDIR:-/tmp}}/figures-it's.XXXXXX")
trap 'rm -rf -- "${work:?}"' EXIT
passed=0 skipped=0 failed=0 name='' count=0 code=0
good() { passed=$((passed + 1)); }
bad() { echo "FAIL: $name: $1" >&2; failed=$((failed + 1)); }
same() { if [ "$1" = "$2" ]; then good; else bad "wanted '${2:0:300}', got '${1:0:300}'"; fi; }
head=at_ms,span_ms,fold,seen,machine,cpu_size,cpu_free,whole
fresh() { name=$1 count=$((count + 1)) room=$work/$count figures=$work/$count/figures lake=$work/$count/lake; mkdir -p "$figures"; }
lines() { # lines MACHINE STAMP [FIRST LINE] < ROWS
  mkdir -p "$figures/$1"
  { echo "${3-$head}"; cat; } > "$figures/$1/hw1m-$2.csv"
}
row() { echo "$((1800000000000 + 60000 * $1)),60000,${4:-mean},60,$2,10,${3-5},1"; } # row MINUTE MACHINE [FREE [FOLD]]
run() { code=0; "$tool" "$@" > "$room/said" 2>&1 || code=$?; }
add() { run add "$figures" "$lake"; }
added() { add; same "$code $(cat "$room/said")" "0 "; }
parquet() { (cd "$lake/minutes" && echo [0-9]*.parquet); }

mkdir "$work/bin"
cat > "$work/bin/teller" <<'T'
#!/usr/bin/env bash
# stands in for DuckDB: keeps what it is told and makes the file that a COPY names
[ "${*: -1}" != --version ] || { echo "v2.0.1 (None) 0"; exit 0; }
said=$(cat)
printf '%s\n' "$said" >> "$TOLD"
made=${said##*) TO \'} made=${made%\' (FORMAT parquet);}
echo "$said" > "${made//\'\'/\'}"
T
chmod 755 "$work/bin/teller"
export LAKE_DUCKDB=$work/bin/teller TOLD=$work/told
told_days() { : > "$TOLD"; add; same "$code $(grep -oE '/\.[0-9]{8}\.next' "$TOLD" | tr -dc '0-9\n' | tr '\n' ' ')" "0 $1"; } # told_days DAYS: these are written, no other

fresh "each day is written once, and again when a file grows, comes or goes"
row 1 one | lines one 20270115T080000000
row 1440 one | lines one 20270116T000000000
told_days "20270115 20270116 "
told_days ""
{ row 1 one; row 2 one; } | lines one 20270115T080000000; touch -d 2026-01-01 "$figures/one/hw1m-20270115T080000000.csv"
told_days "20270115 "
row 1441 two | lines two 20270116T080000000; touch -d 2026-01-01 "$figures/two/hw1m-20270116T080000000.csv"
told_days "20270116 "
mv "$figures/one/hw1m-20270116T000000000.csv" "$room/gone"
told_days "20270116 "
same "$(parquet)" "20270115.parquet 20270116.parquet"
mv "$lake/minutes/20270115.parquet" "$room/lost"
told_days "20270115 "
same "$(cd "$lake/minutes" && echo .[0-9]* .lock)" ".20270115.from .20270116.from .lock"
same "$(stat -c %a "$lake/minutes")" 700

fresh "a day is made of its files and of what was there"
row 1 one | lines one 20270115T080000000
row 1 two | lines two 20270115T090000000
: > "$TOLD"; added
for part in one/hw1m-20270115T080000000.csv two/hw1m-20270115T090000000.csv; do same "$(grep -c "$part" "$TOLD")" 1; done
same "$(grep -c read_parquet "$TOLD")" 0
{ row 1 one; row 2 one; } | lines one 20270115T080000000
: > "$TOLD"; added
same "$(grep -cF "read_parquet('${lake//\'/\'\'}/minutes/20270115.parquet')" "$TOLD")" 1

fresh "a wrong day is named and the others are written"
echo x | lines one 20270114T080000000 something,else
row 1 one | lines one 20270115T080000000
add
same "$code $(cat "$room/said")" "2 figures: 20270114: hw1m-20270114T080000000.csv has another first line"
same "$(parquet)" 20270115.parquet
for first in "" something,else "${head/,whole/}" "${head/fold,seen/seen,fold}" "${head/cpu_size/cpu\') --}" "${head/cpu_size/}"; do
  row 1 one | lines one 20270114T080000000 "$first"; add; same "$code $(parquet)" "2 20270115.parquet"
done

fresh "other names and empty files are passed over"
row 1 one | lines one 20270115T080000000
for other in hw1m-x.csv hw1m-20270115T08.csv hw1s-20270115T080000000.csv hw1m-20270117T080000000.csv.old; do echo x > "$figures/one/$other"; done
: > "$figures/one/hw1m-20270116T080000000.csv"
told_days "20270115 "
fresh "a folder without files"; told_days ""

fresh "columns come from the first line"
row 1 one | lines one 20270115T080000000 "${head/whole/extra,whole}"
: > "$TOLD"; added
wanted="columns = {'at_ms': 'BIGINT', 'span_ms': 'BIGINT', 'fold': 'VARCHAR', 'seen': 'BIGINT', 'machine': 'VARCHAR', 'cpu_size': 'BIGINT', "
same "$(grep -cF "${wanted}'cpu_free': 'BIGINT', 'extra': 'BIGINT', 'whole': 'BIGINT'}) WHERE whole = 1)" "$TOLD")" 1

fresh "wrong words end before anything is started"
while read -r -a words; do
  LAKE_DUCKDB=$room/none run "${words[@]}"; same "$code $(grep -c 'figures.sh add FIGURES LAKE' "$room/said")" "1 1"
done <<< $'\nadd\nsum x y\nask x\nask a b c d e'
run add "$room/none" "$lake"; same "$code $(cat "$room/said")" "2 figures: $room/none is not there"
run ask "$room/none" "$lake"; same "$code $(cat "$room/said")" "2 figures: $room/none is not there"
LAKE_DUCKDB=$room/none run add "$figures" "$lake"; same "$code $(cat "$room/said")" "2 $room/none is not DuckDB 2.0.1: set LAKE_DUCKDB to its program"
if [ -e "$lake" ]; then bad "something was written"; else good; fi

fresh "a second run waits for the first"
row 1 one | lines one 20270115T080000000
mkdir -p "$lake/minutes"
exec 8>> "$lake/minutes/.lock"
flock 8
inode=$(stat -c %i "$lake/minutes/.lock")
"$tool" add "$figures" "$lake" 8>&- & child=$!
if testtime_until grep -qE -- "-> FLOCK .*:$inode " /proc/locks; then good; else bad "it did not wait"; fi
same "$(parquet)" '[0-9]*.parquet'
exec 8>&-
wait "$child"; same "$? $(parquet)" "0 20270115.parquet"

fresh "a question cannot start a program"
printf 'SELECT 1;\n  .shell touch "%s/started"\n' "$room" > "$room/question.sql"; mkdir -p "$lake"
run ask "$room/question.sql" "$lake"; same "$code $(cat "$room/said")" "2 figures: $room/question.sql has a line that begins with a dot"

ask() { # ask SQL [EVENTS VIEWS]: the lines of the answer after the first
  local question=$1
  shift
  printf '%s' "$question" > "$room/question.sql"
  run ask "$room/question.sql" "$lake" "$@"
  if [ "$code" = 0 ]; then tail -n +2 "$room/said"; else cat "$room/said"; fi
}
counts() { same "$(ask 'SELECT count(*) FROM minutes')" "$1"; }

with_duckdb() {
  fresh "lines of two machines and two days"
  { row 1 one; row 2 one; } | lines one 20270115T080000000
  row 1 two "" | lines two 20270115T080000000
  row 1440 one | lines one 20270116T000000000
  added
  same "$(parquet)" "20270115.parquet 20270116.parquet"
  same "$(ask 'SELECT machine, count(*), count(cpu_free), min(time) FROM minutes GROUP BY 1 ORDER BY 1 -- the end')" \
    $'one\t3\t3\t2027-01-15 08:01:00\ntwo\t1\t0\t2027-01-15 08:01:00'
  same "$(head -n 1 "$room/said")" $'machine\tcount_star()\tcount(cpu_free)\tmin("time")'

  fresh "a cut line is left out, a double one counts once, one with a wrong end goes"
  { row 1 one; row 1 one 5 min; row 1 one 5 max; row 1 one; row 2 one | sed 's/1$/0/'; row 3 one | cut -c 1-30; } | lines one 20270115T080000000
  added
  same "$(ask "SELECT string_agg(fold, ' ' ORDER BY fold) FROM minutes")" "max mean min"

  fresh "new lines come in and an old day stays"
  row 1 one | lines one 20270115T080000000; added
  before=$(stat -c %i "$lake/minutes/20270115.parquet"); added
  same "$(stat -c %i "$lake/minutes/20270115.parquet")" "$before"
  { row 1 one; row 2 one; } | lines one 20270115T080000000; added; counts 2
  row 1 late | lines late 20270115T080000000; added; counts 3
  mv "$figures/one/hw1m-20270115T080000000.csv" "$room/gone"
  { row 1 late; row 3 late; } | lines late 20270115T080000000; added
  same "$(ask 'SELECT machine, count(*) FROM minutes GROUP BY 1 ORDER BY 1')" $'late\t2\none\t2'

  fresh "four at once"
  for ((minute = 0; minute < 500; minute += 1)); do row "$minute" one; done | lines one 20270115T080000000
  children=()
  for _ in 1 2 3 4; do "$tool" add "$figures" "$lake" & children+=("$!"); done
  for child in "${children[@]}"; do wait "$child"; same "$?" 0; done
  counts 500

  fresh "a newer program with more columns"
  row 1 one | lines one 20270115T080000000
  row 1 two | sed 's/,1$/,7,1/' | lines two 20270115T080000000 "${head/whole/extra,whole}"
  added
  same "$(ask 'SELECT machine, extra FROM minutes ORDER BY 1')" $'one\t\ntwo\t7'

  fresh "a file that is no text stops only its day"
  mkdir "$figures/one"; printf '\377\376\200\n' > "$figures/one/hw1m-20270114T080000000.csv"
  row 1500 one | lines one 20270116T080000000
  add; same "$code" 2; counts 1

  fresh "events and views beside the figures"
  row 1 one | lines one 20270115T080000000; added
  mkdir -p "$room/events/1/4096/2027-01-15"
  (cd "$room/events/1/4096/2027-01-15" && "$LAKE_DUCKDB" -no-init -no-agent -batch -c "COPY (SELECT 4096 AS kind, 1800000061000000 AS time_us) TO 'part-1-1.parquet'" > "$room/made")
  echo "CREATE VIEW begun AS SELECT make_timestamp(time_us) AS time FROM events WHERE kind = 4096;" > "$room/views.sql"
  same "$(ask "SELECT minutes.time, count(*) FROM minutes JOIN begun ON date_trunc('minute', begun.time) = minutes.time GROUP BY 1" "$room/events" "$room/views.sql")" \
    $'2027-01-15 08:01:00\t1'

  fresh "what is shown, and questions that are none"
  row 1 one | lines one 20270115T080000000; added
  same "$(ask "SELECT NULL AS a, 0 AS b, 'a' || chr(9) || 'b' || chr(10) || 'c\"d,e' || chr(27) || chr(8232) AS c, '' AS d, 'it''s' AS e, 'ж' AS f")" $'\t0\ta b c"d,e  \t\tit\'s\tж'
  same "$(ask 'SELECT 1 AS a WHERE false')$code" 0
  ask "" > "$room/answer"; same "$code $(cat "$room/said")" "2 figures: the file holds no question"
  ask "SELEC" > "$room/answer"; same "$code $(tail -n 1 "$room/said")" "2 figures: the question failed"
}
if [ -n "$real" ]; then LAKE_DUCKDB=$real; with_duckdb; else skipped=1; echo "test_figures: skipped: real Parquet files, for LAKE_DUCKDB names no DuckDB 2.0.1"; fi
echo "test_figures: $passed passed$([ "$skipped" = 0 ] || echo ", $skipped skipped"), $failed failed"
[ "$failed" = 0 ]
