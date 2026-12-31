#!/usr/bin/env bash
# Guard against new Python files and python/uv/pip calls (tools/nopython/left.tsv).
# Exit 0: matches list. Exit 1: finding (new, raised, lowered, or gone). Exit 2: cannot judge.
set -uo pipefail
export LC_ALL=C
die() { printf 'no-python: %s\n' "$1" >&2; exit 2; }
mode=check base="" list="tools/nopython/left.tsv"
while [ $# -gt 0 ]; do
  case "$1" in
    --write) mode=write; shift ;;
    --base) [ $# -ge 2 ] || die "missing revision for --base"; base="$2"; shift 2 ;;
    *) die "usage: tools/nopython/check.sh [--write] [--base REV]" ;;
  esac
done
[ "$mode" != write ] || [ -z "$base" ] || die "cannot combine --write and --base"
root="$(git rev-parse --show-toplevel 2>/dev/null)" || die "not inside a git repository"
cd "$root" || die "cannot enter repository root"
[ -f "$list" ] && [ -r "$list" ] || die "missing or unreadable $list"
work="$(mktemp -d "${TMPDIR:-/tmp}/nopython.XXXXXX")" || die "cannot create temp directory"
trap 'rm -rf -- "$work"' EXIT
read_ok='
  /^(#|$)/ { next }
  NF != 3 || ($1 != "lines" && $1 != "calls") || $3 !~ /^[0-9]+$/ { exit 2 }
  { key = $1 SUBSEP $2; if (key in seen) exit 2; seen[key] = $3 }'
awk -F'\t' "$read_ok" "$list" || die "invalid $list"
bfile=""
if [ -n "$base" ]; then
  git rev-parse --verify "${base}^{commit}" >/dev/null 2>&1 || die "unknown base revision $base"
  bfile="$work/base.tsv"
  git show "$base:$list" > "$bfile" 2>/dev/null || die "cannot read $list at $base"
  awk -F'\t' "$read_ok" "$bfile" || die "invalid $list at $base"
fi
git ls-files -s | awk -F'\t' '$1 ~ /^100/ { print $2 }' > "$work/tracked" || die "git ls-files failed"
grep -iE '\.pyi?$' "$work/tracked" > "$work/py" || [ $? -eq 1 ] || die "grep failed"
rc=0; git grep -nIiE '^#!.*python' -- . ':!*.py' ':!*.pyi' ':!gate' > "$work/shebang" 2>"$work/err" || rc=$?
[ "$rc" -le 1 ] && [ ! -s "$work/err" ] || die "git grep failed: $(cat "$work/err")"
awk -F: '$2 == 1 { print $1 }' "$work/shebang" >> "$work/py"
sort -u "$work/py" -o "$work/py"
awk '{ file = $0; lines = 0
  while ((ret = (getline row < file)) > 0) lines++
  if (ret < 0) exit 2
  close(file); print "lines\t" file "\t" lines "\t1"
}' "$work/py" > "$work/now.tsv" || die "cannot read Python file"
export NP_PAT='(^|[^a-z0-9_-])((python[0-9.]*|pypy[0-9.]*)([[:space:]]+(-[^>[:space:]]|-[[:space:]]|-$|<|"|'\''|\$|[^[:space:]]*/|[^[:space:]]*\.pyi?([^a-z0-9_]|$))|"[[:space:]]*,)|([u]vx|[p]ytest|(pip[0-9.]*|pipx|uv)[[:space:]]+(add|download|install|lock|pip|run|sync|tool|venv|wheel))([^a-z0-9_]|$))'
rc=0; git grep -nIiE "$NP_PAT" -- . ':!*.md' ':!*.py' ':!*.pyi' ':!gate' > "$work/hits" 2>"$work/err" || rc=$?
[ "$rc" -le 1 ] && [ ! -s "$work/err" ] || die "git grep failed: $(cat "$work/err")"
awk -F: 'BEGIN { pat = ENVIRON["NP_PAT"] }
  NR == FNR { ispy[$0] = 1; next }
  { file = $1; lno = $2; row = $0; sub(/^[^:]*:[^:]*:/, "", row)
    if ((file in ispy) || tolower(file) ~ /\.md$/ || row ~ /^[[:space:]]*(#|\/\/|\/\*|\*)/) next
    low = tolower(row)
    while (match(low, pat) && RLENGTH > 0) {
      if (!(file in first)) first[file] = lno
      calls[file]++; low = substr(low, RSTART + RLENGTH) } }
  END { for (file in calls) print "calls\t" file "\t" calls[file] "\t" first[file] }
' "$work/py" "$work/hits" >> "$work/now.tsv" || die "cannot count calls"
sort -t $'\t' -k1,1 -k2,2 "$work/now.tsv" -o "$work/now.tsv"
if [ "$mode" = write ]; then
  awk -F'\t' 'NR == FNR { if (/^(#|$)/) next; old[$1 SUBSEP $2] = $3 + 0; next }
    { key = $1 SUBSEP $2; cur = $3 + 0
      if (!(key in old)) { printf "%s:%s: no-python: new %s entry (%d); --write refuses to add it\n", $2, $4, $1, cur; bad = 1 }
      else if (cur > old[key]) { printf "%s:%s: no-python: %s raised (%d -> %d); --write refuses to raise it\n", $2, $4, $1, old[key], cur; bad = 1 } }
    END { exit bad + 0 }' "$list" "$work/now.tsv" || exit 1
  { printf '# kind\tfile\tcount\n'; cut -f1-3 "$work/now.tsv"; } > "$work/out.tsv" && mv "$work/out.tsv" "$list" || die "cannot write $list"
  printf 'no-python: wrote %d entries to %s\n' "$(wc -l < "$work/now.tsv")" "$list"; exit 0
fi
awk -F'\t' -v list="$list" -v bfile="$bfile" '
  FILENAME == list { if (/^(#|$)/) next; key = $1 SUBSEP $2; old[key] = $3 + 0; olno[key] = FNR; next }
  bfile != "" && FILENAME == bfile { if (/^(#|$)/) next; bl[$1 SUBSEP $2] = $3 + 0; next }
  { key = $1 SUBSEP $2; cur = $3 + 0; lno = $4; seen[key] = 1
    if (!(key in old)) { printf "%s:%s: no-python: new %s entry (%d); rewrite in C or shell\n", $2, lno, $1, cur; bad = 1 }
    else if (cur > old[key]) { printf "%s:%s: no-python: %s grew (%d -> %d); remove the additions\n", $2, ($1 == "lines" ? old[key] + 1 : lno), $1, old[key], cur; bad = 1 }
    else if (cur < old[key]) { printf "%s:%s: no-python: %s shrank (%d -> %d); lower the count or take the line down\n", $2, lno, $1, old[key], cur; bad = 1 } }
  END { for (key in old) { split(key, parts, SUBSEP)
      if (!(key in seen)) { printf "%s:1: no-python: %s gone (was %d); lower the count or take the line down\n", parts[2], parts[1], old[key]; bad = 1 }
      if (bfile != "") {
        if (!(key in bl)) { printf "%s:%d: no-python: new entry %s %s (%d) not in base; remove it\n", list, olno[key], parts[1], parts[2], old[key]; bad = 1 }
        else if (old[key] > bl[key]) { printf "%s:%d: no-python: entry %s %s raised (%d -> %d) vs base; keep it shrinking\n", list, olno[key], parts[1], parts[2], bl[key], old[key]; bad = 1 } } }
    exit bad + 0 }' "$list" ${bfile:+"$bfile"} "$work/now.tsv"
