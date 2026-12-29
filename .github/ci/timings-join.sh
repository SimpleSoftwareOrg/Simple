#!/usr/bin/env bash
# .github/ci/timings-join.sh OLD OUT MEASURED...: joins what one run's test shards measured (MEASURED, files of timings.sh) with the last
# timings (OLD) into OUT, the timings plan.sh shards by next. A package both have gets the mean of the two: hosted runners differ up to
# twofold in speed, so one run decides only half. A package only one of them has keeps that time. The same holds for the run of a test
# ("PACKAGE:TEST"). Of a package that several shards measured, the longest time counts, without the runs of its tests: those differ from shard to
# shard when a package was cut (plan.sh), so all of them are added to it. A part of a package builds only the tests it runs, so for the building of a
# package that several shards measured the last timing stands when it is longer. A MEASURED file that is missing or broken (timings-ok.sh) is left
# out, so its packages keep their old times; with none left there is no OUT, and the exit status is 1.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
old="$1" out="$2"
shift 2
good=()
for file in "$@"; do
  if "$here/timings-ok.sh" "$file"; then good+=("$file"); else echo "timings-join: left out: $file"; fi
done
[ "${#good[@]}" -gt 0 ] || { echo "timings-join: nothing was measured"; exit 1; }
"$here/timings-ok.sh" "$old" || old=/dev/null
awk -F'\t' -v OFS='\t' '
  table == "old" { key = $1 OFS $2; before[key] = $3; colon = index(key, ":"); if (colon) ran[substr(key, 1, colon - 1)] += $3; next }
  { key = $1 OFS $2; colon = index(key, ":") }
  !colon { file[key, FILENAME] = $3; if (!((FILENAME, key) in seen)) { seen[FILENAME, key] = 1; shards[key]++; row[++rows] = key SUBSEP FILENAME } next }
  { runs[substr(key, 1, colon - 1), FILENAME] += $3; if (!(key in now) || $3 + 0 > now[key] + 0) now[key] = $3 }
  END {
    for (key in now) all[substr(key, 1, index(key, ":") - 1)] += now[key]
    for (i = 1; i <= rows; i++) { split(row[i], at, SUBSEP); rest = file[row[i]] - runs[row[i]]; if (!(at[1] in built) || rest > built[at[1]]) built[at[1]] = rest }
    for (key in built) if (shards[key] > 1 && (key in before) && before[key] - ran[key] > built[key]) built[key] = before[key] - ran[key]
    for (key in built) now[key] = (built[key] > 0 ? built[key] : 0) + all[key]
    for (key in before) if (!(key in now)) print key, before[key]
    for (key in now) printf "%s\t%.1f\n", key, (key in before) ? (before[key] + now[key]) / 2 : now[key]
  }' table=old "$old" table=now "${good[@]}" | LC_ALL=C sort > "$out"
echo "timings-join: $(wc -l < "$out") mode-package pairs from ${#good[@]} shards and the last timings"
