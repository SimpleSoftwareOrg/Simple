#!/usr/bin/env bash
# .github/ci/fuzz-seconds.sh fetch TABLE | join TABLE OUT MEASURED...: the seconds that the fuzz jobs are cut by (fuzz-cut.sh, fuzz-seeds.sh), kept fresh by the
# full runs of main. A file may start with "# mix ordinary=<N> long=<M>" naming what it was measured with; a file without that line is the legacy
# 20,000-ordinary table. `fetch` puts the newest good artifact `fuzz-seconds` of main (GH_TOKEN with actions: read) over the lines of TABLE, the committed
# fuzz-seconds.tsv (still accepting headerless legacy artifacts of main when TABLE is legacy); a target that only TABLE has keeps its line, and without such
# an artifact TABLE stays as it is. It never fails the job. `join` writes OUT: when TABLE and MEASURED share the same mix, half old, half new, since hosted
# runners differ; when their mix differs, the new seconds are taken whole (targets only in TABLE keep their line). A broken file or one from a different
# mix than the first good measured file is left out; with none left there is no OUT, and the exit status is 1. The table only divides the work: no line in
# it can drop a target (fuzz-test.sh, width-test.sh). Tested by main-red-test.sh.
set -euo pipefail
export LC_ALL=C
table="$2"
mix_re='^# mix ordinary=[1-9][0-9]* long=(0|[1-9][0-9]*)$'
mix_of() {
  local first=""
  [ -s "$1" ] && read -r first < "$1" || true
  if [[ "$first" =~ $mix_re ]]; then printf '%s' "$first"; else printf 'legacy'; fi
}
good() {
  [ -s "$1" ] && awk -F'\t' '
    NR == 1 && /^# mix ordinary=[1-9][0-9]* long=(0|[1-9][0-9]*)$/ { next }
    !(NF == 2 && $1 ~ /^simple\/\/[^ :]+:[^ :]+$/ && $2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000 && !seen[$1]++) { exit 1 }
    { rows++ }
    END { if (!rows) exit 1 }' "$1"
}
rows_of() { grep -c -v '^#' "$1" || true; }
case "$1" in
  fetch)
    old_mix="$(mix_of "$table")"
    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT
    urls="$(gh api "repos/$GITHUB_REPOSITORY/actions/artifacts?name=fuzz-seconds&per_page=30" --jq '[.artifacts[] | select(.expired | not)
      | select(.workflow_run.head_branch == "main" and .workflow_run.head_repository_id == .workflow_run.repository_id) | .archive_download_url][0:3][]' 2> /dev/null)" || urls=""
    for url in $urls; do
      gh api "$url" > "$work/zip" 2> /dev/null && unzip -p "$work/zip" fuzz-seconds.tsv > "$work/new" 2> /dev/null && good "$work/new" || { echo "fuzz-seconds: $url is not usable"; continue; }
      new_mix="$(mix_of "$work/new")"
      if [ "$old_mix" != legacy ] && [ "$new_mix" != "$old_mix" ]; then
        echo "fuzz-seconds: $url is from another mix ($new_mix, want $old_mix)"
        continue
      fi
      {
        [ "$new_mix" = legacy ] || printf '%s\n' "$new_mix"
        awk -F'\t' '
          /^#/ { next }
          input == "new" { have[$1] = 1; print; next }
          !($1 in have)' input=new "$work/new" input=old "$table" | sort
      } > "$work/all"
      cp "$work/all" "$table"
      echo "fuzz-seconds: $(rows_of "$work/new") targets as the last full run of main measured them, $(rows_of "$table") in all"
      exit 0
    done
    echo "fuzz-seconds: the committed table" ;;
  join)
    out="$3"
    shift 3
    measured=()
    new_mix=""
    for file in "$@"; do
      if ! good "$file"; then echo "fuzz-seconds: left out: $file"; continue; fi
      file_mix="$(mix_of "$file")"
      if [ -z "$new_mix" ]; then
        new_mix="$file_mix"
      elif [ "$file_mix" != "$new_mix" ]; then
        echo "fuzz-seconds: left out (other mix): $file"
        continue
      fi
      measured+=("$file")
    done
    [ "${#measured[@]}" -gt 0 ] || { echo "fuzz-seconds: nothing was measured"; exit 1; }
    old_mix="$(mix_of "$table")"
    blend=1
    [ "$old_mix" = "$new_mix" ] || blend=0
    {
      [ "$new_mix" = legacy ] || printf '%s\n' "$new_mix"
      awk -F'\t' -v blend="$blend" '
        /^#/ { next }
        input == "old" { old[$1] = $2; next }
        { now[$1] = $2 }
        END { for (target in old) if (!(target in now)) print target "\t" old[target]
              for (target in now) printf "%s\t%.1f\n", target, (blend && (target in old)) ? (old[target] + now[target]) / 2 : now[target] }' \
        input=old "$table" input=now "${measured[@]}" | sort
    } > "$out"
    echo "fuzz-seconds: $(rows_of "$out") targets from ${#measured[@]} jobs and the last table" ;;
  *) echo "usage: .github/ci/fuzz-seconds.sh fetch TABLE | join TABLE OUT MEASURED..." >&2; exit 2 ;;
esac
