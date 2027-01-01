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
  printf '%s\n' "$@" > built
  grep -o 'rigor.fuzz_runs=[0-9]*' <<< "$*" | cut -d= -f2 > asked
  grep -o 'rigor.fuzz_tier=[a-z]*' <<< "$*" > tier.build
  cat listing
elif [ "$1" = uquery ]; then
  grep -o 'rigor.fuzz_tier=[a-z]*' <<< "$*" > tier.uquery
  runs="$(grep -o 'rigor.fuzz_runs=[0-9]*' <<< "$*" | cut -d= -f2)"
  sed "s/RUNS/$runs/g" attributes
fi
STUB
chmod 755 "$work/gate/tools/buck2"
echo '{}' > "$work/attributes"
mkdir "$work/image" # the worker image has no jq, no node and no python3: a call of one of them in fuzz.sh must be red here too
for name in jq node python3; do printf '#!/usr/bin/env bash\necho "%s is not in the worker image" >&2\nexit 127\n' "$name" > "$work/image/$name"; done
chmod 755 "$work"/image/*
target_() { # target_ NAME VERDICT [DONE]: a target of 20000 runs whose action left VERDICT after DONE runs
  mkdir -p "$work/$1"
  [ -z "$2" ] || echo "$2" > "$work/$1/verdict"
  echo "{\"budget\":20000,\"corpus_files\":0,\"runs_done\":${3:-20000},\"tier_budget\":200000}" > "$work/$1/stats.json"
  echo "simple//made/up:$1 $work/$1/report.txt" >> "$work/listing"
}
given_() { # given_ NAME: its attributes, with a file in the corpus and one that the corpus leaves out
  printf '"simple//made/up:%s": {"corpus": ["simple//made/up/seeds/a word"], "runs": RUNS, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": ["seeds/left out"]}\n' "$1" >> "$work/given"
  { echo '{'; paste -sd, "$work/given"; echo '}'; } > "$work/attributes"
}
seeded_() { # seeded_ NAME BAD [DONE]: a passing target whose made up program fails with seed BAD only, and says that it did DONE runs
  target_ "$1" pass
  given_ "$1"
  echo "quiet report of a pass" > "$work/$1/report.txt"
  cat > "$work/$1/run.sh" << 'SCRIPT'
bin="$1"; report="$2"; crash="$3"; verdict="$4"; stats="$5"; replayed="$6"; sym="$7"; runs="$8"; tier="$9"; seconds="${10}"; unnamed="${11}"; shift 11
[ -f "$sym" ] || exit 1
: > "$replayed"
rc=0
"$bin" -seed=1 -runs="$runs" > "$report" || rc=$?
v="fail rc=$rc"
if [ "$rc" -eq 0 ]; then v=pass; else echo input > "$crash"; fi
if grep -q '^nothing new$' "$report"; then v="fail rc=0"; fi
echo "$v" > "$verdict"
ran="$(sed -n 's/^Done \([0-9]*\) runs in .*/\1/p' "$report")"
echo "{\"budget\":$runs,\"runs_done\":${ran:-0},\"tier_budget\":$tier}" > "$stats"
{
  echo "fuzz: -seed=1 -runs=$runs verdict: $v"
  [ "$v" != "fail rc=0" ] || echo "corpus: the budget added no unit to it; a pass needs at least one"
  echo "guard $seconds s, corpus $# files: $1; left out: $(cat "$unnamed")"
} >> "$report"
SCRIPT
  printf '#!/bin/sh\necho "program called with $*"\n[ "$1" != "-seed=%s" ] || exit 77\necho "Done %s runs in 1 second(s)"\n' "$2" "${3:-\${2#-runs=\}}" > "$work/$1/bin"
  chmod 755 "$work/$1/bin"
  { echo "simple//made/up:$1__bin $work/$1/bin"; echo "simple//made/up:$1[script] $work/$1/run.sh"; } >> "$work/listing"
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
want_ "a missing report is named" '^fuzz: simple//made/up:missing: ordinary seed 1 tries 20000: no verdict$'
want_ "a missing report is said" '^  no report'
want_ "the command to reproduce" '^reproduce, .*FUZZ_RUNS=20000 \.github/ci/fuzz\.sh .* simple//made/up:broken=1@20000+ordinary$'
for unwanted in 'made up frame 60$' 'quiet report' 'reproduce,.*made/up:good'; do
  if grep -q -a -- "$unwanted" "$work/log"; then echo "fuzz-test: a line '$unwanted' was printed"; fail=1; fi
done
longest="$(grep -a '^  | x' "$work/log" | awk '{ print length($0) }')"
[ "$longest" = 304 ] || { echo "fuzz-test: a 400 byte line was printed as '$longest' bytes, want 4 and 300"; fail=1; }
: > "$work/listing"
target_ good pass
(cd "$work" && PATH="$work/image:$PATH" FUZZ_RUNS=20000 "$here/fuzz.sh" "$work/clean" simple//made/up:good) > "$work/log" || { echo "fuzz-test: a clean run failed"; fail=1; }
if grep -q '^reproduce' "$work/log"; then echo "fuzz-test: a clean run printed a failure"; fail=1; fi
given_ good
seeded_ three 3
seeded_ none 9
target_ old pass
echo "quiet report of a pass" > "$work/old/report.txt"
echo '"$bin" -other=1' > "$work/old/run.sh"
{ echo "simple//made/up:old__bin $work/old/run.sh"; echo "simple//made/up:old[script] $work/old/run.sh"; } >> "$work/listing"
given_ old
code=0
run_() { (cd "$work" && PATH="$work/image:$PATH" FUZZ_RUNS=20000 "$here/fuzz.sh" "$@") > "$work/log" 2>&1; }
run_ "$work/seeds" simple//made/up:good simple//made/up:three=1,2,3,4,5 simple//made/up:none=1,2,3,4,5 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a seed that fails gave exit $code, want 1"; fail=1; }
[ "$(cat "$work/asked")" = 20000 ] || { echo "fuzz-test: seed 1 made $(cat "$work/asked") tries, want 20000"; fail=1; }
for call in build uquery; do
  [ "$(cat "$work/tier.$call")" = rigor.fuzz_tier=nightly ] || { echo "fuzz-test: the $call does not ask for the long time guard"; fail=1; }
done
want_ "every seed runs" '^fuzz: 3 targets, 11 runs (11 ordinary, 0 long), 11 verdicts, 1 failed (-runs=20000, long=2000)$'
want_ "a run names target and seed" '^simple//made/up:none ordinary seed 5 tries 20000: pass$'
want_ "a target without a list has seed 1" '^simple//made/up:good ordinary seed 1 tries 20000: pass$'
want_ "the failed seed is named" '^fuzz: simple//made/up:three: ordinary seed 3 tries 20000: fail rc=77$'
want_ "the program got the seed" '^  | program called with -seed=3 -runs=20000$'
want_ "the report names the seed" '^  | fuzz: -seed=3 -runs=20000 verdict: fail rc=77$'
want_ "the script got the other arguments of the action" '^  | guard 600 s, corpus 1 files: made/up/seeds/a word; left out: seeds/left out$'
want_ "the command names the seed" '^reproduce, .* simple//made/up:three=3@20000+ordinary$'
[ -s "$work/seeds.d/simple_2f_2fmade_2fup_3athree-seed-3/crash" ] || { echo "fuzz-test: the input that seed 3 found was not kept"; fail=1; }
[ "$(grep -c '^reproduce' "$work/log")" = 1 ] || { echo "fuzz-test: more than one failure was printed"; fail=1; }
code=0
run_ "$work/old" simple//made/up:old=1,2 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a script without its seed gave exit $code, want 1"; fail=1; }
want_ "a script whose seed is not found is no pass" '^fuzz: simple//made/up:old: ordinary seed 2 tries 20000: fail no script$'
code=0
run_ "$work/night" simple//made/up:three=20261224 simple//made/up:none=20261224 || code=$?
[ "$code" = 0 ] || { echo "fuzz-test: the night's seed gave exit $code, want 0"; fail=1; }
want_ "the night's seed runs alone" '^fuzz: 2 targets, 2 runs (2 ordinary, 0 long), 2 verdicts, 0 failed (-runs=20000, long=2000)$'
[ "$(cat "$work/asked")" = 1 ] || { echo "fuzz-test: without a seed 1 the action made $(cat "$work/asked") tries, want 1"; fail=1; }
code=0
run_ "$work/night" simple//made/up:three=3 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a night's seed that fails gave exit $code, want 1"; fail=1; }
want_ "the night's run has all its tries" '^  | program called with -seed=3 -runs=20000$'
target_ stopped pass 19999
echo "quiet report of a pass" > "$work/stopped/report.txt"
seeded_ early 9 19998
code=0
run_ "$work/short" simple//made/up:stopped simple//made/up:early=1,2 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: runs that stopped short gave exit $code, want 1"; fail=1; }
want_ "an action that stopped short of its runs is no pass" '^fuzz: simple//made/up:stopped: ordinary seed 1 tries 20000: fail short of its runs: 19999 of 20000$'
want_ "a seed that stopped short of its runs is no pass" '^fuzz: simple//made/up:early: ordinary seed 2 tries 20000: fail short of its runs: 19998 of 20000$'
rm "$work/stopped/stats.json"
code=0
run_ "$work/short" simple//made/up:stopped || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a run without its count gave exit $code, want 1"; fail=1; }
code=0
FUZZ_NAMES_ONLY=1 run_ "$work/names" simple//made/up:three=3 simple//made/up:none=3 simple//made/up:old=3 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a red target gave exit $code with names only, want 1"; fail=1; }
want_ "names only: a red target is named" '^fuzz: simple//made/up:three failed$'
want_ "names only: a target without a script is named" '^fuzz: simple//made/up:old failed$'
if grep -q 'program called\|^reproduce\|rc=\|seed 3\|up:none.*failed' "$work/log"; then echo "fuzz-test: names only printed more than names"; fail=1; fi

# Fewer tries (TARGET=SEEDS@TRIES): by the script, not by the action, whose seconds the table would learn; held to the number that was asked for.
code=0
run_ "$work/few" simple//made/up:good simple//made/up:none=1,2@4000 simple//made/up:three=1@4000 || code=$?
[ "$code" = 0 ] || { echo "fuzz-test: fewer tries gave exit $code, want 0"; fail=1; }
want_ "the log counts the programs by their tries" '^fuzz: tries: 1 ordinary with 20000, 2 ordinary with 4000; 0 of the ordinary runs made all tries'
want_ "both seeds of a target with fewer tries run" '^fuzz: 3 targets, 4 runs (4 ordinary, 0 long), 4 verdicts, 0 failed (-runs=20000, long=2000)$'
[ "$(grep -x 'simple//made/up:[a-z]*' "$work/built")" = simple//made/up:good ] || { echo "fuzz-test: the action of a target with fewer tries ran"; fail=1; }
[ "$(cat "$work/asked")" = 20000 ] || { echo "fuzz-test: beside a target with fewer tries the others made $(cat "$work/asked"), want 20000"; fail=1; }
code=0
run_ "$work/few" simple//made/up:three=1,3@4000 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a failure within fewer tries gave exit $code, want 1"; fail=1; }
want_ "the program got the fewer tries" '^  | program called with -seed=3 -runs=4000$'
want_ "the command names the fewer tries" '^reproduce, .* simple//made/up:three=3@4000+ordinary$'
seeded_ lazy 9 3999
code=0
run_ "$work/few" simple//made/up:lazy=1@4000 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: 3999 of 4000 tries gave exit $code, want 1"; fail=1; }
want_ "short of the fewer tries is no pass" '^fuzz: simple//made/up:lazy: ordinary seed 1 tries 4000: fail short of its runs: 3999 of 4000$'
narrow_() { # narrow_ RUNS: a program that finds nothing new in fewer than RUNS tries
  printf '#!/bin/sh\necho "Done ${2#-runs=} runs in 1 second(s)"\n[ "${2#-runs=}" -ge %s ] || echo "nothing new"\n' "$1" > "$work/narrow/bin"
}
seeded_ narrow 9
narrow_ 5000
code=0
run_ "$work/few" simple//made/up:narrow=1@4000 simple//made/up:none=1@4000 || code=$?
[ "$code" = 0 ] || { echo "fuzz-test: fewer tries that found nothing new gave exit $code, want 0"; fail=1; }
want_ "the log counts the runs that made all tries after all" '^fuzz: tries: 2 ordinary with 4000; 1 of the ordinary runs made all tries'
narrow_ 20001
code=0
run_ "$work/few" simple//made/up:narrow=1@4000 || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: a program that never finds anything new gave exit $code, want 1"; fail=1; }
want_ "nothing new in all tries is no pass" '^fuzz: simple//made/up:narrow: ordinary seed 1 tries 4000: fail rc=0$'

# Long kind (TARGET=SEEDS[@TRIES]+long): -len_control=0 in command and report, separate run from ordinary, quiet 2000 long tries pass when complete.
long_bin_() { # long_bin_ NAME FAIL_ON_LONG [DONE]: passes ordinary, fails or stays quiet on long (-len_control=0)
  seeded_ "$1" 9
  cat > "$work/$1/bin" << BIN
#!/bin/sh
echo "program called with \$*"
len=0
runs=0
for arg in "\$@"; do
  case "\$arg" in -len_control=0) len=1 ;; -runs=*) runs="\${arg#-runs=}" ;; esac
done
if [ "\$len" = 1 ] && [ "$2" = crash ]; then exit 77; fi
echo "Done ${3:-\$runs} runs in 1 second(s)"
if [ "\$len" = 1 ] && [ "$2" = quiet ]; then echo "nothing new"; fi
BIN
  chmod 755 "$work/$1/bin"
}
long_bin_ lpass ok
long_bin_ lfail crash
long_bin_ lquiet quiet
long_bin_ lshort quiet 1999
long_bin_ lcut ok 1500
code=0
run_ "$work/longok" simple//made/up:lpass=1 simple//made/up:lpass=1@2000+long || code=$?
[ "$code" = 0 ] || { echo "fuzz-test: ordinary + long pass gave exit $code, want 0"; fail=1; }
want_ "ordinary and long both run" '^fuzz: 1 targets, 2 runs (1 ordinary, 1 long), 2 verdicts, 0 failed (-runs=20000, long=2000)$'
want_ "ordinary verdict line says kind, seed and tries" '^simple//made/up:lpass ordinary seed 1 tries 20000: pass$'
want_ "long verdict line says kind, seed and tries" '^simple//made/up:lpass long seed 1 tries 2000: pass$'
grep -qx 'simple//made/up:lpass\[needed\]' "$work/built" || { echo "fuzz-test: long run did not build [needed]"; fail=1; }
awk -F'\t' '$1 == "simple//made/up:lpass" && $2 ~ /^[0-9]+(\.[0-9]+)?$/ { ok=1 } END { exit !ok }' "$work/longok.long.seconds" || { echo "fuzz-test: out.long.seconds missing long target time"; fail=1; }
if [ "$(awk -F'\t' '$1 == "simple//made/up:lpass" && $4 == "long" && $5 == "2000" && $3 == "pass"' "$work/longok.verdicts" | wc -l)" != 1 ]; then
  echo "fuzz-test: long verdict row missing from OUT.verdicts"; fail=1
fi
code=0
run_ "$work/longquiet" simple//made/up:lquiet=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: quiet long run gave exit $code, want 1"; fail=1; }
want_ "quiet long run says no new input kept" '^fuzz: simple//made/up:lquiet: long seed 1 tries 2000: fail rc=0 (no new input kept)$'
[ "$(wc -l < "$work/longquiet.again")" = 0 ] || { echo "fuzz-test: quiet long run was retried at full tries"; fail=1; }
[ ! -e "$work/longquiet.quiet" ] || { echo "fuzz-test: OUT.quiet was written"; fail=1; }
code=0
run_ "$work/longred" simple//made/up:lfail=1 simple//made/up:lfail=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: failing long run gave exit $code, want 1"; fail=1; }
want_ "failing long run names kind, seed and tries" '^fuzz: simple//made/up:lfail: long seed 1 tries 2000: fail rc=77$'
want_ "long program got -len_control=0" '^  | program called with -seed=1 -len_control=0 -runs=2000$'
want_ "long report names -len_control=0" '^  | fuzz: -seed=1 -len_control=0 -runs=2000 verdict: fail rc=77$'
want_ "reproduce prints long command" '^reproduce, .*FUZZ_RUNS=20000 \.github/ci/fuzz\.sh .* simple//made/up:lfail=1@2000+long$'
[ -s "$work/longred.d/simple_2f_2fmade_2fup_3alfail-long-seed-1/crash" ] || { echo "fuzz-test: the input that long seed 1 found was not kept separately"; fail=1; }
code=0
(cd "$work" && FUZZ_RUNS=1000 "$here/fuzz.sh" "$work/longlow" simple//made/up:lpass=1+long) > "$work/log" 2>&1 || code=$?
[ "$code" = 0 ] || { echo "fuzz-test: +long with FUZZ_RUNS=1000 gave exit $code, want 0"; fail=1; }
grep -qx 'simple//made/up:lpass\[needed\]' "$work/built" || { echo "fuzz-test: +long without @TRIES did not build [needed]"; fail=1; }
code=0
run_ "$work/longdef" simple//made/up:lfail=20261224+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: +long without tries failed differently: exit $code"; fail=1; }
want_ "long without @TRIES defaults to 2000" '^fuzz: simple//made/up:lfail: long seed 20261224 tries 2000: fail rc=77$'
code=0
run_ "$work/longshort" simple//made/up:lshort=1@2000+long simple//made/up:lcut=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: short long runs gave exit $code, want 1"; fail=1; }
want_ "quiet long run that ended early is no pass" '^fuzz: simple//made/up:lshort: long seed 1 tries 2000: fail rc=0 (no new input kept)$'
want_ "long run that ended early is no pass" '^fuzz: simple//made/up:lcut: long seed 1 tries 2000: fail short of its runs: 1500 of 2000$'
# False-pass regression suite matching fuzz_rule.bzl outputs (fail rc=0 with untrusted stat:: lines).
fp_target_() { # fp_target_ NAME MODE
  local name="$1" mode="$2"
  target_ "$name" pass
  given_ "$name"
  cat > "$work/$name/run.sh" << SCRIPT
bin="\$1"; report="\$2"; crash="\$3"; verdict="\$4"; stats="\$5"; replayed="\$6"; sym="\$7"; runs="\$8"; tier="\$9"; seconds="\${10}"; unnamed="\${11}"; shift 11
: > "\$replayed"; : > "\$crash"
mode="$mode"
rsha=""; phase="budget"; ncorp=0; rep=0; rname=""; done_runs=2000
case "\$mode" in
  unnamed_stat) echo "seeds: 1 file(s) of a seed directory" > "\$report"; ncorp=1; rep=1 ;;
  missing_done) echo "corpus: the budget added no unit to it; a pass needs at least one" > "\$report" ;;
  done1_stat) echo "corpus: the budget added no unit to it; a pass needs at least one" > "\$report" ;;
  crash_rc0) echo "BOOM" > "\$crash"; rsha="deadbeef"; rname="crash-deadbeef"
    { echo "corpus: the budget added no unit to it; a pass needs at least one"; echo "reproducer: crash-deadbeef"; } > "\$report" ;;
  ord_budget_short) echo "ok" > "\$report"; echo pass > "\$verdict"
    echo "{\"budget\":19999,\"corpus_files\":0,\"phase\":\"budget\",\"replayed\":0,\"reproducer_sha256\":\"\",\"runs_done\":19999,\"tier_budget\":\$tier}" > "\$stats"; exit 0 ;;
  long_budget_short) echo "ok" > "\$report"; echo pass > "\$verdict"
    echo "{\"budget\":1999,\"corpus_files\":0,\"phase\":\"budget\",\"replayed\":0,\"reproducer_sha256\":\"\",\"runs_done\":1999,\"tier_budget\":\$tier}" > "\$stats"; exit 0 ;;
  long_quiet_bshort) echo "corpus: the budget added no unit to it; a pass needs at least one" > "\$report"
    echo "fail rc=0" > "\$verdict"
    echo "{\"budget\":1999,\"corpus_files\":0,\"phase\":\"budget\",\"replayed\":0,\"reproducer_sha256\":\"\",\"runs_done\":1999,\"tier_budget\":\$tier}" > "\$stats"; exit 0 ;;
  multi_budget_pass) echo "ok" > "\$report"; echo pass > "\$verdict"
    printf '{"budget":2000,"runs_done":2000}\n{"budget":100,"runs_done":100}\n' > "\$stats"; exit 0 ;;
esac
# -seed=1 second marker
echo "fuzz: -seed=1 -runs=\$runs verdict: fail rc=0" >> "\$report"
echo "fail rc=0" > "\$verdict"
echo "{\"budget\":\$runs,\"corpus_files\":\$ncorp,\"phase\":\"\$phase\",\"replayed\":\$rep,\"reproducer_sha256\":\"\$rsha\",\"runs_done\":\$done_runs,\"tier_budget\":\$tier}" > "\$stats"
SCRIPT
  printf '#!/bin/sh\necho ok\n' > "$work/$name/bin"
  chmod 755 "$work/$name/bin"
  { echo "simple//made/up:${name}__bin $work/$name/bin"; echo "simple//made/up:$name[script] $work/$name/run.sh"; } >> "$work/listing"
}
fp_target_ fp_unnamed unnamed_stat
fp_target_ fp_nodone missing_done
fp_target_ fp_done1 done1_stat
fp_target_ fp_crash crash_rc0
fp_target_ fp_multi multi_budget_pass
fp_target_ ord_bshort ord_budget_short
fp_target_ long_bshort long_budget_short
fp_target_ long_qbshort long_quiet_bshort
code=0
run_ "$work/falsepass" simple//made/up:fp_unnamed=1@2000+long simple//made/up:fp_nodone=1@2000+long simple//made/up:fp_done1=1@2000+long simple//made/up:fp_crash=1@2000+long simple//made/up:fp_multi=1@2000+long simple//made/up:long_qbshort=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: false-pass cases gave exit $code, want 1"; fail=1; }
want_ "unnamed seed with forged stat stays red" 'fp_unnamed: long seed 1 tries 2000: fail rc=0$'
want_ "missing Done with forged stat stays red" 'fp_nodone: long seed 1 tries 2000: fail rc=0 (no new input kept)$'
want_ "Done 1 with forged stat stays red" 'fp_done1: long seed 1 tries 2000: fail rc=0 (no new input kept)$'
want_ "crash file with rc=0 stays red" 'fp_crash: long seed 1 tries 2000: fail rc=0$'
want_ "multi-line stats.json stays red without raw newline" 'fp_multi: long seed 1 tries 2000: fail short of its runs: ? of ?$'
want_ "quiet long budget < asked stays red" 'long_qbshort: long seed 1 tries 2000: fail rc=0 (no new input kept)$'
# M07 and M09: budget < asked fails even when ran == budget
code=0
run_ "$work/bshort" simple//made/up:ord_bshort=1@20000 simple//made/up:long_bshort=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: budget < asked gave exit $code, want 1"; fail=1; }
want_ "ordinary budget < asked fails" 'ord_bshort: ordinary seed 1 tries 20000: fail short of its runs: 19999 of 19999'
want_ "long budget < asked fails" 'long_bshort: long seed 1 tries 2000: fail short of its runs: 1999 of 1999'
# M04: duplicate target and same kind exits 2
for dup_args in "simple//made/up:good=1 simple//made/up:good=1" "simple//made/up:good=1+long simple//made/up:good=2@2000+long"; do
  code=0
  # shellcheck disable=SC2086
  run_ "$work/dup" $dup_args || code=$?
  [ "$code" = 2 ] || { echo "fuzz-test: duplicate '$dup_args' gave exit $code, want 2"; fail=1; }
done
# Collision-free kept_name: simple//a-b:x (fail 77) and simple//a_b:x (pass) stay separate, and gate-record finds the right report
mkdir -p "$work/col_dash" "$work/col_und"
for pair in "a-b:col_dash:exit 77" "a_b:col_und:exit 0"; do
  IFS=: read -r pkg dir cmd <<< "$pair"
  echo pass > "$work/$dir/verdict"
  echo '{"budget":20000,"runs_done":20000}' > "$work/$dir/stats.json"
  echo "report of $pkg" > "$work/$dir/report.txt"
  printf '#!/bin/sh\necho "report of %s"\n%s\n' "$pkg" "$cmd" > "$work/$dir/bin"
  chmod 755 "$work/$dir/bin"
  cat > "$work/$dir/run.sh" << CSCRIPT
#!/bin/sh
rc=0
"\$1" -seed=1 -runs="\$8" > "\$2" || rc=\$?
if [ "\$rc" -eq 0 ]; then echo pass > "\$4"; else echo "fail rc=\$rc" > "\$4"; fi
echo "{\"budget\":\$8,\"runs_done\":\$8}" > "\$5"
# -seed=1 end
CSCRIPT
  {
    echo "simple//$pkg:x $work/$dir/report.txt"
    echo "simple//$pkg:x__bin $work/$dir/bin"
    echo "simple//$pkg:x[script] $work/$dir/run.sh"
    echo "simple//$pkg:x[needed] $work/$dir/report.txt"
  } >> "$work/listing"
  printf '"simple//%s:x": {"corpus": [], "runs": RUNS, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": []}\n' "$pkg" >> "$work/given"
done
{ echo '{'; paste -sd, "$work/given"; echo '}'; } > "$work/attributes"
code=0
run_ "$work/collide" simple//a-b:x=1@2000+long simple//a_b:x=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: colliding names gave exit $code, want 1"; fail=1; }
grep -q '^simple//a-b:x	1	fail rc=77	long	2000$' "$work/collide.verdicts" || { echo "fuzz-test: a-b:x lost its verdict"; fail=1; }
grep -q '^simple//a_b:x	1	pass	long	2000$' "$work/collide.verdicts" || { echo "fuzz-test: a_b:x lost its verdict"; fail=1; }
GATE_RECORD=1 GATE_RECORD_SPOOL="$work/collide.spool" GATE_RECORD_MIN_FREE_GB=0 "$here/gate-record" --exit 1 --verdicts "$work/collide.verdicts"
gzip -dc "$work"/collide.spool/rec-*/verdicts.jsonl.gz | jq -se 'map({(.target): .report}) | add | (.["simple//a-b:x"] | contains("report of a-b")) and .["simple//a_b:x"] == null' > /dev/null ||
  { echo "fuzz-test: gate-record read wrong report for colliding names"; fail=1; }
# M15 + stale .work: missing symbolizer with stale pass verdict in .work must fail closed (even when run.sh ignores $sym)
target_ nosym_t pass
given_ nosym_t
cat > "$work/nosym_t/run.sh" << 'NSCRIPT'
echo ok > "$2"
echo pass > "$4"
echo "{\"budget\":$8,\"runs_done\":$8}" > "$5"
# -seed=1 and -seed=1 
NSCRIPT
printf '#!/bin/sh\necho ok\n' > "$work/nosym_t/bin"
chmod 755 "$work/nosym_t/bin"
{ echo "simple//made/up:nosym_t__bin $work/nosym_t/bin"; echo "simple//made/up:nosym_t[script] $work/nosym_t/run.sh"; } >> "$work/listing"
mkdir -p "$work/stale.d/simple_2f_2fmade_2fup_3anosym_5ft-long-seed-1.work"
echo pass > "$work/stale.d/simple_2f_2fmade_2fup_3anosym_5ft-long-seed-1.work/verdict"
echo '{"budget":2000,"runs_done":2000}' > "$work/stale.d/simple_2f_2fmade_2fup_3anosym_5ft-long-seed-1.work/stats.json"
mv "$work/buck-out/v2/art/toolchains/made/__llvm__/tree/bin/llvm-symbolizer" "$work/llvm-symbolizer.away"
code=0
run_ "$work/stale" simple//made/up:nosym_t=1@2000+long || code=$?
mv "$work/llvm-symbolizer.away" "$work/buck-out/v2/art/toolchains/made/__llvm__/tree/bin/llvm-symbolizer"
[ "$code" = 1 ] || { echo "fuzz-test: missing symbolizer with stale work gave exit $code, want 1"; fail=1; }
want_ "stale work and missing symbolizer give no verdict" 'nosym_t: long seed 1 tries 2000: fail no verdict'
# M17 and M18: omitted first target in build listing makes both normal and names-only modes exit 1
printf '"simple//made/up:ghost": {"corpus": [], "runs": RUNS, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": []}\n' >> "$work/given"
{ echo '{'; paste -sd, "$work/given"; echo '}'; } > "$work/attributes"
code=0
run_ "$work/ghost" simple//made/up:good simple//made/up:ghost || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: missing verdict (normal) gave exit $code, want 1"; fail=1; }
code=0
FUZZ_NAMES_ONLY=1 run_ "$work/ghost" simple//made/up:good simple//made/up:ghost || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: missing verdict (names only) gave exit $code, want 1"; fail=1; }
code=0
run_ "$work/longold" simple//made/up:old=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: long run without script seeds gave exit $code, want 1"; fail=1; }
want_ "long run without script seeds stops" '^fuzz: simple//made/up:old: long seed 1 tries 2000: fail no script$'
cp "$work/attributes" "$work/attributes.whole"
refused_() { # refused_ WHAT WORDS: a run after Buck2's answer in `attributes` ends red and says why, though each program passes
  code=0
  run_ "$work/refused" simple//made/up:none=1,2 || code=$?
  [ "$code" = 1 ] || { echo "fuzz-test: $1 gave exit $code, want 1"; fail=1; }
  want_ "$1 is named" "$2"
  cp "$work/attributes.whole" "$work/attributes"
}
: > "$work/attributes"
refused_ "an empty answer about the attributes" '^fuzz: the attributes of the targets: '
echo '{}' > "$work/attributes"
refused_ "an answer without the target" '^fuzz: simple//made/up:none: Buck2 gave no attributes$'
head -c 300 "$work/attributes.whole" > "$work/attributes"
refused_ "a cut answer about the attributes" '^fuzz: the attributes of the targets: '
sed 's/"seconds": 600, //' "$work/attributes.whole" > "$work/attributes"
refused_ "an answer without the seconds" '^fuzz: the attributes of the targets: .* has no seconds$'
target_ once pass
echo "quiet" > "$work/once/report.txt"
echo '"$bin" -seed=1 -runs="$runs" # only once' > "$work/once/run.sh"
{ echo "simple//made/up:once__bin $work/once/run.sh"; echo "simple//made/up:once[script] $work/once/run.sh"; } >> "$work/listing"
given_ once
code=0
run_ "$work/longonce" simple//made/up:once=1@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: long run with only one seed line gave exit $code, want 1"; fail=1; }
want_ "long run with only one seed line stops" '^fuzz: simple//made/up:once: long seed 1 tries 2000: fail no script$'
code=0
FUZZ_NAMES_ONLY=1 run_ "$work/longnames" simple//made/up:lfail=20261224 simple//made/up:lfail=20261224@2000+long simple//made/up:lpass=20261224 simple//made/up:lpass=20261224@2000+long || code=$?
[ "$code" = 1 ] || { echo "fuzz-test: names only with failing long run gave exit $code, want 1"; fail=1; }
want_ "names only: failing long run names target only" '^fuzz: simple//made/up:lfail failed$'
if grep -q 'lpass failed\|reproduce\|rc=\|len_control\|20261224\|long seed' "$work/log"; then echo "fuzz-test: names only printed more than names for long"; fail=1; fi
for bad in =x =1,,2 = '=1;2' =1@ =1@0 =1@x =1@20001 =1@4000@5000 =1+ =1+bad =1+long+ordinary =1+long@2000 =1@0+long =1@2001+long =1@15000+long =1@20001+long; do
  code=0
  run_ "$work/bad" "simple//made/up:good$bad" || code=$?
  [ "$code" = 2 ] || { echo "fuzz-test: seeds '$bad' gave exit $code, want 2"; fail=1; }
done
printf '#!/bin/sh\necho "$*"\n' > "$work/docker"
chmod 755 "$work/docker"
(cd "$work" && PATH="$work:$PATH" RUNNER_TEMP="$work" BUCK2_BIN=/made/up SIMPLE_IMAGE=made-up FUZZ_NAMES_ONLY=1 FUZZ_RUNS=77 "$here/in-image.sh" true) > "$work/log" || fail=1
want_ "names only reaches the container" ' -e FUZZ_NAMES_ONLY=1 '
want_ "the number of runs reaches the container" ' -e FUZZ_RUNS=77 '
want_ "the fuzz step gets the profile of the repository" " --security-opt seccomp=$work/.github/ci/fuzz-seccomp.json "
(cd "$work" && PATH="$work:$PATH" RUNNER_TEMP="$work" BUCK2_BIN=/made/up SIMPLE_IMAGE=made-up FUZZ_NAMES_ONLY= "$here/in-image.sh" true) > "$work/log" || fail=1
want_ "a fuzz step that sets the variable to nothing gets it too" " --security-opt seccomp=$work/.github/ci/fuzz-seccomp.json "
(cd "$work" && unset FUZZ_NAMES_ONLY && PATH="$work:$PATH" RUNNER_TEMP="$work" BUCK2_BIN=/made/up SIMPLE_IMAGE=made-up "$here/in-image.sh" true) > "$work/log" || fail=1
if grep -q -e seccomp -e 'security-opt' "$work/log"; then echo "fuzz-test: a container outside the fuzz step does not have Docker's own profile"; fail=1; fi
profile="$(jq -S -c '{names: ["personality"], action: "SCMP_ACT_ALLOW", args: [{index: 0, value: 262144, op: "SCMP_CMP_EQ"}]} as $added
  | .syscalls |= map(del(.comment)) | if [.syscalls[] | select(. == $added)] | length != 1 then error("not one rule for personality") else .syscalls |= map(select(. != $added)) end' \
  "$here/fuzz-seccomp.json" | sha256sum)"
[ "${profile%% *}" = 999af581d4d37890285afb9c0c9155ad3919889a774e4f431638287f5e75af09 ] || { echo "fuzz-test: fuzz-seccomp.json is not Docker's default profile with personality 0x40000 alone"; fail=1; }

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

# Shared tries in a run of everything in the queue (fuzz-split.sh): no try is lost, a quick program keeps its one seed, a broken table drops nothing.
printf 'a\t120\nb\t120.1\nc\t300\nd\t1069\ne\tmany\ngone\t900\n' > "$work/split.times"
printf 'a\nb\nc\nd\ne\nf\n' > "$work/split.all"
have="$("$here/fuzz-split.sh" "$work/split.all" "$work/split.times" 20000 "$work/split.table" "$work/split.seeds" 2> "$work/log" | xargs)"
[ "$have" = "b 10000 c 6667 d 5000" ] || { echo "fuzz-test: shared tries: '$have'"; fail=1; }
[ "$(xargs < "$work/split.seeds")" = "a 1 b 2 c 3 d 4 e 1 f 1" ] || { echo "fuzz-test: shared tries: seeds $(xargs < "$work/split.seeds")"; fail=1; }
[ "$(sort "$work/split.table" | xargs)" = "a 120 b 60.0 c 100.0 d 267.2 gone 900" ] || { echo "fuzz-test: shared tries: seconds $(sort "$work/split.table" | xargs)"; fail=1; }
want_ "the log says how many share" '^fuzz-split: 3 of 6 smokes share their 20000 tries among 2 to 4 seeds$'
have="$("$here/fuzz-split.sh" "$work/split.all" /dev/null 20000 "$work/split.table" "$work/split.seeds" 2> /dev/null)"
[ -z "$have" ] && [ "$(cut -f1 "$work/split.seeds")" = "$(cat "$work/split.all")" ] || { echo "fuzz-test: shared tries: without a table '$have'"; fail=1; }
have="$("$here/fuzz-split.sh" "$work/split.all" "$work/split.times" 15000 "$work/split.table" "$work/split.seeds" 2> "$work/log" | xargs)"
[ "$have" = "b 7500 c 5000 d 5000" ] || { echo "fuzz-test: shared tries at 15000: '$have'"; fail=1; }
[ "$(xargs < "$work/split.seeds")" = "a 1 b 2 c 3 d 3 e 1 f 1" ] || { echo "fuzz-test: shared tries at 15000: seeds $(xargs < "$work/split.seeds")"; fail=1; }
[ "$(grep '^d	' "$work/split.table")" = "d	356.3" ] || { echo "fuzz-test: shared tries at 15000 kept wrong safe time: $(grep '^d	' "$work/split.table")"; fail=1; }
want_ "the log caps 15000 at 3 seeds of at least 5000" '^fuzz-split: 3 of 6 smokes share their 15000 tries among 2 to 3 seeds$'
{ echo "# mix ordinary=15000 long=2000"; cat "$work/split.times"; } > "$work/split.mix15"
"$here/fuzz-split.sh" "$work/split.all" "$work/split.mix15" 20000 "$work/split.table" "$work/split.seeds" > /dev/null 2>&1
[ "$(grep '^c	' "$work/split.table")" = "c	133.3" ] || { echo "fuzz-test: shared tries from 15000 table at 20000 wrong: $(grep '^c	' "$work/split.table")"; fail=1; }
have="$("$here/fuzz-split.sh" "$work/split.all" "$work/split.times" 4000 "$work/split.table" "$work/split.seeds" 2> /dev/null)"
[ -z "$have" ] || { echo "fuzz-test: shared tries below floor split: '$have'"; fail=1; }

# Fewer tries for what is far from the change (fuzz-tries.sh), with its numbers: no program under 8 seconds, none under 5000 tries.
awk 'BEGIN { for (i = 1; i <= 200; i++) { printf "quick%03d\t2\n", i; printf "mid%03d\t40\n", i }; print "giant\t300"; print "near\t60" }' | sort > "$work/heavy"
cut -f1 "$work/heavy" > "$work/heavy.all"
echo near > "$work/heavy.near"
tries_() { # tries_ SELECTED NEAR [TABLE]: the programs with fewer tries, and the table and the word they leave
  "$here/fuzz-tries.sh" "$work/heavy.all" "$1" "$2" 240/7 "${3:-$work/heavy}" 20000 "$work/tries.table" 2> "$work/log"
}
is_() { if [ "$2" = "$3" ]; then echo "fuzz-test: $1: ok"; else echo "fuzz-test: $1: '$3', want '$2'"; fail=1; fi; }
grep '^mid0[0-2]\|^near\|^quick' "$work/heavy.all" > "$work/light"
is_ "a selection that ends in time makes all its tries" "" "$(tries_ "$work/light" "$work/heavy.near")"
is_ "and has the seconds as they were" "$(cut -f1 "$work/heavy")" "$(cut -f1 "$work/tries.table")"
want_ "the log says that nothing changed" '^fuzz-tries: 1 of 230 programs near the change; none makes fewer tries, all others 20000; the jobs would take up to 240 s and now take up to 240 s (calculated)$'
grep '^mid0\|^near\|^quick' "$work/heavy.all" > "$work/medium"
tries_ "$work/medium" "$work/heavy.near" > "$work/few"
is_ "a heavy selection: every far program above the limit, and no other" "$(grep '^mid0' "$work/heavy.all")" "$(cut -f1 "$work/few")"
is_ "with the most tries that end in time" 8000 "$(cut -f2 "$work/few" | sort -u)"
is_ "the table has the seconds of the fewer tries" "mid001	16.0" "$(grep '^mid001' "$work/tries.table")"
is_ "and all of the near program" "near	60.0" "$(grep '^near' "$work/tries.table")"
want_ "the log says how long the jobs now take" 'near the change; 99 make 8000 to 8000 tries, all others 20000; the jobs would take up to [3-9][0-9][0-9] s and now take up to 240 s (calculated)$'
tries_ "$work/heavy.all" "$work/heavy.near" > "$work/few"
is_ "a selection too heavy for any limit: no program under 5000 tries" 5000 "$(cut -f2 "$work/few" | sort -un | head -n 1)"
is_ "nor a quick one shortened" "" "$(grep quick "$work/few" || true)"
is_ "the slowest program, far from the change, is shortened" "giant	5000" "$(grep giant "$work/few")"
printf 'giant\nnear\n' > "$work/two.near"
tries_ "$work/heavy.all" "$work/two.near" > "$work/few"
is_ "near the change it makes the tries of 140 seconds" "giant	10000" "$(grep 'giant\|near' "$work/few")"
{ echo giant; grep '^mid00[1-9]\|^quick' "$work/heavy.all"; } | sort > "$work/slow"
is_ "a slow near program alone is what makes a selection heavy" "giant	10000" "$(tries_ "$work/slow" "$work/two.near")"
want_ "and its job then ends in time" '1 make 10000 to 10000 tries, all others 20000; the jobs would take up to 40[0-9] s and now take up to 25[0-9] s (calculated)$'
is_ "with all of them near only the slow one is shortened" "giant	10000" "$(tries_ "$work/heavy.all" "$work/heavy.all")"
sed 's/^giant.*/giant	900/' "$work/heavy" > "$work/slower"
is_ "a near program makes 5000 tries, however slow" "giant	5000" "$(tries_ "$work/slow" "$work/two.near" "$work/slower")"
is_ "at 15000 tries a far slow program floors at 5000" "giant	5000" "$("$here/fuzz-tries.sh" "$work/heavy.all" "$work/heavy.all" "$work/heavy.near" 240/7 "$work/heavy" 15000 "$work/tries.table" 2> /dev/null | grep '^giant')"
is_ "at 15000 tries with legacy 20000 table a near 300 s program makes 10000" "giant	10000" "$("$here/fuzz-tries.sh" "$work/heavy.all" "$work/slow" "$work/two.near" 240/7 "$work/heavy" 15000 "$work/tries.table" 2> /dev/null | grep '^giant')"
is_ "and its table time stays scaled by 20000" "giant	150.0" "$(grep '^giant' "$work/tries.table")"
{ echo "# mix ordinary=15000 long=2000"; cat "$work/heavy"; } > "$work/heavy.mix15"
is_ "at 15000 tries with 15000 table a near 300 s program makes 7000" "giant	7000" "$("$here/fuzz-tries.sh" "$work/heavy.all" "$work/slow" "$work/two.near" 240/7 "$work/heavy.mix15" 15000 "$work/tries.table" 2> /dev/null | grep '^giant')"
is_ "and its combined table time keeps the long share whole" "giant	236.0" "$(grep '^giant' "$work/tries.table")"
printf 'mid001\tmany\nmid002\t-1\n\n\t\n' > "$work/torn"
is_ "without measured seconds nothing is shortened" "" "$(tries_ "$work/heavy.all" "$work/heavy.near" "$work/torn")"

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
good_seconds() {
  [ -s "$1" ] && awk -F'\t' 'NR == 1 && /^# mix ordinary=[1-9][0-9]* long=(0|[1-9][0-9]*)$/ { next } !(NF == 2 && $1 ~ /^simple\/\/[^ :]+:[^ :]+$/ && $2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000 && !seen[$1]++) { print "fuzz-test: fuzz-seconds.tsv, line " NR ": " $0; bad = 1; next } { rows++ } END { if (!rows) bad = 1; exit bad }' "$1"
}
if ! good_seconds "$seconds"; then
  echo "fuzz-test: fuzz-seconds.tsv may start with one line \"# mix ordinary=<N> long=<M>\" and must have lines \"TARGET<TAB>SECONDS\", each target once"; fail=1
fi
printf '# mix ordinary=15000 long=2000\n' > "$work/table.hdr_only"
if good_seconds "$work/table.hdr_only" > /dev/null 2>&1; then
  echo "fuzz-test: header-only fuzz-seconds.tsv was accepted"; fail=1
fi
{ sed '1{/^# mix /d}' "$seconds" | cut -f1; echo simple//made/up:new_fuzz; } | sort > "$work/real"
planned_ "fuzz-seconds.tsv, its targets and a new one" "$seconds" "$work/real" "$work/real"

if RUNNER_ENVIRONMENT=self-hosted "$here/addresses.sh" > "$work/log" 2>&1; then echo "fuzz-test: addresses.sh ran on a self-hosted runner"; fail=1; fi
want_ "addresses.sh refuses a machine that is not thrown away" 'guard: not a standard free hosted runner'
if grep -q 'load addresses fixed' "$work/log"; then echo "fuzz-test: addresses.sh changed a machine it refused"; fail=1; fi
[ "$(grep -n 'guard\.sh"$' "$here/addresses.sh" | cut -d: -f1)" -lt "$(grep -n '^sudo' "$here/addresses.sh" | cut -d: -f1)" ] || { echo "fuzz-test: addresses.sh does not ask guard.sh first"; fail=1; }
exit "$fail"
