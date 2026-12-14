#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT TARGET...: the fuzz smoke. Builds each c_fuzz TARGET for toolchains//:linux_fuzz: its fuzz_run, the gate's
# Buck2 action that runs the libFuzzer binary with -seed=1 -runs=$FUZZ_RUNS ([rigor] fuzz_runs) and writes the verdict, the report and
# the reproducer as its outputs. The count is in the action, and no time limit is, so an unchanged binary gives the same verdict: with
# CI_CACHE=on (cache.sh) the action comes from the job's build cache when nothing it reads changed; otherwise everything runs here
# (.github/ci/local.buckconfig). Run inside the worker image (in-image.sh). Writes OUT.verdicts ("TARGET<TAB>pass|fail rc=N"), copies each
# failed run's report and reproducer under OUT.d/, and exits 1 when the build or a run failed. A build that failed on a download from the
# cache is built again by a fresh daemon, then once more with no cache, so a bad cache costs time, never a verdict.
set -uo pipefail
out="$1"
shift
flags=(--target-platforms toolchains//:linux_fuzz --console simple -c "rigor.fuzz_runs=$FUZZ_RUNS")
[ "${CI_CACHE:-off}" = on ] || flags=(--config-file .github/ci/local.buckconfig "${flags[@]}")
mkdir -p "$out.d"
: > "$out.verdicts"
code=0
for try in 1 2 3; do
  status=0
  gate/tools/buck2 build "${flags[@]}" --show-full-output "$@" > "$out.listing" 2> "$out.try" || status=$?
  cat "$out.try" >&2
  if [ "$status" = 0 ] || [ "$try" = 3 ] || ! grep -q -E 'materialize_inputs_failed|Error downloading digest' "$out.try"; then break; fi
  gate/tools/buck2 kill > /dev/null 2>&1 || true
  if [ "$try" = 1 ]; then echo "fuzz.sh: a download from the build cache failed (exit $status); building again" >&2; continue; fi
  echo "fuzz.sh: a download from the build cache failed again (exit $status); building with no cache" >&2
  [ ! -f .buckconfig.local ] || mv .buckconfig.local .buckconfig.local.off
  flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz --console simple -c "rigor.fuzz_runs=$FUZZ_RUNS")
done
[ "$status" = 0 ] || code=1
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
