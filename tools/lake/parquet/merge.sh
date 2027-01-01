#!/usr/bin/env bash
# merge.sh LAKE [--today DAY]: puts the part files of each system, kind and closed day into one file.
# Never beside lake.sh. Exit codes: 0 done, 1 usage or a step failed, 2 LAKE is no lake, 3 files overlap or counts differ.
set -euo pipefail
export LC_ALL=C
. "$(dirname "${BASH_SOURCE[0]}")/duckdb.sh"
stop() { echo "merge.sh: $2" >&2; exit "$1"; }
usage() { echo "usage: merge.sh LAKE [--today DAY]" >&2; exit 1; }

today=$(date -u +%F)
if [ "$#" = 3 ] && [ "$2" = --today ]; then today=$3; elif [ "$#" != 1 ]; then usage; fi
lake=$1
journal=$lake/.merge
part='^part-[0-9]+-[0-9]+\.parquet$'

below() { # below ONE OTHER: whole numbers of up to 20 digits, which bash cannot hold
  [ "${#1}" -lt "${#2}" ] || { [ "${#1}" = "${#2}" ] && [[ $1 < $2 ]]; }
}

finish() { # a merge that was stopped: the old files go if the new one is there, else the half one goes
  local words=() folder made name
  [ -e "$journal" ] || return 0
  [[ $(tail -n 1 -- "$journal") == *']}' ]] || stop 1 "$journal cannot be read"
  mapfile -t words < <(grep -oE '"[^"]*"' "$journal" | tr -d '"')
  [ "${words[0]:-}" = folder ] && [ "${words[2]:-}" = made ] && [ "${words[4]:-}" = old ] || stop 1 "$journal cannot be read"
  [[ ${words[1]} =~ ^[0-9]+/[0-9]+/[0-9a-z-]+$ ]] || stop 1 "$journal names another folder"
  for name in "${words[3]}" "${words[@]:5}"; do [[ $name =~ $part ]] || stop 1 "$journal names another file"; done
  for name in "${words[@]:5}"; do [ "$name" != "${words[3]}" ] || stop 1 "$journal names $name as old and as new"; done
  folder=$lake/${words[1]} made=${words[3]}
  if [ -e "$folder/$made" ]; then
    for name in "${words[@]:5}"; do rm -f -- "${folder:?}/${name:?}"; done
  fi
  rm -f -- "${folder:?}/merging.tmp"
  sync "$folder"
  rm -- "${lake:?}/.merge"
  sync "$lake"
}

made_name() { # made_name FOLDER PART...: $made is the name of all of them together
  local folder=$1 first="" last="" low high
  shift
  while read -r low high; do
    [ -z "$last" ] || below "$last" "$low" || stop 3 "the files of $folder overlap"
    first=${first:-$low} last=$high
  done < <(printf '%s\n' "$@" | sed -E 's/^part-0*([0-9]+)-0*([0-9]+)\.parquet$/\1 \2/' | sort -n -k 1,1 -k 2,2)
  made=part-$first-$last.parquet
}

write_folder() { # write_folder FOLDER PART...: the SQL that writes them as one file beside them and says whether it has all rows
  local listed="" name place
  place=$(duckdb_text "$1/")
  shift
  for name in "$@"; do listed+="${listed:+, }${place%?}$name'"; done
  listed="read_parquet([$listed], union_by_name = true)" name="${place%?}merging.tmp'"
  echo "COPY (SELECT * FROM $listed ORDER BY seq) TO $name (FORMAT parquet);"
  echo "SELECT (SELECT count(*) FROM $listed) = (SELECT count(*) FROM read_parquet($name));"
}

replace_folder() { # replace_folder FOLDER MADE PART...: the written file takes the place of these
  local folder=$1 made=$2 listed
  shift 2
  sync "$folder/merging.tmp"
  listed=$(printf ', "%s"' "$@")
  printf '{"folder": "%s", "made": "%s", "old": [%s]}' "${folder#"$lake"/}" "$made" "${listed#, }" > "$journal.tmp"
  sync "$journal.tmp"
  mv -fT -- "$journal.tmp" "$journal"
  sync "$lake"
  mv -fT -- "$folder/merging.tmp" "$folder/$made"
  sync "$folder"
  finish
}

[ -f "$lake/marks" ] || stop 2 "$lake is no lake"
duckdb_there
finish
shopt -s nullglob
merge_group() { # merges $folders with one start of DuckDB
  local sql at counted parts made
  local names=()
  sql=$(duckdb_limits "$lake/.merge-spill")
  for at in "${!folders[@]}"; do
    read -r -a parts <<< "${olds[at]}"
    made_name "${folders[at]}" "${parts[@]}"
    names+=("$made") sql+=$'\n'$(write_folder "${folders[at]}" "${parts[@]}")
  done
  counted=$(duckdb_run -noheader <<< "$sql")
  mapfile -t counted <<< "$counted"
  for at in "${!folders[@]}"; do
    [ "${counted[at]:-}" = true ] || stop 3 "the merged file of ${folders[at]} has another number of rows"
    read -r -a parts <<< "${olds[at]}"
    replace_folder "${folders[at]}" "${names[at]}" "${parts[@]}"
  done
}

folders=() olds=() group=40
for folder in "$lake"/[0-9]*/[0-9]*/*; do
  [ "${folder##*/}" != "$today" ] || continue
  parts=()
  for path in "$folder"/part-*.parquet; do [[ ${path##*/} =~ $part ]] && parts+=("${path##*/}"); done
  [ "${#parts[@]}" -gt 1 ] || continue
  folders+=("$folder") olds+=("${parts[*]}")
  [ "${#folders[@]}" -lt "$group" ] || { merge_group; folders=() olds=(); }
done
[ "${#folders[@]}" = 0 ] || merge_group
