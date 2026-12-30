#!/usr/bin/env bash
# .github/ci/places.sh FROM MANY FIRST COUNT [LENT]: COUNT different places of FROM to FROM + MANY - 1 for the test or fuzz jobs of a run, one a line,
# the best first. A place is the concurrency group rb-legs-<place>, and one job at a time has it. GitHub says which are held
# (GET /repos/O/R/actions/concurrency_groups, `actions: read`): the free ones come first, in their order from FROM + FIRST on; then the held
# ones, that with the fewest jobs first, and of these that whose job has it longest. Without an answer (no GH_TOKEN, an error, 20 s) they are
# FROM + FIRST and those after it, as before 30 December 2026: the choice changes when a job starts, never what runs. That formula does not look:
# on 29 December 20 of 62 merge groups lost 2 to 22 minutes to places held by another group, while 17 of the 41 stood empty.
# LENT is FROM/MANY/KEEP, places of others: when too few of the own ones are free, free ones of these come next, before the held own ones, but only
# so many that KEEP of them stay free for the others. Without an answer nothing is lent.
set -euo pipefail
export LC_ALL=C
[ $# -ge 4 ] && [ $# -le 5 ] && [[ "$1 $2 $3 $4" =~ ^[0-9]+\ [1-9][0-9]*\ [0-9]+\ [0-9]+$ ]] && [ "$4" -le "$2" ] && [[ "${5:-}" =~ ^([0-9]+/[1-9][0-9]*/[0-9]+)?$ ]] ||
  { echo "usage: .github/ci/places.sh FROM MANY FIRST COUNT [FROM/MANY/KEEP], COUNT at most MANY" >&2; exit 2; }
from=$1 many=$2 first=$3 count=$4 lent="${5:-}" groups="repos/${GITHUB_REPOSITORY:-}/actions/concurrency_groups"
[ "$count" -gt 0 ] || exit 0
ask() { [ -n "${GH_TOKEN:-}" ] && timeout 20 gh api "$@" 2> /dev/null; }
in_order() { for ((k = 0; k < many; k++)); do echo $((from + (first + k) % many)); done; }
if ! held="$(ask --paginate "$groups?per_page=100" --jq '.concurrency_groups[] | select(.group_name | test("^rb-legs-[0-9]+$")) | "\(.group_name[8:])\t\(.last_acquired_at)"')"; then
  echo "places: GitHub does not say which places are held, so $count from $((from + first % many)) on" >&2
  sed "${count}q" < <(in_order)
  exit 0
fi
# FREE, or how many jobs a held place has; since when; the order; the place
table="$(awk -F'\t' 'FILENAME == "-" { since[$1] = $2; next } { print ($1 in since ? 1 : 0) "\t" since[$1] "\t" FNR "\t" $1 }' - <(in_order) <<< "$held")"
free="$(grep -c '^0' <<< "$table" || true)"
if [ "$free" -lt "$count" ] && [ -n "$lent" ]; then
  IFS=/ read -r lent_from lent_many keep <<< "$lent"
  others="$(awk -F'\t' -v OFS='\t' -v from="$lent_from" -v many="$lent_many" -v first="$first" -v keep="$keep" -v wanted="$((count - free))" '
    { held[$1] = 1 }
    END {
      for (k = 0; k < many; k++) { place = from + (first + k) % many; if (!(place in held)) empty[++n] = place }
      for (k = 1; k <= n - keep && k <= wanted; k++) print "0.5", "", k, empty[k] # after the free own ones, before the held
    }' <<< "$held")"
  [ -z "$others" ] || { table+=$'\n'"$others"; free=$((free + $(wc -l <<< "$others"))); echo "places: $(wc -l <<< "$others") lent of $lent" >&2; }
fi
if [ "$free" -lt "$count" ]; then
  export -f ask
  export groups GH_TOKEN
  jobs="$(awk -F'\t' '$1 == 1 { print $4 }' <<< "$table" | xargs -r -P 8 -I{} bash -c 'n="$(ask "$groups/rb-legs-{}" --jq .total_count)" && [[ "$n" =~ ^[0-9]+$ ]] && printf "%s\t%s\n" {} "$n" || true')"
  table="$(awk -F'\t' -v OFS='\t' 'FILENAME == "-" { jobs[$1] = $2; next } $1 == 1 && $4 in jobs && jobs[$4] > 1 { $1 = jobs[$4] } { print }' - <(printf '%s\n' "$table") <<< "$jobs")"
fi
echo "places: $free are free, $count wanted" >&2
sort -t $'\t' -k1,1n -k2,2 -k3,3n <<< "$table" | cut -f4 | sed -n "1,${count}p"
