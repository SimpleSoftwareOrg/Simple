#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT TARGET...: the fuzz smoke. Builds the libFuzzer binary (<target>__bin) of each c_fuzz TARGET for
# toolchains//:linux_fuzz on the runner (.github/ci/local.buckconfig), then runs each with -seed=1 -runs=$FUZZ_RUNS, at most
# $FUZZ_SECONDS seconds, four at a time. Run inside the worker image (in-image.sh). Writes OUT.verdicts ("TARGET<TAB>pass|fail rc=N"),
# keeps each run's log and reproducer under OUT.d/, and exits 1 when the build or a run failed.
set -uo pipefail
out="$1"
shift
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz --console simple)
mkdir -p "$out.d"
: > "$out.verdicts"
code=0
gate/tools/buck2 build "${flags[@]}" --show-full-output "${@/%/__bin}" > "$out.listing" || code=1
gate/tools/buck2 kill > /dev/null 2>&1 || true
export out
run() { # run TARGET BINARY
  name="$(printf '%s' "$1" | tr -c 'A-Za-z0-9_\n' '_')"
  work="$out.d/$name"
  mkdir -p "$work"
  status=0
  ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
    "$2" -seed=1 -runs="$FUZZ_RUNS" -max_total_time="$FUZZ_SECONDS" -artifact_prefix="$work/" > "$work/log.txt" 2>&1 || status=$?
  if [ "$status" = 0 ]; then printf '%s\tpass\n' "$1"; else printf '%s\tfail rc=%s\n' "$1" "$status"; fi
}
export -f run
sed -nE 's/^(.*)__bin (.*)$/\1 \2/p' "$out.listing" | xargs -r -P 4 -n 2 bash -c 'run "$1" "$2"' fuzz >> "$out.verdicts"
built="$(wc -l < "$out.verdicts")"
failed="$(grep -c 'fail' "$out.verdicts" || true)"
echo "fuzz: $# targets, $built run, $failed failed (-seed=1 -runs=$FUZZ_RUNS, at most $FUZZ_SECONDS s each)"
grep 'fail' "$out.verdicts" || true
[ "$built" = "$#" ] || code=1
[ "$failed" = 0 ] || code=1
exit "$code"
