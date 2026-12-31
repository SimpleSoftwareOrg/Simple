#!/usr/bin/env bash
# Guard against new Python files and python/uv/pip calls (left.tsv beside this script).
# Exit 0: within ceilings. Exit 1: finding (new, raised, or gone). Exit 2: cannot judge.
set -uo pipefail
export LC_ALL=C
die() { printf 'no-python: %s\n' "$1" >&2; exit 2; }
advice="No Python in this repository (owner's rule, 31 December 2026): write it in C or shell."
moved=" (a renamed or moved Python file counts as new)"
mode=check base=""
while [ $# -gt 0 ]; do
  case "$1" in
    --write) mode=write; shift ;;
    --base) [ $# -ge 2 ] || die "missing revision for --base"; base="$2"; shift 2 ;;
    *) die "usage: check.sh [--write] [--base REV]" ;;
  esac
done
root="$(git rev-parse --show-toplevel 2>/dev/null)" && root="$(cd "$root" && pwd -P)" || die "not inside a git repository"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)" || die "cannot locate script directory"
case "$here" in "$root"/*) list="${here#"$root"/}/left.tsv" ;; *) list="left.tsv" ;; esac
cd "$root" || die "cannot enter repository root"
read_ok='/^(#|$)/ { next }; NF != 3 || ($1 != "lines" && $1 != "calls") || $3 !~ /^[0-9]+$/ { exit 2 }
  { key = $1 SUBSEP $2; if (key in seen) exit 2; seen[key] = $3 }'
work="$(mktemp -d "${TMPDIR:-/tmp}/nopython.XXXXXX")" || die "cannot create temp directory"
trap 'rm -rf -- "$work"' EXIT
bfile=""
if [ -n "$base" ]; then
  git rev-parse --verify "${base}^{commit}" >/dev/null 2>&1 || die "unknown base revision $base"
  if git show "$base:$list" > "$work/base.tsv" 2>/dev/null; then
    awk -F'\t' "$read_ok" "$work/base.tsv" || die "invalid $list at $base"; bfile="$work/base.tsv"
  fi
fi
has_list=0
if [ -e "$list" ] || [ -L "$list" ]; then
  [ -f "$list" ] && [ -r "$list" ] || die "unreadable $list"
  awk -F'\t' "$read_ok" "$list" || die "invalid $list"; has_list=1
elif [ -n "$bfile" ]; then
  printf 'no-python: missing %s, which exists at %s; restore it (a new list cannot replace it)\n' "$list" "$base" >&2; exit 1
elif [ "$mode" = check ]; then
  die "missing $list; to begin, run --write to create the first list"
fi
[ "$has_list" -eq 0 ] || [ "$mode" != write ] || [ -z "$base" ] || die "cannot combine --write and --base"
[ "$has_list" -eq 0 ] || [ -z "$base" ] || [ -n "$bfile" ] || die "cannot read $list at $base"
git ls-files -s | awk -F'\t' '$1 ~ /^100/ { print $2 }' > "$work/tracked" || die "git ls-files failed"
grep -iE '\.(py[a-z]?|ipynb|whl)$|(^|/)(requirements[^/]*\.txt|pyproject\.toml|pipfile[^/]*|(uv|poetry)\.lock|tox\.ini)$' "$work/tracked" > "$work/py" || [ $? -eq 1 ] || die "grep failed"
pre=py; rc=0; : > "$work/sheb"
git grep -IlF -e "${pre}thon" -e "${pre}py" -e "u""vx" -e "${pre}test" -e "pi""p" -e 'u''v ' -- . ':!*.py' ':!*.pyi' ':!*.pyw' ':!*.pyx' ':!*.ipynb' ':!*.whl' > "$work/cand" 2>"$work/err" || rc=$?
[ "$rc" -le 1 ] && [ ! -s "$work/err" ] || die "git grep failed: $(cat "$work/err")"
awk -v sheb="$work/sheb" 'NR == FNR { skip[$0] = 1; next }; $0 in skip { next }
  { ret = (getline row < $0); if (ret < 0) exit 2; close($0)
    if (ret > 0 && tolower(row) ~ /^#!.*python/) print $0 > sheb; else if (tolower($0) !~ /\.md$/) print $0 }' "$work/py" "$work/cand" > "$work/scan" || die "cannot read candidate file"
cat "$work/sheb" >> "$work/py"; sort -u "$work/py" -o "$work/py"
awk '{ file = $0; lines = 0; while ((ret = (getline row < file)) > 0) lines++; if (ret < 0) exit 2
  close(file); print "lines\t" file "\t" lines "\t1" }' "$work/py" > "$work/now.tsv" || die "cannot read Python file"
export NP_PAT='(^|[^a-z0-9_-])((python[0-9.]*|pypy[0-9.]*)([[:space:]]+(-[^>[:space:]]|-[[:space:]]|-$|<|"|'\''|\$|[^[:space:]]*/|[^[:space:]]*\.py[a-z]?([^a-z0-9_]|$))|"[[:space:]]*,)|([u]vx|[p]ytest|(pip[0-9.]*|pipx|uv)[[:space:]]+(add|download|install|lock|pip|run|sync|tool|venv|wheel))([^a-z0-9_]|$))'
: > "$work/hits"; : > "$work/err"; rc=0
xargs -r -d '\n' sh -c 'git --literal-pathspecs grep -nIiE "$NP_PAT" -- "$@"; code=$?; [ "$code" -le 1 ] || exit "$code"' _ < "$work/scan" > "$work/hits" 2>"$work/err" || rc=$?
[ "$rc" -eq 0 ] && [ ! -s "$work/err" ] || die "git grep failed: $(cat "$work/err")"
awk -F: 'BEGIN { pat = ENVIRON["NP_PAT"] }
  { file = $1; lno = $2; row = $0; sub(/^[^:]*:[^:]*:/, "", row)
    if (row ~ /^[[:space:]]*(#|\/\/|\/\*|\*)/) next; low = tolower(row)
    while (match(low, pat) && RLENGTH > 0) { if (!(file in first)) first[file] = lno; calls[file]++; low = substr(low, RSTART + RLENGTH) } }
  END { for (file in calls) print "calls\t" file "\t" calls[file] "\t" first[file] }' "$work/hits" >> "$work/now.tsv" || die "cannot count calls"
sort -t $'\t' -k1,1 -k2,2 "$work/now.tsv" -o "$work/now.tsv"
if [ "$has_list" -eq 1 ]; then
  awk -F'\t' -v mode="$mode" -v list="$list" -v bfile="$bfile" -v advice="$advice" -v moved="$moved" '
    FILENAME == list { if (/^(#|$)/) next; key = $1 SUBSEP $2; old[key] = $3 + 0; olno[key] = FNR; next }
    bfile != "" && FILENAME == bfile { if (/^(#|$)/) next; bl[$1 SUBSEP $2] = $3 + 0; next }
    { key = $1 SUBSEP $2; cur = $3 + 0; lno = $4; seen[key] = 1; note = ($1 == "lines" ? moved : ""); tag = (mode == "write" ? " (--write refuses)" : "")
      if (!(key in old)) { printf "%s:%s: no-python: new %s entry (%d)%s%s; %s\n", $2, lno, $1, cur, note, tag, advice; bad = 1 }
      else if (cur > old[key]) { printf "%s:%s: no-python: %s grew (%d -> %d)%s; %s\n", $2, ($1 == "lines" ? old[key] + 1 : lno), $1, old[key], cur, tag, advice; bad = 1 } }
    END { if (mode == "write") exit bad + 0
      for (key in old) { split(key, parts, SUBSEP); note = (parts[1] == "lines" ? moved : "")
        if (!(key in seen)) { printf "%s:1: no-python: %s gone (was %d); remove its line from %s\n", parts[2], parts[1], old[key], list; bad = 1 }
        if (bfile != "" && !(key in bl)) { printf "%s:%d: no-python: new entry %s %s (%d) not in base%s; %s\n", list, olno[key], parts[1], parts[2], old[key], note, advice; bad = 1 }
        else if (bfile != "" && old[key] > bl[key]) { printf "%s:%d: no-python: entry %s %s raised (%d -> %d) vs base; %s\n", list, olno[key], parts[1], parts[2], bl[key], old[key], advice; bad = 1 } }
      exit bad + 0 }' "$list" ${bfile:+"$bfile"} "$work/now.tsv" || exit 1
fi
[ "$mode" = write ] || exit 0
{ printf '# kind\tfile\tcount\n'; cut -f1-3 "$work/now.tsv"; } > "$work/out.tsv" && mv "$work/out.tsv" "$list" || die "cannot write $list"
printf 'no-python: wrote %d entries to %s\n' "$(wc -l < "$work/now.tsv")" "$list"
