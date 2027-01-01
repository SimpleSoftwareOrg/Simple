#!/usr/bin/env bash
# duckdb.sh: DuckDB's own program for lake.sh, merge.sh and ../figures/figures.sh, which read this file. LAKE_DUCKDB names it.

duckdb_there() { # says what is wrong unless it is the one version that writes our lakes
  local said=""
  said=$("${LAKE_DUCKDB:-duckdb}" -no-agent --version 2> /dev/null) || true
  [[ $said == "v2.0.1 "* ]] || { echo "${LAKE_DUCKDB:-duckdb} is not DuckDB 2.0.1: set LAKE_DUCKDB to its program" >&2; return 1; }
}

duckdb_run() { # duckdb_run [OPTION]... < SQL: stops at the first mistake
  "${LAKE_DUCKDB:-duckdb}" -no-init -no-agent -batch -bail -noheader -list -separator ' ' "$@"
}

duckdb_text() { # duckdb_text WORD: as a text of SQL
  local mark="'"
  printf %s "$mark${1//$mark/$mark$mark}$mark"
}

duckdb_limits() { # duckdb_limits FOLDER: the most it may hold, and where the rest goes
  [ -z "${LAKE_MEMORY:-}" ] || echo "SET memory_limit = $(duckdb_text "$LAKE_MEMORY"); SET temp_directory = $(duckdb_text "$1");"
}
