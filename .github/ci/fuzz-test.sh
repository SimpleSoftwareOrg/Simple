#!/usr/bin/env bash
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0
mkdir -p "$work/gate/tools"
cat > "$work/gate/tools/buck2" << 'STUB'
#!/usr/bin/env bash
if [ "$1" = build ]; then cat listing; fi
STUB
chmod 755 "$work/gate/tools/buck2"
target_() { # target_ NAME VERDICT
  mkdir -p "$work/$1"
  [ -z "$2" ] || echo "$2" > "$work/$1/verdict"
  echo "simple//made/up:$1 $work/$1/report.txt" >> "$work/listing"
}
want_() { # want_ NAME PATTERN
  if grep -q -a -- "$2" "$work/log"; then echo "fuzz-test: $1: ok"; else echo "fuzz-test: $1: no line '$2'"; fail=1; fi
}
target_ good pass
echo "quiet report of a pass" > "$work/good/report.txt"
target_ broken "fail rc=1"
{ echo "fuzz: made up verdict line"; seq -f 'made up frame %g' 1 100; echo "made up last line"; } > "$work/broken/report.txt"
target_ binary "fail rc=77"
{ printf 'nul\000 escape\033[31m return\r bell\007 end\n::error::made up\n##[error]made up\n'; head -c 400 /dev/zero | tr '\0' x; echo; } > "$work/binary/report.txt"
target_ missing "fail rc=1"
code=0
(cd "$work" && FUZZ_RUNS=20000 "$here/fuzz.sh" "$work/out" simple//made/up:good simple//made/up:broken simple//made/up:binary simple//made/up:missing) > "$work/log" || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: exit $code, want 1"; fail=1; }
want_ "first line of a long report" '^  | fuzz: made up verdict line$'
want_ "line 60 of a long report" '^  | made up frame 59$'
want_ "what is left out is counted" '^  \.\.\. 22 lines left out \.\.\.$'
want_ "last line of a long report" '^  | made up last line$'
want_ "control characters are removed" '^  | nul escape\[31m return bell end$'
want_ "a workflow command is not at the start of a line" '^  | ::error::made up$'
want_ "an old style workflow command is broken" '^  | ## \[error\]made up$'
want_ "a missing report is named" '^fuzz: simple//made/up:missing: no verdict$'
want_ "a missing report is said" '^  no report'
want_ "the command to reproduce" '^reproduce, .*FUZZ_RUNS=20000 \.github/ci/fuzz\.sh .* simple//made/up:broken$'
for unwanted in 'made up frame 60$' 'quiet report' 'reproduce,.*made/up:good'; do
  if grep -q -a -- "$unwanted" "$work/log"; then echo "fuzz-test: a line '$unwanted' was printed"; fail=1; fi
done
longest="$(grep -a '^  | x' "$work/log" | awk '{ print length($0) }')"
[ "$longest" = 304 ] || { echo "fuzz-test: a 400 byte line was printed as '$longest' bytes, want 4 and 300"; fail=1; }
: > "$work/listing"
target_ good pass
(cd "$work" && FUZZ_RUNS=20000 "$here/fuzz.sh" "$work/clean" simple//made/up:good) > "$work/log" || { echo "fuzz-test: a clean run failed"; fail=1; }
if grep -q '^reproduce' "$work/log"; then echo "fuzz-test: a clean run printed a failure"; fail=1; fi
exit "$fail"
