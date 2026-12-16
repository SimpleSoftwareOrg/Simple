#!/usr/bin/env bash
# .github/ci/timings-ok.sh FILE: exit 0 when FILE is a table of shard timings: at least one line, and every line
# "MODE<TAB>PACKAGE<TAB>SECONDS" with MODE release or san. timings-fetch.sh and timings-join.sh take no other file.
set -uo pipefail
[ -s "$1" ] && awk -F'\t' '!(NF == 3 && ($1 == "release" || $1 == "san") && $2 ~ /^[^ ]+$/ && $3 ~ /^[0-9]+(\.[0-9]+)?$/) { exit 1 }' "$1"
