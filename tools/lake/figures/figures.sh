#!/usr/bin/env bash
# figures.sh add FIGURES LAKE | ask FILE.sql LAKE [EVENTS [VIEWS.sql]]
#
# Puts the minute lines of tools/hwmeter from several machines into one Parquet file a day, and answers a question over them and the
# events of a lake of tools/lake/parquet. Exit codes: 0 done, 1 usage, 2 a folder, file or question cannot be used.
set -euo pipefail
export LC_ALL=C
umask 077
shopt -s nullglob
. "$(dirname "${BASH_SOURCE[0]}")/../parquet/duckdb.sh"
stop() { echo "figures: $1" >&2; exit 2; }

columns_of() { # columns_of FILE: from its first line, so a newer hwmeter with more of them needs no change here
  head -n 1 -- "$1" | awk -F , -v mark="'" '
    { for (at = 1; at <= NF; at++) {
        if ($at !~ /^[a-z0-9_]+$/) exit
        said = said (at > 1 ? ", " : "") mark $at mark ": " mark ($at == "fold" || $at == "machine" ? "VARCHAR" : "BIGINT") mark
      }
      good = /^at_ms,span_ms,fold,seen,machine,/ && $NF == "whole" }
    END { if (!good) exit 1; print said }'
}

files_of() { # files_of FIGURES: a line for each file, the UTC day it was begun and its place. A line of midnight may belong to the day before
  local path
  for path in "$1"/*/hw1m-*.csv; do
    if [[ ${path##*/} =~ ^hw1m-([0-9]{8})T[0-9]{9}\.csv$ ]] && [ -s "$path" ]; then printf '%s\t%s\n' "${BASH_REMATCH[1]}" "$path"; fi
  done
}

sign_of() { # changes when a file comes, grows or goes, whatever its time says: files of other machines keep their old times
  local path folder
  for path in "${sources[@]}"; do folder=${path%/*}; echo "${folder##*/}/${path##*/} $(stat -c %s -- "$path")"; done
}

write_day() { # write_day FOLDER DAY: the lines of the files and those of the day's Parquet file, each once, so a line stays when its file has gone
  local target=$1/$2.parquet beside=$1/.$2.next path columns union=""
  for path in "${sources[@]}"; do
    columns=$(columns_of "$path") || { echo "${path##*/} has another first line"; return 1; }
    union+="${union:+ UNION ALL BY NAME }(SELECT * FROM read_csv($(duckdb_text "$path"), header = true, delim = ',', auto_detect = false, "
    union+="ignore_errors = true, columns = {$columns}) WHERE whole = 1)"
  done
  [ ! -e "$target" ] || union+=" UNION ALL BY NAME (SELECT * FROM read_parquet($(duckdb_text "$target")))"
  echo "COPY (SELECT DISTINCT ON (machine, at_ms, fold) * FROM ($union) ORDER BY machine, at_ms, fold) TO $(duckdb_text "$beside") (FORMAT parquet);" |
    duckdb_run 2>&1 && mv -fT -- "$beside" "$target"
}

add() { # writes each day again whose files are not as they were. A day that cannot be read does not stop the others
  local folder=$2/minutes files day said wrong="" days sources
  mkdir -p -- "$folder"
  exec 9>> "$folder/.lock"
  flock 9
  files=$(files_of "$1")
  mapfile -t days < <([ -z "$files" ] || cut -f 1 <<< "$files" | sort -u)
  for day in "${days[@]}"; do
    mapfile -t sources < <(awk -F '\t' -v day="$day" '$1 == day { print substr($0, length(day) + 2) }' <<< "$files")
    if [ -e "$folder/$day.parquet" ] && sign_of | cmp -s - "$folder/.$day.from"; then continue; fi
    sign_of > "$folder/.$day.seen"
    if said=$(write_day "$folder" "$day"); then
      mv -fT -- "$folder/.$day.seen" "$folder/.$day.from"
    else
      wrong+="${wrong:+; }$day: ${said//$'\n'/ }"
    fi
  done
  [ -z "$wrong" ] || stop "$wrong"
}

text_of() { # text_of FILE: its SQL; a line with a dot in front would be a command of DuckDB's program, which can start others
  ! grep -qE '^[[:space:]]*\.' -- "$1" || stop "$1 has a line that begins with a dot"
  cat -- "$1"
  printf '\n;\n'
}

show() { # CSV to lines with tabs; signs that are not for reading become blanks
  awk '
    function put() {
      gsub(/[\001-\037\177]|\302[\200-\237]|\342\200[\213-\217\250-\256]|\342\201[\246-\251]/, " ", field)
      line = line (count++ ? "\t" : "") field; field = ""
    }
    { rest = $0 ","
      if (inside) field = field " "
      while (rest != "") {
        if (inside) {
          at = index(rest, "\"")
          if (!at) { field = field substr(rest, 1, length(rest) - 1); break }
          field = field substr(rest, 1, at - 1); rest = substr(rest, at + 1)
          if (substr(rest, 1, 1) == "\"") { field = field "\""; rest = substr(rest, 2) } else inside = 0
        } else if (substr(rest, 1, 1) == "\"") { inside = 1; rest = substr(rest, 2) }
        else { at = index(rest, ","); field = field substr(rest, 1, at - 1); put(); rest = substr(rest, at + 1) }
      }
      if (!inside) { print line; line = ""; count = 0; seen = 1 }
    }
    END { exit seen ? 0 : 3 }'
}

ask() { # runs the question with the view `minutes`, and with `events` and the typed views when there are events
  local codes=() sql
  sql=$(
    echo "CREATE VIEW minutes AS SELECT *, make_timestamp(at_ms * 1000) AS time FROM read_parquet($(duckdb_text "$2/minutes/*.parquet"), union_by_name = true);"
    [ "$#" -lt 3 ] || echo "CREATE VIEW events AS SELECT * FROM read_parquet($(duckdb_text "$3/*/*/*/*.parquet"), union_by_name = true);"
    [ "$#" -lt 4 ] || text_of "$4"
    text_of "$1"
  ) || exit 2
  duckdb_run -csv -header -nullvalue '' <<< "$sql" | show && return
  codes=("${PIPESTATUS[@]}")
  [ "${codes[0]}" = 0 ] || stop "the question failed"
  stop "the file holds no question"
}

case "${1:-} $#" in
  "add 3") [ -e "$2" ] || stop "$2 is not there" ;;
  "ask "[3-5]) for path in "${@:2}"; do [ -e "$path" ] || stop "$path is not there"; done ;;
  *) sed -n '2,5s/^# \{0,1\}//p' "${BASH_SOURCE[0]}" >&2; exit 1 ;;
esac
duckdb_there || exit 2
"$@"
