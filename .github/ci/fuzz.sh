#!/usr/bin/env bash
# .github/ci/fuzz.sh OUT TARGET[=SEEDS[@TRIES][+KIND]]...: the fuzz smoke. Builds each c_fuzz TARGET for toolchains//:linux_fuzz: its fuzz_run, the gate's
# Buck2 action that runs the libFuzzer binary with -seed=1 -runs=$FUZZ_RUNS ([rigor] fuzz_runs) and writes the verdict, the report, the
# reproducer and the count of its runs as its outputs. A run that says pass and stopped short of its runs (the gate's time guard) fails here;
# the nightly tier only makes that guard 3300 s instead of 600 s, which the slowest targets need: the runs stay $FUZZ_RUNS at most.
# Each run turns random load addresses off for its program (setarch -R), so an unchanged binary gives the same verdict; the container must
# allow that call (in-image.sh, fuzz-seccomp.json). SEEDS is a list like 1,2,3 (default 1): each ordinary seed but 1 runs the action's own script
# (TARGET[script]) with that seed in place of 1 and the action's own arguments, one at a time on each processor. When no ordinary list has a 1
# at full $FUZZ_RUNS (the nightly, whose seed is the date), the action itself makes one try only, and its verdict does not count.
# KIND is ordinary (default) or long (-len_control=0: long inputs from the first try). A long run always runs TARGET[script] with both places
# rewritten (-seed=1 to -seed=S -len_control=0). Long tries come only from TARGET=SEEDS@TRIES+long (defaulting to 2000 when @TRIES is omitted),
# capped at a fixed 2000 here so in-image.sh stays unchanged without passing FUZZ_LONG_RUNS. A target with TRIES (fuzz-tries.sh, fuzz-split.sh)
# makes only so many, by its script, also for seed 1: its action does not run, so OUT.actions has no seconds of it, and the table of seconds
# learns none. A long run that returns fail rc=0 stays red (and is never retried at full $FUZZ_RUNS) until the gate rule writes runner-verified
# proof of completed runs instead of untrusted stat:: lines.
# Every action runs here (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Writes OUT.verdicts
# ("TARGET<TAB>SEED<TAB>pass|fail ...<TAB>KIND<TAB>TRIES"), OUT.actions (the action-end events, for the ordinary seconds of each target),
# and OUT.long.seconds (the wall seconds measured for each long run via repeat), copies each failed run's report and reproducer under OUT.d/,
# and exits 1 when the build or a run failed. With FUZZ_NAMES_ONLY=1 (the nightly, whose seed nobody has tried before) the log says of a red
# target only "TARGET failed", without kind, seed, tries, report and command.
set -uo pipefail
out="$1"
shift
long_default=2000
long_max=2000
mkdir -p "$out.d"
: > "$out.verdicts"
: > "$out.again"
: > "$out.quiet"
: > "$out.long.seconds"
code=0
declare -A key_target=() key_kind=() seeds=() first=() tries=() seen_target=() target_wanted=() seen_built=() seen_more=()
keys=() all_targets=() built=() more=() own=1
add_more() {
  local label
  for label in "$@"; do
    [ -n "${seen_more[$label]:-}" ] || { seen_more[$label]=1; more+=("$label"); }
  done
}
for item in "$@"; do
  target="${item%%=*}"
  spec=1
  [ "$target" = "$item" ] || spec="${item#*=}"
  kind=ordinary
  if [ "${spec#*+}" != "$spec" ]; then
    kind="${spec##*+}"
    spec="${spec%+*}"
  fi
  [ "$kind" = ordinary ] || [ "$kind" = long ] || { echo "fuzz: $item: the kind must be ordinary or long" >&2; exit 2; }
  has_tries=""
  item_tries=""
  if [ "${spec#*@}" != "$spec" ]; then
    item_tries="${spec##*@}"
    spec="${spec%@*}"
    has_tries=1
    max_tries="$FUZZ_RUNS"
    [ "$kind" != long ] || max_tries="$long_max"
    [[ "$item_tries" =~ ^[1-9][0-9]{0,8}$ ]] && [ "$item_tries" -le "$max_tries" ] || { echo "fuzz: $item: the tries must be a number up to $max_tries" >&2; exit 2; }
  fi
  [[ "$spec" =~ ^[1-9][0-9]{0,8}(,[1-9][0-9]{0,8})*$ ]] || { echo "fuzz: $item: seeds must be a list like 1,2,3" >&2; exit 2; }
  key="$target|$kind"
  [ -z "${key_target[$key]:-}" ] || { echo "fuzz: $item: duplicate target and kind ($kind)" >&2; exit 2; }
  key_target[$key]="$target"
  key_kind[$key]="$kind"
  keys+=("$key")
  if [ -z "${seen_target[$target]:-}" ]; then
    seen_target[$target]=1
    all_targets+=("$target")
    target_wanted[$target]=0
  fi
  count="$(tr ',' '\n' <<< "$spec" | wc -l)"
  target_wanted[$target]=$((target_wanted[$target] + count))
  if [ -n "$has_tries" ]; then
    tries[$key]="$item_tries"
    first[$key]="" seeds[$key]="$(tr ',' ' ' <<< "$spec")"
    add_more "${target}[needed]" "${target}__bin" "${target}[script]"
    continue
  fi
  if [ "$kind" = long ]; then
    tries[$key]="$long_default"
    first[$key]="" seeds[$key]="$(tr ',' ' ' <<< "$spec")"
    add_more "${target}[needed]" "${target}__bin" "${target}[script]"
    continue
  fi
  if [ -z "${seen_built[$target]:-}" ]; then
    seen_built[$target]=1
    built+=("$target")
  fi
  case ",$spec," in *,1,*) first[$key]=1 own="$FUZZ_RUNS" ;; *) first[$key]="" ;; esac
  seeds[$key]="$(tr ',' '\n' <<< "$spec" | grep -v -x 1 | tr '\n' ' ')"
  [ -z "${seeds[$key]% }" ] || add_more "${target}__bin" "${target}[script]"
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
made() { echo "${tries[$1]:-$FUZZ_RUNS}"; } # made KEY: the tries it is to make with each seed
reproduce() { # reproduce TARGET KIND SEED TRIES
  if [ "$2" = long ]; then
    echo "reproduce, from Simple's root inside the worker image, whose container needs --security-opt seccomp=.github/ci/fuzz-seccomp.json: FUZZ_RUNS=$FUZZ_RUNS FUZZ_LONG_RUNS=$4 .github/ci/fuzz.sh \"\$(mktemp -d)/out\" $1=$3@$4+$2"
  else
    echo "reproduce, from Simple's root inside the worker image, whose container needs --security-opt seccomp=.github/ci/fuzz-seccomp.json: FUZZ_RUNS=$FUZZ_RUNS .github/ci/fuzz.sh \"\$(mktemp -d)/out\" $1=$3@$4+$2"
  fi
}
kept_name() { # collision-free encoding matching arguments() and gate-record: keep [A-Za-z0-9], encode every other byte as _xx
  local text="$1" encoded="" idx ch
  local LC_ALL=C
  for ((idx = 0; idx < ${#text}; idx++)); do
    ch="${text:idx:1}"
    case "$ch" in
      [A-Za-z0-9]) encoded+="$ch" ;;
      *) printf -v ch '_%02x' "'$ch"; encoded+="$ch" ;;
    esac
  done
  printf '%s' "$encoded"
}
kept() { # kept TARGET KIND SEED: where the report and the reproducer of a failed run are copied
  if [ "$2" = long ]; then
    printf '%s/%s-long-seed-%s' "$out.d" "$(kept_name "$1")" "$3"
  else
    printf '%s/%s-seed-%s' "$out.d" "$(kept_name "$1")" "$3"
  fi
}
read_stats() { # read_stats FILE: prints 6 lines (budget, runs_done, corpus_files, replayed, phase, reproducer_sha256) or BAD
  python3 -I -c '
import json, sys
def no_dups(pairs):
    out = {}
    for key, val in pairs:
        if key in out:
            raise ValueError("duplicate key")
        out[key] = val
    return out
try:
    with open(sys.argv[1], "r", encoding="utf-8") as handle:
        obj = json.load(handle, object_pairs_hook=no_dups)
    if not isinstance(obj, dict):
        raise ValueError("not dict")
    def num(key):
        if key not in obj:
            return ""
        val = obj[key]
        if isinstance(val, bool) or not isinstance(val, int) or val < 0:
            raise ValueError("bad int")
        return str(val)
    def text(key):
        if key not in obj:
            return ""
        val = obj[key]
        if not isinstance(val, str) or any(ch in val for ch in "\t\r\n"):
            raise ValueError("bad str")
        return val
    for value in (num("budget"), num("runs_done"), num("corpus_files"), num("replayed"), text("phase"), text("reproducer_sha256")):
        print(value)
except Exception:
    print("BAD")
' "$1" 2> /dev/null || echo BAD
}
verdict() { # verdict TARGET KIND SEED TRIES DIR: notes what the run left in DIR
  local target="$1" kind="$2" seed="$3" asked="$4" dir="$5" word keep
  local budget="" ran="" ncorp="" replayed="" phase="" rsha="" has_stats=0
  local -a fields=()
  word="$(cat "$dir/verdict" 2> /dev/null || echo "fail no verdict")"
  word="${word%%$'\n'*}"
  word="${word//$'\r'/}"
  word="${word//$'\t'/ }"
  if [ -f "$dir/stats.json" ]; then
    mapfile -t fields < <(read_stats "$dir/stats.json")
    if [ "${#fields[@]}" = 6 ]; then
      has_stats=1
      budget="${fields[0]}" ran="${fields[1]}" ncorp="${fields[2]}" replayed="${fields[3]}" phase="${fields[4]}" rsha="${fields[5]}"
    fi
  fi
  if [ "$word" = pass ]; then
    if [ "$has_stats" != 1 ] || [ -z "$budget" ] || [ -z "$ran" ] || [ "$ran" -lt "$budget" ] || [ "$budget" -lt "$asked" ]; then
      word="fail short of its runs: ${ran:-?} of ${budget:-?}"
    elif [ -n "$phase" ] && [ "$phase" != budget ]; then
      word="fail phase is $phase"
    elif [ -n "$rsha" ] || [ -s "$dir/crash" ]; then
      word="fail reproducer present"
    elif [ -n "$ncorp" ] && { [ "$ncorp" -gt 0 ] || [ -n "$replayed" ]; } && { [ -z "$replayed" ] || [ "$replayed" != "$ncorp" ]; }; then
      word="fail corpus replay incomplete: ${replayed:-?} of $ncorp"
    fi
  elif [ "$kind" = long ] && [ "$word" = "fail rc=0" ]; then
    # fuzz_rule.bzl does not record runner-verified completed runs for fail rc=0 (runs_done uses untrusted stat:: lines,
    # and report.txt omits Done N runs). Leave every quiet long run red and state what is missing.
    local -a missing=()
    if [ "$has_stats" != 1 ]; then
      missing+=("bad or missing stats.json")
    else
      [ -n "$budget" ] && [ "$budget" -ge "$asked" ] || missing+=("budget ${budget:-?} of $asked")
      [ -z "$phase" ] || [ "$phase" = budget ] || missing+=("phase is $phase")
      [ -z "$rsha" ] || missing+=("reproducer present")
      [ -z "$ncorp" ] || { [ "$ncorp" -eq 0 ] && [ -z "$replayed" ]; } || { [ -n "$replayed" ] && [ "$replayed" = "$ncorp" ]; } || missing+=("replayed ${replayed:-?} of $ncorp")
    fi
    [ ! -s "$dir/crash" ] || missing+=("crash file present")
    if [ ! -f "$dir/report.txt" ]; then
      missing+=("missing report")
    else
      ! grep -q '^seeds: ' "$dir/report.txt" || missing+=("unnamed seeds")
      ! grep -q '^reproducer: ' "$dir/report.txt" || missing+=("reproducer line present")
      grep -q '^corpus: the budget added no unit to it;' "$dir/report.txt" || missing+=("missing corpus-empty line")
    fi
    missing+=("no runner Done count")
    local joined
    printf -v joined '%s; ' "${missing[@]}"
    word="fail rc=0 (missing runner proof: ${joined%; })"
  fi
  printf '%s\t%s\t%s\t%s\t%s\n' "$target" "$seed" "$word" "$kind" "$asked" >> "$out.verdicts"
  [ "$word" != pass ] || return 0
  keep="$(kept "$target" "$kind" "$seed")"
  mkdir -p "$keep"
  [ ! -f "$dir/report.txt" ] || cp "$dir/report.txt" "$keep/report.txt"
  [ ! -s "$dir/crash" ] || cp "$dir/crash" "$keep/crash"
}
repeat() { # repeat TARGET KIND SEED TRIES SYMBOLIZER WORK: TARGET's fuzz_run script with SEED (and -len_control=0 for long), its outputs in WORK
  local target="$1" kind="$2" seed="$3" asked="$4" sym="$5" work="$6"
  local script="${report["$target[script]"]}" given="$out.d/given/$(kept_name "$target")" words most replacement t_start t_end
  rm -rf "$work" "$work.seconds"
  mkdir -p "$work"
  [ "$(grep -o -- ' -seed=1 ' "$script" | wc -l)" = 2 ] && [ -s "$given" ] || { echo "fail no script" > "$work/verdict"; return 0; }
  replacement="-seed=$seed"
  [ "$kind" != long ] || replacement="-seed=$seed -len_control=0"
  sed "s/ -seed=1 / $replacement /g" "$script" > "$work/run.sh"
  [ "$(grep -o -- " $replacement " "$work/run.sh" | wc -l)" = 2 ] || { echo "fail no script" > "$work/verdict"; return 0; }
  mapfile -d '' words < "$given" # the runs, the tier's runs, the seconds of the time guard, then the files of the corpus
  most="${words[0]}"
  if [ "$kind" = long ] || [ "$most" -gt "$asked" ]; then words[0]="$asked"; fi
  t_start="${EPOCHREALTIME:-$SECONDS}"
  while :; do
    /bin/sh "$work/run.sh" "${report["${target}__bin"]}" "$work/report.txt" "$work/crash" "$work/verdict" "$work/stats.json" "$work/replayed.txt" "$sym" \
      "${words[@]:0:3}" "$given.unnamed" "${words[@]:3}" || true
    # The gate passes no run that found no new input. In fewer ordinary tries that may be so without a fault: then the target makes them all.
    # A long run never retries with $most (that would multiply cost); it stays red until the gate writes runner-verified proof.
    [ "$kind" = ordinary ] && [ "${words[0]}" != "$most" ] && [ "$(cat "$work/verdict" 2> /dev/null)" = "fail rc=0" ] || break
    words[0]="$most"
    echo "$target" >> "$out.again"
  done
  if [ "$kind" = long ]; then
    t_end="${EPOCHREALTIME:-$SECONDS}"
    awk -v s="$t_start" -v e="$t_end" 'BEGIN { d = e - s; if (d < 0) d = 0; printf "%.1f\n", d }' > "$work.seconds"
  fi
}
arguments() { # the other arguments of each target's fuzz_run, from its attributes: OUT.d/given/NAME, and the seeds it does not list in NAME.unnamed
  rm -rf "$out.d/given"
  mkdir -p "$out.d/given"
  gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig -c rigor.fuzz_tier=nightly -c "rigor.fuzz_runs=$FUZZ_RUNS" --json \
    --output-attribute '^(corpus|runs|seconds|tier_runs|unnamed_seeds)$' "set(${all_targets[*]})" > "$out.attributes" || return 1
  python3 -I -c '
import json, sys
for target, has in json.load(open(sys.argv[1])).items():
    encoded = "".join(chr(byte) if (48 <= byte <= 57 or 65 <= byte <= 90 or 97 <= byte <= 122) else f"_{byte:02x}" for byte in target.encode("utf-8"))
    place = sys.argv[2] + "/" + encoded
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
for key in "${keys[@]}"; do
  target="${key_target[$key]}"
  kind="${key_kind[$key]}"
  [ -z "${first[$key]}" ] || [ ! -f "${report[$target]:-}" ] || verdict "$target" "$kind" 1 "$(made "$key")" "$(dirname "${report[$target]}")"
done
if [ "${#more[@]}" -gt 0 ]; then
  symbolizer="$(find buck-out/v2/art/toolchains -path '*/__llvm__/tree/bin/llvm-symbolizer' 2> /dev/null | head -n 1)"
  for key in "${keys[@]}"; do
    target="${key_target[$key]}"
    kind="${key_kind[$key]}"
    asked="$(made "$key")"
    for seed in ${seeds[$key]}; do
      work="$(kept "$target" "$kind" "$seed").work"
      rm -rf "$work" "$work.seconds"
      [ -f "${report["${target}[script]"]:-}" ] && [ -f "${report["${target}__bin"]:-}" ] && [ -n "$symbolizer" ] || continue
      while [ "$(jobs -rp | wc -l)" -ge "$(nproc)" ]; do wait -n || true; done
      repeat "$target" "$kind" "$seed" "$asked" "$symbolizer" "$work" &
    done
  done
  wait
  for key in "${keys[@]}"; do
    target="${key_target[$key]}"
    kind="${key_kind[$key]}"
    asked="$(made "$key")"
    for seed in ${seeds[$key]}; do
      work="$(kept "$target" "$kind" "$seed").work"
      verdict "$target" "$kind" "$seed" "$asked" "$work"
      if [ "$kind" = long ] && [ -s "$work.seconds" ]; then
        printf '%s\t%s\n' "$target" "$(cat "$work.seconds")" >> "$out.long.seconds"
      fi
      rm -rf "$work" "$work.seconds"
    done
  done
fi
wanted=0 want_ord=0 want_long=0
for key in "${keys[@]}"; do
  kind="${key_kind[$key]}"
  for seed in ${first[$key]} ${seeds[$key]}; do
    wanted=$((wanted + 1))
    if [ "$kind" = long ]; then want_long=$((want_long + 1)); else want_ord=$((want_ord + 1)); fi
  done
done
ran="$(wc -l < "$out.verdicts")"
failed="$(awk -F'\t' '$3 != "pass" { n++ } END { print n + 0 }' "$out.verdicts")"
echo "fuzz: ${#all_targets[@]} targets, $wanted runs ($want_ord ordinary, $want_long long), $ran verdicts, $failed failed (-runs=$FUZZ_RUNS, long=$long_max)"
[ "${#tries[@]}" = 0 ] && [ "$want_long" = 0 ] || echo "fuzz: tries: $(for key in "${keys[@]}"; do printf '%s %s\n' "${key_kind[$key]}" "$(made "$key")"; done | sort -k1,1r -k2,2rn | uniq -c | awk '{ printf "%s%d %s with %d", (NR > 1 ? ", " : ""), $1, $2, $3 }'); $(wc -l < "$out.again") of the ordinary runs made all tries after all, since the fewer found nothing new; $(wc -l < "$out.quiet") of the long runs kept no new input"
if [ -n "${FUZZ_NAMES_ONLY:-}" ]; then
  for target in "${all_targets[@]}"; do
    [ "$(awk -F'\t' -v target="$target" '$1 == target && $3 == "pass"' "$out.verdicts" | wc -l)" = "${target_wanted[$target]}" ] ||
      echo "fuzz: $target failed"
  done
  [ "$ran" = "$wanted" ] && [ "$failed" = 0 ] || code=1
  exit "$code"
fi
echo "::group::every run: target, kind, seed, tries, verdict"
awk -F'\t' '{ print $1 " " $4 " seed " $2 " tries " $5 ": " $3 }' "$out.verdicts"
echo "::endgroup::"
for key in "${keys[@]}"; do
  target="${key_target[$key]}"
  kind="${key_kind[$key]}"
  asked="$(made "$key")"
  for seed in ${first[$key]} ${seeds[$key]}; do
    word="$(awk -F'\t' -v target="$target" -v kind="$kind" -v seed="$seed" '$1 == target && $4 == kind && $2 == seed { print $3; exit }' "$out.verdicts")"
    [ "$word" != pass ] || continue
    text="$(kept "$target" "$kind" "$seed")/report.txt"
    echo "fuzz: $target: $kind seed $seed tries $asked: ${word:-no verdict}"
    if [ -f "$text" ]; then show "$text"; else echo "  no report: not built, or its run left none"; fi
    reproduce "$target" "$kind" "$seed" "$asked"
  done
done
[ "$ran" = "$wanted" ] || code=1
[ "$failed" = 0 ] || code=1
exit "$code"
