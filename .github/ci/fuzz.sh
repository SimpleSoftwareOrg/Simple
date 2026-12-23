#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT TARGET[=SEEDS]...: the fuzz smoke. Builds each c_fuzz TARGET for toolchains//:linux_fuzz: its fuzz_run, the gate's
# Buck2 action that runs the libFuzzer binary with -seed=1 -runs=$FUZZ_RUNS ([rigor] fuzz_runs) and writes the verdict, the report and
# the reproducer as its outputs. The count is in the action, and no time limit is, so an unchanged binary gives the same verdict where
# programs are loaded at fixed addresses (addresses.sh; the log says which it was). SEEDS is a list like 1,2,3 (default 1): each seed but
# 1 runs the action's own script with that seed in place of 1, one at a time on each processor. When no list has a 1 (the nightly, whose
# seed is the date), the action itself makes one try only, to have its script, and its verdict does not count. Every
# action runs here (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Writes OUT.verdicts
# ("TARGET<TAB>SEED<TAB>pass|fail rc=N") and OUT.actions (the action-end events, for the seconds of each target), copies each failed run's
# report and reproducer under OUT.d/, and exits 1 when the build or a run failed. With FUZZ_NAMES_ONLY=1 (the nightly, whose seed nobody has
# tried before) the log says of a red target only "TARGET failed", without seed, report and command.
set -uo pipefail
out="$1"
shift
mkdir -p "$out.d"
: > "$out.verdicts"
code=0
declare -A seeds=() first=()
targets=() more=() own=1
for item in "$@"; do
  target="${item%%=*}"
  list=1
  [ "$target" = "$item" ] || list="${item#*=}"
  [[ "$list" =~ ^[1-9][0-9]{0,8}(,[1-9][0-9]{0,8})*$ ]] || { echo "fuzz: $item: seeds must be a list like 1,2,3" >&2; exit 2; }
  targets+=("$target")
  case ",$list," in *,1,*) first[$target]=1 own="$FUZZ_RUNS" ;; *) first[$target]="" ;; esac
  seeds[$target]="$(tr ',' '\n' <<< "$list" | grep -v -x 1 | tr '\n' ' ')"
  [ -z "${seeds[$target]% }" ] || more+=("${target}__bin")
done
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz --console simple -c "rigor.fuzz_runs=$own")
addresses=random
if [ "$(cat /proc/sys/kernel/randomize_va_space)" = 0 ] || (((0x$(cat /proc/self/personality) & 0x0040000) != 0)); then addresses=fixed; fi
printable() {
  LC_ALL=C tr -d '\000-\010\013-\037\177' | LC_ALL=C cut -b 1-300 | sed -e 's/##\[/## [/g' -e 's/^/  | /'
}
show() {
  local lines
  lines="$(wc -l < "$1")"
  if [ "$lines" -le 80 ]; then printable < "$1"; return; fi
  head -n 60 "$1" | printable
  echo "  ... $((lines - 80)) lines left out ..."
  tail -n 20 "$1" | printable
}
reproduce() { # reproduce TARGET SEED
  echo "reproduce, from Simple's root inside the worker image: FUZZ_RUNS=$FUZZ_RUNS .github/ci/fuzz.sh \"\$(mktemp -d)/out\" $1=$2"
  [ "$addresses" != fixed ] || echo "  with fixed addresses, as here: setarch -R in front of .github/ci/fuzz.sh; a container needs --security-opt seccomp=unconfined for it"
}
kept() { # kept TARGET SEED: where the report and the reproducer of a failed run are copied
  printf '%s/%s-seed-%s' "$out.d" "$(printf '%s' "$1" | tr -c 'A-Za-z0-9_\n' '_')" "$2"
}
verdict() { # verdict TARGET SEED DIR: notes what the run left in DIR
  local word keep
  word="$(cat "$3/verdict" 2> /dev/null || echo "fail no verdict")"
  printf '%s\t%s\t%s\n' "$1" "$2" "$word" >> "$out.verdicts"
  [ "$word" != pass ] || return 0
  keep="$(kept "$1" "$2")"
  mkdir -p "$keep"
  [ ! -f "$3/report.txt" ] || cp "$3/report.txt" "$keep/report.txt"
  [ ! -s "$3/crash" ] || cp "$3/crash" "$keep/crash"
}
repeat() { # repeat DIR SEED BIN SYMBOLIZER WORK: the script of the fuzz_run in DIR with SEED in place of 1, its outputs in WORK
  mkdir -p "$5"
  [ "$(grep -c -- " -seed=1 -runs=$own " "$1/run.sh") $(grep -c "\"^Done $own runs in \"" "$1/run.sh")" = "2 1" ] || { echo "fail no script" > "$5/verdict"; return 0; }
  sed "s/ -seed=1 -runs=$own / -seed=$2 -runs=$FUZZ_RUNS /; s/\"^Done $own runs in \"/\"^Done $FUZZ_RUNS runs in \"/" "$1/run.sh" > "$5/run.sh"
  /bin/sh "$5/run.sh" "$3" "$5/report.txt" "$5/crash" "$5/verdict" "$4" || true
}
gate/tools/buck2 kill > /dev/null 2>&1 || true
gate/tools/buck2 build "${flags[@]}" --show-full-output "${targets[@]}" "${more[@]}" > "$out.listing" || code=1
gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' > "$out.actions" || true
gate/tools/buck2 kill > /dev/null 2>&1 || true
declare -A report=()
while read -r target path; do report[$target]="$path"; done < "$out.listing"
for target in "${targets[@]}"; do
  [ -z "${first[$target]}" ] || [ ! -f "${report[$target]:-}" ] || verdict "$target" 1 "$(dirname "${report[$target]}")"
done
if [ "${#more[@]}" -gt 0 ]; then
  symbolizer="$(find buck-out/v2/art/toolchains -path '*/__llvm__/tree/bin/llvm-symbolizer' 2> /dev/null | head -n 1)"
  for target in "${targets[@]}"; do
    for seed in ${seeds[$target]}; do
      [ -f "${report[$target]:-}" ] && [ -f "${report[${target}__bin]:-}" ] && [ -n "$symbolizer" ] || continue
      while [ "$(jobs -rp | wc -l)" -ge "$(nproc)" ]; do wait -n || true; done
      repeat "$(dirname "${report[$target]}")" "$seed" "${report[${target}__bin]}" "$symbolizer" "$(kept "$target" "$seed").work" &
    done
  done
  wait
  for target in "${targets[@]}"; do
    for seed in ${seeds[$target]}; do verdict "$target" "$seed" "$(kept "$target" "$seed").work"; rm -rf "$(kept "$target" "$seed").work"; done
  done
fi
wanted=0
for target in "${targets[@]}"; do for seed in ${first[$target]} ${seeds[$target]}; do wanted=$((wanted + 1)); done; done
ran="$(wc -l < "$out.verdicts")"
failed="$(grep -c -v -P '\tpass$' "$out.verdicts" || true)"
echo "fuzz: ${#targets[@]} targets, $wanted runs, $ran verdicts, $failed failed (-runs=$FUZZ_RUNS, load addresses $addresses)"
if [ -n "${FUZZ_NAMES_ONLY:-}" ]; then
  for target in "${targets[@]}"; do
    [ "$(awk -F'\t' -v target="$target" '$1 == target && $3 == "pass"' "$out.verdicts" | wc -l)" = "$(wc -w <<< "${first[$target]} ${seeds[$target]}")" ] ||
      echo "fuzz: $target failed"
  done
  [ "$ran" = "$wanted" ] && [ "$failed" = 0 ] || code=1
  exit "$code"
fi
echo "::group::every run: target, seed, load addresses, verdict"
awk -F'\t' -v addresses="$addresses" '{ print $1 " seed " $2 " addresses " addresses ": " $3 }' "$out.verdicts"
echo "::endgroup::"
for target in "${targets[@]}"; do
  for seed in ${first[$target]} ${seeds[$target]}; do
    word="$(awk -F'\t' -v target="$target" -v seed="$seed" '$1 == target && $2 == seed { print $3; exit }' "$out.verdicts")"
    [ "$word" != pass ] || continue
    text="$(kept "$target" "$seed")/report.txt"
    echo "fuzz: $target: seed $seed, load addresses $addresses: ${word:-no verdict}"
    if [ -f "$text" ]; then show "$text"; else echo "  no report: not built, or its run left none"; fi
    reproduce "$target" "$seed"
  done
done
[ "$ran" = "$wanted" ] || code=1
[ "$failed" = 0 ] || code=1
exit "$code"
