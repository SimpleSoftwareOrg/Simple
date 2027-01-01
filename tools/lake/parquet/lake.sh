#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -ne 3 ]; then
    echo "usage: lake.sh <lakeprint binary> <raw file> <lake directory>" >&2
    exit 1
fi

lakeprint=$1
raw=$2
lake=$3
batch=$lake/.batch
sql=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lake.sql
. "$(dirname "${BASH_SOURCE[0]}")/duckdb.sh"

finish() {
    if [ -d "$batch/out" ]; then
        (cd "$batch/out" && find . -type f -name '*.parquet' | sort) | while IFS= read -r part; do
            mkdir -p "$lake/$(dirname "$part")"
            mv -f "$batch/out/$part" "$lake/$part"
        done
    fi
    if [ -f "$batch/marks" ]; then
        mv -f "$batch/marks" "$lake/marks"
    fi
    sync
    rm -rf "$batch"
}

recover() {
    if [ -f "$batch/ready" ]; then
        finish
    elif [ -e "$batch" ]; then
        rm -rf "$batch"
    fi
}

start_lake() {
    if [ -f "$lake/marks" ]; then
        return
    fi
    if [ -d "$lake" ] && [ -n "$(ls -A "$lake")" ]; then
        echo "lake.sh: $lake has no marks file but is not empty" >&2
        exit 2
    fi
    mkdir -p "$lake"
    : > "$lake/marks"
}

print_batch() {
    local status=0
    mkdir -p "$batch/out"
    "$lakeprint" "$raw" "$lake/marks" > "$batch/printed" || status=$?
    if [ "$status" -ne 0 ]; then
        rm -rf "$batch"
        echo "lake.sh: lakeprint stopped with exit code $status" >&2
        exit 3
    fi
    grep '^[0-9]' "$batch/printed" > "$batch/rows.tsv" || [ "$?" -eq 1 ]
    grep -v '^[0-9]' "$batch/printed" > "$batch/marks" || [ "$?" -eq 1 ]
}

place_parts() { # the folders of the parts that it reads, and the SQL that writes them
    local system kind day first last folder
    while read -r system kind day first last; do
        folder=$batch/out/$system/$kind/$day
        mkdir -p "$folder"
        echo "SET VARIABLE part_system = $system; SET VARIABLE part_kind = $kind; SET VARIABLE part_day = $(duckdb_text "$day");"
        echo "COPY (FROM lake_part()) TO $(duckdb_text "$folder/part-$first-$last.parquet") (FORMAT parquet);"
    done
}

write_parquet() {
    {
        duckdb_limits "$batch/spill"
        echo "SET VARIABLE rows_path = $(duckdb_text "$batch/rows.tsv");"
        cat "$sql"
        echo "SELECT system, kind, day, first_seq, last_seq FROM lake_parts;"
    } | duckdb_run "$batch/rows.db" > "$batch/parts"
    place_parts < "$batch/parts" > "$batch/parts.sql"
    { duckdb_limits "$batch/spill"; cat "$batch/parts.sql"; } | duckdb_run "$batch/rows.db"
}

write_batch() {
    if [ -s "$batch/rows.tsv" ]; then
        write_parquet
    fi
    sync
    : > "$batch/ready"
    sync
}

duckdb_there
start_lake
recover
print_batch
write_batch
finish
