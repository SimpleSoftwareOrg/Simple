#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT TARGET...: the fuzz smoke. Builds each c_fuzz TARGET for toolchains//:linux_fuzz: its fuzz_run, the gate's
# Buck2 action that runs the libFuzzer binary with -seed=1 -runs=$FUZZ_RUNS ([rigor] fuzz_runs) and writes the verdict, the report and
# the reproducer as its outputs. The count is in the action, and no time limit is, so an unchanged binary gives the same verdict. Every
# action runs here (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Writes OUT.verdicts
# ("TARGET<TAB>pass|fail rc=N") and OUT.actions (the action-end events, for the seconds of each target), copies each failed run's report and reproducer under OUT.d/, and exits 1 when the build or a run failed.
set -uo pipefail
out="$1"
shift
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz --console simple -c "rigor.fuzz_runs=$FUZZ_RUNS")
mkdir -p "$out.d"
: > "$out.verdicts"
code=0
gate/tools/buck2 build "${flags[@]}" --show-full-output "$@" > "$out.listing" || code=1
gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' > "$out.actions" || true
gate/tools/buck2 kill > /dev/null 2>&1 || true
while read -r target report; do
  [ -f "$report" ] || continue
  dir="$(dirname "$report")"
  verdict="$(cat "$dir/verdict" 2> /dev/null || echo "fail no verdict")"
  printf '%s\t%s\n' "$target" "$verdict" >> "$out.verdicts"
  if [ "$verdict" != pass ]; then
    name="$(printf '%s' "$target" | tr -c 'A-Za-z0-9_\n' '_')"
    mkdir -p "$out.d/$name"
    cp "$report" "$out.d/$name/report.txt"
    [ ! -s "$dir/crash" ] || cp "$dir/crash" "$out.d/$name/crash"
  fi
done < "$out.listing"
ran="$(wc -l < "$out.verdicts")"
failed="$(grep -c -v -P '\tpass$' "$out.verdicts" || true)"
echo "fuzz: $# targets, $ran verdicts, $failed failed (-seed=1 -runs=$FUZZ_RUNS)"
grep -v -P '\tpass$' "$out.verdicts" || true
[ "$ran" = "$#" ] || code=1
[ "$failed" = 0 ] || code=1
exit "$code"
