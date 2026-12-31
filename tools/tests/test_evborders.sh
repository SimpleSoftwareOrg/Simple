#!/usr/bin/env bash
# Tests of tools/evborders.sh: every case of evborders_cases.txt on the sample tree tools/tests/fixtures/demo, the sizes of a module and of a glue
# family, and this repository. Needs bash, git, find, grep, sed and awk.   bash tools/tests/test_evborders.sh [JOBS]
set -uo pipefail
export LC_ALL=C
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
export check=$here/../evborders.sh
root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
export work
trap 'rm -r "$work"' EXIT
stop() { echo "test_evborders: $1" >&2; exit 1; }

mkdir "$work/demo" "$work/cases" "$work/trees"
cp -r "$root/tools/tests/fixtures/demo/." "$work/demo/"
find "$work/demo" -name BUCK.fixture -execdir mv {} BUCK \;

# cases/N.name, N.want (what is said, sorted; `exit CODE` first) and N.patch
awk -v place="$work/cases" '
  function put(text) { if (part != "") held[part] = held[part] text "\n"; else patch = patch text "\n" }
  function flush(    file) {
    close_file()
    if (name == "") return
    file = place "/" sprintf("%03d", ++count)
    print name > (file ".name"); close(file ".name")
    print "exit " (ends == "" ? (says == "" ? "none" : 1) : ends) > (file ".want"); printf "%s", says > (file ".want"); close(file ".want")
    printf "%s", patch > (file ".patch"); close(file ".patch")
  }
  function close_file(    at) {
    if (new_path != "") {
      put("diff --git a/" new_path " b/" new_path); put("new file mode 100644")
      if (rows) { put("--- /dev/null"); put("+++ b/" new_path); put("@@ -0,0 +1," rows " @@"); for (at = 1; at <= rows; at++) put(row[at]) }
    }
    new_path = ""; rows = 0
  }
  /^#/ && !begun { next }
  /^(part|case) / { flush(); begun = 1; name = part = patch = says = ends = ""; if ($1 == "part") part = $2; else name = substr($0, 6); next }
  new_path != "" && /^\+/ { row[++rows] = $0; next }
  /^[-+@\\]/ { put($0); next }
  { close_file() }
  $1 == "with" { if (!($2 in held)) { print "no part " $2 > "/dev/stderr"; exit 1 }; patch = patch held[$2]; next }
  $1 == "passes" { ends = 0; next }
  $1 == "stops" { ends = 2; next }
  $1 == "finds" { says = says $2 " " $3 "\n"; next }
  $1 == "new" { new_path = $2; next }
  $1 == "edit" { put("diff --git a/" $2 " b/" $2); put("--- a/" $2); put("+++ b/" $2); next }
  $1 == "gone" { gone[++goes] = $2; put("gone " $2); next }
  $0 != "" { print "evborders_cases.txt:" NR ": not understood: " $0 > "/dev/stderr"; exit 1 }
  END { flush(); if (!count) exit 1 }' "$here/evborders_cases.txt" || stop "the cases cannot be read"

try() { # try CASE: one line when it is not as wanted
  local case=$work/cases/$1 tree=$work/trees/$1 code=0
  cp -r "$work/demo" "$tree"
  sed -n 's/^gone //p' "$case.patch" | (cd "$tree" && xargs -r rm) || { echo "$1: no such file"; return; }
  find "$tree" -type d -empty -delete
  sed '/^gone /d; s/<NUL>/\x00/g; s/<CR>/\r/g; s/<FF>/\f/g; s/<E9>/\xe9/g; s/<SP>/ /g; s/<TAB>/\t/g' "$case.patch" > "$case.ready"
  [ ! -s "$case.ready" ] || (cd "$tree" && GIT_CEILING_DIRECTORIES=$work git apply --unidiff-zero --whitespace=nowarn "$case.ready") || { echo "$1: the change does not fit the sample tree"; return; }
  bash "$check" "$tree" > "$case.said" 2> "$case.errors" || code=$?
  { echo "exit $code"; grep -E '^[a-z-]+ [^ ]+: ' "$case.said" | grep -vE "^(borders:|application ')" | sed -E 's/^([a-z-]+) ([^ ]+): .*/\1 \2/' | sort -u; } > "$case.got"
  { head -n 1 "$case.want"; tail -n +2 "$case.want" | sort -u; } | cmp -s - "$case.got" ||
    { echo "$1: $(cat "$case.name")"; diff "$case.want" "$case.got" | grep '^[<>]' | head -n 5; head -n 2 "$case.errors"; }
  [ "$code" != 2 ] || grep -q '^borders: error: ' "$case.errors" || echo "$1: $(cat "$case.name"): no word of the error"
}
export -f try
failed=0
bad() { echo "FAIL: $1" >&2; failed=1; }
printf '%s\n' "$work"/cases/*.name | sed 's,.*/,,; s/\.name$//' | xargs -n 1 -P "${1:-4}" bash -c 'try "$1"' try > "$work/failures" || failed=1
if [ -s "$work/failures" ]; then cat "$work/failures" >&2; failed=1; fi

# how large a module may be: 2,000 lines with code, comments, tests/ and a package below it not counted
says() { # says EXIT TEXT TREE: the exit code, and a line that begins with TEXT
  local code=0
  bash "$check" "$3" > "$work/said" 2>&1 || code=$?
  if [ "$code" != "$1" ] || { [ -n "$2" ] && ! grep -qF -- "$2" "$work/said"; }; then bad "wanted exit $1 and '$2', got exit $code: $(head -n 3 "$work/said")"; fi
}
sized() { # sized TREE LINES: lib/rt/evstep, which has no source in the sample tree, with so many lines of code
  local package=$work/trees/$1/lib/rt/evstep
  cp -r "$work/demo" "$work/trees/$1"
  mkdir -p "$package/sub" "$package/tests" "$package/src"
  { echo '/* one'; echo '   two */'; echo; echo '// three'; seq "$2" | sed 's/.*/int more_&;/'; } > "$package/src/evstep_more.c"
  seq 3000 | sed 's/.*/int test_&;/' > "$package/tests/evstep_more_test.c"
  seq 300 | sed 's/.*/int sub_&;/' > "$package/sub/sub.c"
  printf 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(name = "sub", srcs = ["sub.c"], deps = [])\n' > "$package/sub/BUCK"
}
sized largest 2000
says 0 "the largest package lib/rt/evstep with 2000 code lines" "$work/trees/largest"
sized larger 2001
says 1 "module-too-large lib/rt/evstep: 2001 code lines, limit 2000" "$work/trees/larger"

# a family of sixteen glue files is the largest
cp -r "$work/demo" "$work/trees/family"
family=$work/trees/family/lib/mod/roll/src
awk '/^part roll_glue_2\.c$/ { on = 1; next } on && /^\+/ { print substr($0, 2) } on && $0 == "" { exit }' "$here/evborders_cases.txt" > "$work/second"
[ -s "$work/second" ] || bad "no second glue file"
for number in $(seq 2 16); do sed "s/roll_2_module/roll_${number}_module/" "$work/second" > "$family/roll_glue_$number.c"; done
says 0 "18 glue files" "$work/trees/family"
sed 's/roll_2_module/roll_17_module/' "$work/second" > "$family/roll_glue_17.c"
says 1 "glue-shape lib/mod/roll/src/roll_glue_17.c" "$work/trees/family"

says 2 "no directory" "$work/nowhere"
says 0 " 0 findings" "$root"
[ "$failed" = 0 ] || exit 1
echo "test_evborders: $(($(find "$work/cases" -name '*.name' | wc -l) + 6)) passed, 0 failed"
