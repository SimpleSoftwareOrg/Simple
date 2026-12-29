#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT TARGET[=SEEDS[@TRIES]]...: the fuzz smoke. Builds each c_fuzz TARGET for toolchains//:linux_fuzz: its fuzz_run, the gate's
# Buck2 action that runs the libFuzzer binary with -seed=1 -runs=$FUZZ_RUNS ([rigor] fuzz_runs) and writes the verdict, the report, the
# reproducer and the count of its runs as its outputs. A run that says pass and stopped short of its runs (the gate's time guard) fails here;
# the nightly tier only makes that guard 3300 s instead of 600 s, which the slowest targets need: the runs stay $FUZZ_RUNS at most.
# Each run turns random load addresses off for its program (setarch -R), so an unchanged binary gives the same verdict; the container must
# allow that call (in-image.sh, fuzz-seccomp.json). SEEDS is a list like 1,2,3 (default 1): each seed but 1 runs the action's own script
# (TARGET[script]) with that seed in place of 1 and the action's own arguments, one at a time on each processor. When no list has a 1 (the
# nightly, whose seed is the date), the action itself makes one try only, and its verdict does not count. A target with TRIES (fuzz-tries.sh) makes only so
# many, by its script, also for seed 1: its action does not run, so OUT.actions has no seconds of it, and the table of seconds learns none. Every
# action runs here (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Writes OUT.verdicts
# ("TARGET<TAB>SEED<TAB>pass|fail ...") and OUT.actions (the action-end events, for the seconds of each target), copies each failed run's
# report and reproducer under OUT.d/, and exits 1 when the build or a run failed. With FUZZ_NAMES_ONLY=1 (the nightly, whose seed nobody has
# tried before) the log says of a red target only "TARGET failed", without seed, report and command.
set -uo pipefail
out="$1"
shift
mkdir -p "$out.d"
: > "$out.verdicts"
: > "$out.again"
code=0
declare -A seeds=() first=() tries=()
targets=() built=() more=() own=1
for item in "$@"; do
  target="${item%%=*}"
  list=1
  [ "$target" = "$item" ] || list="${item#*=}"
  if [ "${list%@*}" != "$list" ]; then
    tries[$target]="${list##*@}" list="${list%@*}"
    [[ "${tries[$target]}" =~ ^[1-9][0-9]{0,8}$ ]] && [ "${tries[$target]}" -le "$FUZZ_RUNS" ] || { echo "fuzz: $item: the tries must be a number up to $FUZZ_RUNS" >&2; exit 2; }
  fi
  [[ "$list" =~ ^[1-9][0-9]{0,8}(,[1-9][0-9]{0,8})*$ ]] || { echo "fuzz: $item: seeds must be a list like 1,2,3" >&2; exit 2; }
  targets+=("$target")
  if [ -n "${tries[$target]:-}" ]; then
    first[$target]="" seeds[$target]="$(tr ',' ' ' <<< "$list")"
    more+=("${target}[needed]" "${target}__bin" "${target}[script]")
    continue
  fi
  built+=("$target")
  case ",$list," in *,1,*) first[$target]=1 own="$FUZZ_RUNS" ;; *) first[$target]="" ;; esac
  seeds[$target]="$(tr ',' '\n' <<< "$list" | grep -v -x 1 | tr '\n' ' ')"
  [ -z "${seeds[$target]% }" ] || more+=("${target}__bin" "${target}[script]")
done
flags=(--config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz --console simple -c rigor.fuzz_tier=nightly -c "rigor.fuzz_runs=$own")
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
made() { echo "${tries[$1]:-$FUZZ_RUNS}"; } # made TARGET: the tries it is to make with each seed
reproduce() { # reproduce TARGET SEED
  echo "reproduce, from Simple's root inside the worker image, whose container needs --security-opt seccomp=.github/ci/fuzz-seccomp.json: FUZZ_RUNS=$FUZZ_RUNS .github/ci/fuzz.sh \"\$(mktemp -d)/out\" $1=$2${tries[$1]:+@${tries[$1]}}"
}
kept_name() { printf '%s' "$1" | tr -c 'A-Za-z0-9_\n' '_'; }
kept() { # kept TARGET SEED: where the report and the reproducer of a failed run are copied
  printf '%s/%s-seed-%s' "$out.d" "$(kept_name "$1")" "$2"
}
verdict() { # verdict TARGET SEED DIR: notes what the run left in DIR
  local word keep budget ran
  word="$(cat "$3/verdict" 2> /dev/null || echo "fail no verdict")"
  if [ "$word" = pass ]; then
    budget="$(sed -n 's/.*"budget":\([0-9][0-9]*\).*/\1/p' "$3/stats.json" 2> /dev/null)"
    ran="$(sed -n 's/.*"runs_done":\([0-9][0-9]*\).*/\1/p' "$3/stats.json" 2> /dev/null)"
    [ -n "$budget" ] && [ -n "$ran" ] && [ "$ran" -ge "$budget" ] || word="fail short of its runs: ${ran:-?} of ${budget:-?}"
  fi
  printf '%s\t%s\t%s\n' "$1" "$2" "$word" >> "$out.verdicts"
  [ "$word" != pass ] || return 0
  keep="$(kept "$1" "$2")"
  mkdir -p "$keep"
  [ ! -f "$3/report.txt" ] || cp "$3/report.txt" "$keep/report.txt"
  [ ! -s "$3/crash" ] || cp "$3/crash" "$keep/crash"
}
repeat() { # repeat TARGET SEED SYMBOLIZER WORK: the script of TARGET's fuzz_run with SEED in place of 1, its outputs in WORK
  local script="${report["$1[script]"]}" given="$out.d/given/$(kept_name "$1")" words most
  mkdir -p "$4"
  [ "$(grep -c -- ' -seed=1 ' "$script")" = 2 ] && [ -s "$given" ] || { echo "fail no script" > "$4/verdict"; return 0; }
  sed "s/ -seed=1 / -seed=$2 /" "$script" > "$4/run.sh"
  mapfile -d '' words < "$given" # the runs, the tier's runs, the seconds of the time guard, then the files of the corpus
  most="${words[0]}"
  [ "$most" -le "$(made "$1")" ] || words[0]="$(made "$1")"
  while :; do
    /bin/sh "$4/run.sh" "${report["${1}__bin"]}" "$4/report.txt" "$4/crash" "$4/verdict" "$4/stats.json" "$4/replayed.txt" "$3" \
      "${words[@]:0:3}" "$given.unnamed" "${words[@]:3}" || true
    # The gate passes no run that found no new input. In fewer tries that may be so without a fault: then the target makes them all.
    [ "${words[0]}" != "$most" ] && [ "$(cat "$4/verdict" 2> /dev/null)" = "fail rc=0" ] || break
    words[0]="$most"
    echo "$1" >> "$out.again"
  done
}
arguments() { # the other arguments of each target's fuzz_run, from its attributes: OUT.d/given/NAME, and the seeds it does not list in NAME.unnamed
  mkdir -p "$out.d/given"
  gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig -c rigor.fuzz_tier=nightly -c "rigor.fuzz_runs=$FUZZ_RUNS" --json \
    --output-attribute '^(corpus|runs|seconds|tier_runs|unnamed_seeds)$' "set(${targets[*]})" > "$out.attributes" || return 1
  python3 -I -c '
import json, re, sys
for target, has in json.load(open(sys.argv[1])).items():
    place = sys.argv[2] + "/" + re.sub("[^A-Za-z0-9_]", "_", target)
    words = [str(has[name]) for name in ("runs", "tier_runs", "seconds")] + [path.split("//", 1)[1] for path in has["corpus"]]
    open(place + ".unnamed", "w").write("\n".join(has["unnamed_seeds"]))
    open(place, "w").write("".join(word + "\0" for word in words))
' "$out.attributes" "$out.d/given"
}
gate/tools/buck2 kill > /dev/null 2>&1 || true
"$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --show-full-output "${built[@]}" "${more[@]}" > "$out.listing" || code=1
gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' > "$out.actions" || true
[ "${#more[@]}" = 0 ] || arguments || code=1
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
      [ -f "${report["${target}[script]"]:-}" ] && [ -f "${report["${target}__bin"]:-}" ] && [ -n "$symbolizer" ] || continue
      while [ "$(jobs -rp | wc -l)" -ge "$(nproc)" ]; do wait -n || true; done
      repeat "$target" "$seed" "$symbolizer" "$(kept "$target" "$seed").work" &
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
echo "fuzz: ${#targets[@]} targets, $wanted runs, $ran verdicts, $failed failed (-runs=$FUZZ_RUNS)"
[ "${#tries[@]}" = 0 ] || echo "fuzz: tries: $(for target in "${targets[@]}"; do made "$target"; done | sort -rn | uniq -c | awk '{ printf "%s%d targets with %d", (NR > 1 ? ", " : ""), $1, $2 }'); $(wc -l < "$out.again") of the runs made all tries after all, since the fewer found nothing new"
if [ -n "${FUZZ_NAMES_ONLY:-}" ]; then
  for target in "${targets[@]}"; do
    [ "$(awk -F'\t' -v target="$target" '$1 == target && $3 == "pass"' "$out.verdicts" | wc -l)" = "$(wc -w <<< "${first[$target]} ${seeds[$target]}")" ] ||
      echo "fuzz: $target failed"
  done
  [ "$ran" = "$wanted" ] && [ "$failed" = 0 ] || code=1
  exit "$code"
fi
echo "::group::every run: target, seed, verdict"
awk -F'\t' '{ print $1 " seed " $2 ": " $3 }' "$out.verdicts"
echo "::endgroup::"
for target in "${targets[@]}"; do
  for seed in ${first[$target]} ${seeds[$target]}; do
    word="$(awk -F'\t' -v target="$target" -v seed="$seed" '$1 == target && $2 == seed { print $3; exit }' "$out.verdicts")"
    [ "$word" != pass ] || continue
    text="$(kept "$target" "$seed")/report.txt"
    echo "fuzz: $target: seed $seed: ${word:-no verdict}"
    if [ -f "$text" ]; then show "$text"; else echo "  no report: not built, or its run left none"; fi
    reproduce "$target" "$seed"
  done
done
[ "$ran" = "$wanted" ] || code=1
[ "$failed" = 0 ] || code=1
exit "$code"
