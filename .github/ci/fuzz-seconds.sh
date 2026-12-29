#!/usr/bin/env bash
# .github/ci/fuzz-seconds.sh fetch TABLE | join TABLE OUT MEASURED...: the seconds that the fuzz jobs are cut by (fuzz-cut.sh, fuzz-seeds.sh), kept fresh by the
# full runs of main. `fetch` puts the newest good artifact `fuzz-seconds` of main (GH_TOKEN with actions: read) over the lines of TABLE, the committed
# fuzz-seconds.tsv; a target that only TABLE has keeps its line, and without such an artifact TABLE stays as it is. It never fails the job. `join` writes
# OUT: the lines of TABLE with what a full run measured (MEASURED, files of fuzz-report.sh), half old, half new, since hosted runners differ. A
# broken file is left out; with none left there is no OUT, and the exit status is 1. The table only divides the work: no line in it can drop a target
# (fuzz-test.sh, width-test.sh). Tested by main-red-test.sh.
set -euo pipefail
export LC_ALL=C
table="$2"
good() { [ -s "$1" ] && awk -F'\t' '!(NF == 2 && $1 ~ /^simple\/\/[^ :]+:[^ :]+$/ && $2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000 && !seen[$1]++) { exit 1 }' "$1"; }
case "$1" in
  fetch)
    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT
    urls="$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=fuzz-seconds&per_page=30" --jq '[.artifacts[] | select(.expired | not)
      | select(.workflow_run.head_branch == "main" and .workflow_run.head_repository_id == .workflow_run.repository_id) | .archive_download_url][0:3][]' 2> /dev/null)" || urls=""
    for url in $urls; do
      gh api "$url" > "$work/zip" 2> /dev/null && unzip -p "$work/zip" fuzz-seconds.tsv > "$work/new" 2> /dev/null && good "$work/new" || { echo "fuzz-seconds: $url is not usable"; continue; }
      awk -F'\t' 'NR == FNR { have[$1] = 1; print; next } !($1 in have)' "$work/new" "$table" | sort > "$work/all"
      cp "$work/all" "$table"
      echo "fuzz-seconds: $(wc -l < "$work/new") targets as the last full run of main measured them, $(wc -l < "$table") in all"
      exit 0
    done
    echo "fuzz-seconds: the committed table" ;;
  join)
    out="$3"
    shift 3
    measured=()
    for file in "$@"; do if good "$file"; then measured+=("$file"); else echo "fuzz-seconds: left out: $file"; fi; done
    [ "${#measured[@]}" -gt 0 ] || { echo "fuzz-seconds: nothing was measured"; exit 1; }
    awk -F'\t' '
      input == "old" { old[$1] = $2; next }
      { now[$1] = $2 }
      END { for (target in old) if (!(target in now)) print target "\t" old[target]
            for (target in now) printf "%s\t%.1f\n", target, (target in old) ? (old[target] + now[target]) / 2 : now[target] }' \
      input=old "$table" input=now "${measured[@]}" | sort > "$out"
    echo "fuzz-seconds: $(wc -l < "$out") targets from ${#measured[@]} jobs and the last table" ;;
  *) echo "usage: .github/ci/fuzz-seconds.sh fetch TABLE | join TABLE OUT MEASURED..." >&2; exit 2 ;;
esac
