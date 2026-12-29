#!/usr/bin/env bash
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0
mkdir -p "$work/gate/tools" "$work/buck-out/v2/art/toolchains/made/__llvm__/tree/bin"
: > "$work/buck-out/v2/art/toolchains/made/__llvm__/tree/bin/llvm-symbolizer"
cat > "$work/gate/tools/buck2" << 'STUB'
#!/usr/bin/env bash
if [ "$1" = build ]; then
  runs="$(grep -o 'rigor.fuzz_runs=[0-9]*' <<< "$*" | cut -d= -f2)"
  echo "$runs" > asked
  for script in $(find . -name run.sh); do sed "s/ -runs=[0-9]* / -runs=$runs /; s/Done [0-9]* runs/Done $runs runs/" "$script" > script.new && cat script.new > "$script"; done
  cat listing
fi
STUB
chmod 755 "$work/gate/tools/buck2"
target_() { # target_ NAME VERDICT
  mkdir -p "$work/$1"
  [ -z "$2" ] || echo "$2" > "$work/$1/verdict"
  echo "simple//made/up:$1 $work/$1/report.txt" >> "$work/listing"
}
seeded_() { # seeded_ NAME BAD: a passing target whose made up program fails with seed BAD only
  target_ "$1" pass
  echo "quiet report of a pass" > "$work/$1/report.txt"
  cat > "$work/$1/run.sh" << 'SCRIPT'
bin="$1"; report="$2"; crash="$3"; verdict="$4"; sym="$5"
[ -f "$sym" ] || exit 1
rc=0
"$bin" -seed=1 -runs=20000 > "$report" || rc=$?
v="fail rc=$rc"
if [ "$rc" -eq 0 ] && grep -q "^Done 20000 runs in " "$report"; then v=pass; else echo input > "$crash"; fi
echo "$v" > "$verdict"
echo "fuzz: -seed=1 -runs=20000 verdict: $v" >> "$report"
SCRIPT
  printf '#!/bin/sh\necho "program called with $*"\n[ "$1" != "-seed=%s" ] || exit 77\necho "Done ${2#-runs=} runs in 1 second(s)"\n' "$2" > "$work/$1/bin"
  chmod 755 "$work/$1/bin"
  echo "simple//made/up:$1__bin $work/$1/bin" >> "$work/listing"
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
want_ "a missing report is named" '^fuzz: simple//made/up:missing: seed 1, load addresses [a-z]*: no verdict$'
want_ "a missing report is said" '^  no report'
want_ "the command to reproduce" '^reproduce, .*FUZZ_RUNS=20000 \.github/ci/fuzz\.sh .* simple//made/up:broken=1$'
for unwanted in 'made up frame 60$' 'quiet report' 'reproduce,.*made/up:good'; do
  if grep -q -a -- "$unwanted" "$work/log"; then echo "fuzz-test: a line '$unwanted' was printed"; fail=1; fi
done
longest="$(grep -a '^  | x' "$work/log" | awk '{ print length($0) }')"
[ "$longest" = 304 ] || { echo "fuzz-test: a 400 byte line was printed as '$longest' bytes, want 4 and 300"; fail=1; }
: > "$work/listing"
target_ good pass
(cd "$work" && FUZZ_RUNS=20000 "$here/fuzz.sh" "$work/clean" simple//made/up:good) > "$work/log" || { echo "fuzz-test: a clean run failed"; fail=1; }
if grep -q '^reproduce' "$work/log"; then echo "fuzz-test: a clean run printed a failure"; fail=1; fi
seeded_ three 3
seeded_ none 9
target_ old pass
echo "quiet report of a pass" > "$work/old/report.txt"
echo '"$bin" -other=1' > "$work/old/run.sh"
echo "simple//made/up:old__bin $work/old/run.sh" >> "$work/listing"
code=0
run_() { (cd "$work" && FUZZ_RUNS=20000 "$here/fuzz.sh" "$@") > "$work/log" 2>&1; }
run_ "$work/seeds" simple//made/up:good simple//made/up:three=1,2,3,4,5 simple//made/up:none=1,2,3,4,5 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a seed that fails gave exit $code, want 1"; fail=1; }
[ "$(cat "$work/asked")" = 20000 ] || { echo "fuzz-test: seed 1 made $(cat "$work/asked") tries, want 20000"; fail=1; }
want_ "every seed runs" '^fuzz: 3 targets, 11 runs, 11 verdicts, 1 failed (-runs=20000, load addresses '
want_ "a run names target, seed and addresses" '^simple//made/up:none seed 5 addresses [a-z]*: pass$'
want_ "a target without a list has seed 1" '^simple//made/up:good seed 1 addresses [a-z]*: pass$'
want_ "the failed seed is named" '^fuzz: simple//made/up:three: seed 3, load addresses [a-z]*: fail rc=77$'
want_ "the program got the seed" '^  | program called with -seed=3 -runs=20000$'
want_ "the report names the seed" '^  | fuzz: -seed=3 -runs=20000 verdict: fail rc=77$'
want_ "the command names the seed" '^reproduce, .* simple//made/up:three=3$'
[ -s "$work/seeds.d/simple__made_up_three-seed-3/crash" ] || { echo "fuzz-test: the input that seed 3 found was not kept"; fail=1; }
[ "$(grep -c '^reproduce' "$work/log")" = 1 ] || { echo "fuzz-test: more than one failure was printed"; fail=1; }
code=0
run_ "$work/old" simple//made/up:old=1,2 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a script without its seed gave exit $code, want 1"; fail=1; }
want_ "a script whose seed is not found is no pass" '^fuzz: simple//made/up:old: seed 2, load addresses [a-z]*: fail no script$'
code=0
run_ "$work/night" simple//made/up:three=20261224 simple//made/up:none=20261224 || code=$?
[ "$code" = 0 ] || { echo "fuzz-test: the night's seed gave exit $code, want 0"; fail=1; }
want_ "the night's seed runs alone" '^fuzz: 2 targets, 2 runs, 2 verdicts, 0 failed (-runs=20000, '
[ "$(cat "$work/asked")" = 1 ] || { echo "fuzz-test: without a seed 1 the action made $(cat "$work/asked") tries, want 1"; fail=1; }
code=0
run_ "$work/night" simple//made/up:three=3 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a night's seed that fails gave exit $code, want 1"; fail=1; }
want_ "the night's run has all its tries" '^  | program called with -seed=3 -runs=20000$'
code=0
FUZZ_NAMES_ONLY=1 run_ "$work/names" simple//made/up:three=3 simple//made/up:none=3 simple//made/up:old=3 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a red target gave exit $code with names only, want 1"; fail=1; }
want_ "names only: a red target is named" '^fuzz: simple//made/up:three failed$'
want_ "names only: a target without a script is named" '^fuzz: simple//made/up:old failed$'
if grep -q 'program called\|^reproduce\|rc=\|seed 3\|up:none.*failed' "$work/log"; then echo "fuzz-test: names only printed more than names"; fail=1; fi
for bad in =x =1,,2 = '=1;2'; do
  code=0
  run_ "$work/bad" "simple//made/up:good$bad" || code=$?
  [ "$code" = 2 ] || { echo "fuzz-test: seeds '$bad' gave exit $code, want 2"; fail=1; }
done
printf '#!/bin/sh\necho "$*"\n' > "$work/docker"
chmod 755 "$work/docker"
(cd "$work" && PATH="$work:$PATH" RUNNER_TEMP="$work" BUCK2_BIN=/made/up SIMPLE_IMAGE=made-up FUZZ_NAMES_ONLY=1 FUZZ_RUNS=77 "$here/in-image.sh" true) > "$work/log" || fail=1
want_ "names only reaches the container" ' -e FUZZ_NAMES_ONLY=1 '
want_ "the number of runs reaches the container" ' -e FUZZ_RUNS=77 '
if setarch -R true 2> /dev/null; then
  (cd "$work" && FUZZ_RUNS=20000 setarch -R "$here/fuzz.sh" "$work/fixed" simple//made/up:good) > "$work/log" || fail=1
  want_ "fixed addresses are named" 'load addresses fixed)$'
  if [ "$(cat /proc/sys/kernel/randomize_va_space)" != 0 ]; then
    run_ "$work/random" simple//made/up:good || fail=1
    want_ "random addresses are named" 'load addresses random)$'
  fi
fi

printf 'a\t10\nb\t20\nc\t130\nd\t400\n' > "$work/times"
for name in a b c d e f g h i j k l m n o p q r s t; do echo "$name"; done > "$work/all"
seeds_() { # seeds_ WANT TARGET...: the seeds of a selection, one word
  local want="$1" have
  shift
  printf '%s\n' "$@" > "$work/chosen"
  have="$("$here/fuzz-seeds.sh" "$work/all" "$work/chosen" 5 "$work/times" 2> /dev/null | awk -F'\t' '{ printf "%s%s", $1, $2 }')"
  if [ "$have" = "$want" ]; then echo "fuzz-test: seeds of $*: ok"; else echo "fuzz-test: seeds of $*: '$have', want '$want'"; fail=1; fi
}
seeds_ a5b5 a b
seeds_ a5c1 a c
seeds_ d1 d
FUZZ_EXTRA=25 seeds_ a4b4 a b
have="$("$here/fuzz-seeds.sh" "$work/all" "$work/all" 5 "$work/times" 2> /dev/null | cut -f2 | sort -u)"
[ "$have" = 1 ] || { echo "fuzz-test: a run of all targets has '$have' seeds, want 1"; fail=1; }
echo a > "$work/just-a"
have="$(FUZZ_EXTRA=12 "$here/fuzz-seeds.sh" "$work/all" "$work/just-a" 5 "$work/times" 2> /dev/null)"
[ "$have" = "$(printf 'a\t5')" ] || { echo "fuzz-test: 10 seconds more within 12 gave '$have'"; fail=1; }
have="$(FUZZ_EXTRA=9 "$here/fuzz-seeds.sh" "$work/all" "$work/just-a" 5 "$work/times" 2> /dev/null)"
[ "$have" = "$(printf 'a\t1')" ] || { echo "fuzz-test: 10 seconds more within 9 gave '$have'"; fail=1; }
printf 'a\t1\nb\t1\nc\t1\n' > "$work/one"
printf 'a\t5\nb\t5\nc\t1\n' > "$work/five"
one="$("$here/fuzz-cut.sh" "$work/all" "$work/one" 20 "$work/times" | cut -f1 | tail -n 1)"
five="$("$here/fuzz-cut.sh" "$work/all" "$work/five" 20 "$work/times" | cut -f1 | tail -n 1)"
[ "$five" -gt "$one" ] || { echo "fuzz-test: more seeds took $five jobs, one seed $one"; fail=1; }

# The table of seconds divides the work and decides nothing else: whatever stands in it, each target is in one job, with 1 to 5 seeds.
planned_() { # planned_ NAME TABLE ALL SELECTED: the plan of fuzz-plan's two scripts holds SELECTED once, in the jobs 1 to at most 8
  local have=wrong
  if [ -s "$4" ] && "$here/fuzz-seeds.sh" "$3" "$4" 8 "$2" > "$work/plan.seeds" 2> /dev/null && "$here/fuzz-cut.sh" "$3" "$work/plan.seeds" 8 "$2" > "$work/plan.cut" 2> /dev/null &&
    [ "$(cut -f2 "$work/plan.cut" | sort)" = "$(sort "$4")" ] && [ "$(cut -f1 "$work/plan.seeds")" = "$(cat "$4")" ] &&
    awk -F'\t' '$2 !~ /^[1-5]$/ { exit 1 }' "$work/plan.seeds"; then
    have="$(cut -f1 "$work/plan.cut" | uniq | awk '$1 != NR || NR > 8 { print "wrong"; exit }')"
  fi
  if [ -z "$have" ]; then echo "fuzz-test: planned with $1: ok"; else echo "fuzz-test: planned with $1: not every target in one job, or a wrong number of jobs or seeds"; fail=1; fi
}
head -n 3 "$work/all" > "$work/some"
printf 'a\t-500\nb\t-1\nc\t-70\nd\t9\n' > "$work/table.negative"
printf 'a\tmany\nb\nc\t\n\td\n\n\t\n' > "$work/table.torn"
printf 'a\tnan\nb\tinf\nc\t-inf\nd\t+nan\ne\t1e999\nf\t9%0400d\n' 0 > "$work/table.huge"
printf 'a\t5\r\nb\t6\r\na\t70\na\t800\n' > "$work/table.twice"
printf 'gone\t10\nalso gone\t3000\n' > "$work/table.others"
printf 'a\t0\nb\t0\n' > "$work/table.zeros"
: > "$work/table.empty"
for table in "$work"/table.*; do
  planned_ "a table of ${table##*.}, all targets" "$table" "$work/all" "$work/all"
  planned_ "a table of ${table##*.}, three targets" "$table" "$work/all" "$work/some"
done
seconds="$here/fuzz-seconds.tsv"
if [ ! -s "$seconds" ] || ! awk -F'\t' '!(NF == 2 && $1 ~ /^simple\/\/[^ :]+:[^ :]+$/ && $2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000 && !seen[$1]++) { print "fuzz-test: fuzz-seconds.tsv, line " NR ": " $0; bad = 1 } END { exit bad }' "$seconds"; then
  echo "fuzz-test: fuzz-seconds.tsv must have lines \"TARGET<TAB>SECONDS\", each target once"; fail=1
fi
{ cut -f1 "$seconds"; echo simple//made/up:new_fuzz; } | sort > "$work/real"
planned_ "fuzz-seconds.tsv, its targets and a new one" "$seconds" "$work/real" "$work/real"

if RUNNER_ENVIRONMENT=self-hosted "$here/addresses.sh" > "$work/log" 2>&1; then echo "fuzz-test: addresses.sh ran on a self-hosted runner"; fail=1; fi
want_ "addresses.sh refuses a machine that is not thrown away" 'guard: not a standard free hosted runner'
if grep -q 'load addresses fixed' "$work/log"; then echo "fuzz-test: addresses.sh changed a machine it refused"; fail=1; fi
[ "$(grep -n 'guard\.sh"$' "$here/addresses.sh" | cut -d: -f1)" -lt "$(grep -n '^sudo' "$here/addresses.sh" | cut -d: -f1)" ] || { echo "fuzz-test: addresses.sh does not ask guard.sh first"; fail=1; }
exit "$fail"
