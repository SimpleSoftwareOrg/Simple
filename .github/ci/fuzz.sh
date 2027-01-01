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
# rewritten (-seed=1 to -seed=S -len_control=0). Long tries come from TARGET=SEEDS@TRIES+long (defaulting to 2000, capped at 2000 here, so
# in-image.sh stays unchanged). A target with TRIES (fuzz-tries.sh, fuzz-split.sh) makes only so many, by its script, also for seed 1: its
# action does not run, so OUT.actions has no seconds of it, and the table of seconds learns none. A long run is judged like an ordinary one;
# a long run that returns fail rc=0 stays red and is never retried at full $FUZZ_RUNS.
# Every action runs here (.github/ci/local.buckconfig: no build cache). Run inside the worker image (in-image.sh). Writes OUT.verdicts
# ("TARGET<TAB>SEED<TAB>pass|fail ...<TAB>KIND<TAB>TRIES"), OUT.actions (the action-end events, for the ordinary seconds of each target),
# and OUT.long.seconds (the wall seconds measured for each long run via repeat), copies each failed run's report and reproducer under OUT.d/,
# and exits 1 when the build or a run failed. With FUZZ_NAMES_ONLY=1 (the nightly, whose seed nobody has tried before) the log says of a red
# target only "TARGET failed", without kind, seed, tries, report and command.
set -uo pipefail
out="$1"
shift
long_runs=2000
mkdir -p "$out.d"
: > "$out.verdicts"
: > "$out.again"
: > "$out.long.seconds"
: > "$out.passed"
passed_sh="$(dirname "${BASH_SOURCE[0]}")/fuzz-passed.sh"
key_mode="" have_list=""
if [ -z "${FUZZ_NAMES_ONLY:-}" ] && [ -n "${FUZZ_PASSED:-}" ]; then
  key_mode=1
  if "$passed_sh" ok "$FUZZ_PASSED" 2> /dev/null; then have_list=1; fi
fi
fuzz_sh="${BASH_SOURCE[0]}"
image_id=""
if [ -n "${FUZZ_IMAGE_ID+set}" ]; then image_id="$FUZZ_IMAGE_ID"
elif [ -f .github/ci/worker-image/image.id ]; then image_id="$(tr -d '[:space:]' < .github/ci/worker-image/image.id 2> /dev/null || true)"; fi
seccomp=".github/ci/fuzz-seccomp.json"
code=0
declare -A key_target=() key_kind=() seeds=() first=() tries=() seen_target=() target_wanted=() seen_built=() seen_more=() run_key=() skipped=()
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
    [ "$kind" != long ] || max_tries="$long_runs"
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
    tries[$key]="$long_runs"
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
  echo "reproduce, from Simple's root inside the worker image, whose container needs --security-opt seccomp=.github/ci/fuzz-seccomp.json: FUZZ_RUNS=$FUZZ_RUNS .github/ci/fuzz.sh \"\$(mktemp -d)/out\" $1=$3@$4+$2"
}
kept_name() { # collision-free encoding, as in gate-record: keep [A-Za-z0-9], encode every other byte as _xx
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
verdict() { # verdict TARGET KIND SEED TRIES DIR: notes what the run left in DIR
  local target="$1" kind="$2" seed="$3" asked="$4" dir="$5" word keep budget ran
  word="$(cat "$dir/verdict" 2> /dev/null || echo "fail no verdict")"
  word="${word%%$'\n'*}"
  word="${word//$'\r'/}"
  word="${word//$'\t'/ }"
  if [ "$word" = pass ]; then
    budget="$(sed -n 's/.*"budget":\([0-9][0-9]*\).*/\1/p' "$dir/stats.json" 2> /dev/null)"
    ran="$(sed -n 's/.*"runs_done":\([0-9][0-9]*\).*/\1/p' "$dir/stats.json" 2> /dev/null)"
    [[ "$budget" =~ ^[0-9]+$ ]] || budget=""
    [[ "$ran" =~ ^[0-9]+$ ]] || ran=""
    [ -n "$budget" ] && [ -n "$ran" ] && [ "$ran" -ge "$budget" ] && [ "$budget" -ge "$asked" ] ||
      word="fail short of its runs: ${ran:-?} of ${budget:-?}"
  elif [ "$kind" = long ] && [ "$word" = "fail rc=0" ] && [ ! -s "$dir/crash" ] &&
    grep -q '^corpus: the budget added no unit to it;' "$dir/report.txt" 2> /dev/null; then
    word="fail rc=0 (no new input kept)"
  fi
  printf '%s\t%s\t%s\t%s\t%s\n' "$target" "$seed" "$word" "$kind" "$asked" >> "$out.verdicts"
  if [ "$word" = pass ] && [ -n "$key_mode" ] && [ -n "${run_key["$target|$kind|$seed"]:-}" ]; then # the tries are part of the key
    printf 'new\t%s\t%s\t%s\n' "${run_key["$target|$kind|$seed"]}" "$target" "${GITHUB_RUN_ID:-0}" >> "$out.passed"
  fi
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
    # A long run never retries with $most (that would multiply cost); it stays red.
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
  attribute_lines "$out.attributes" > "$out.attributes.lines" || return 1
  local target name value place="" tab=$'\t'
  while IFS="$tab" read -r target name value; do
    case "$name" in
      target) place="$out.d/given/$(kept_name "$target")"; : > "$place"; : > "$place.unnamed" ;;
      word) printf '%s\0' "$value" >> "$place" ;;
      unnamed) [ ! -s "$place.unnamed" ] || echo >> "$place.unnamed"; printf '%s' "$value" >> "$place.unnamed" ;;
    esac
  done < "$out.attributes.lines"
  for target in "${all_targets[@]}"; do
    [ -s "$out.d/given/$(kept_name "$target")" ] || { echo "fuzz: $target: Buck2 gave no attributes" >&2; return 1; }
  done
}
attribute_lines() { # attribute_lines JSON: TARGET, then `target`, `word` or `unnamed`, and a value, in the order that arguments() writes; the worker image has no jq
  LC_ALL=C awk '
    function stop(why) { print "fuzz: the attributes of the targets: " why > "/dev/stderr"; bad = 1; exit 1 }
    function next_is(wanted) { if (token[++at] != wanted) stop("\"" token[at] "\" in place of " wanted) }
    function text(    value) { value = token[++at]; if (value !~ /^"[^"\\\t]*"$/) stop(value " is no plain text"); return substr(value, 2, length(value) - 2) }
    function number() { if (token[++at] !~ /^[0-9]+$/) stop(token[at] " is no number"); return token[at] }
    function list(name,    size) {
      next_is("[")
      if (token[at + 1] == "]") { at++; return 0 }
      do held[name, ++size] = text(); while (token[++at] == ",")
      if (token[at] != "]") stop("a list that does not end")
      return size
    }
    function a_target(    target, name, seen, size, count, index_of, path) {
      target = text(); next_is(":"); next_is("{")
      do { name = text(); next_is(":"); seen[name] = 1
        if (name == "corpus" || name == "unnamed_seeds") size[name] = list(name); else held[name] = number()
      } while (token[++at] == ",")
      if (token[at] != "}") stop("a target that does not end")
      for (name in wanted) if (!(name in seen)) stop(target " has no " name)
      print target "\ttarget\t"
      print target "\tword\t" held["runs"]; print target "\tword\t" held["tier_runs"]; print target "\tword\t" held["seconds"]
      for (count = 1; count <= size["corpus"]; count++) {
        path = held["corpus", count]; index_of = index(path, "//")
        if (!index_of) stop(path " is no label")
        print target "\tword\t" substr(path, index_of + 2)
      }
      for (count = 1; count <= size["unnamed_seeds"]; count++) print target "\tunnamed\t" held["unnamed_seeds", count]
    }
    BEGIN { split("runs tier_runs seconds corpus unnamed_seeds", names, " "); for (at in names) wanted[names[at]] = 1; at = 0 }
    { rest = $0
      while (match(rest, /^[ \t\r]*("([^"\\]|\\.)*"|[^ \t\r"]|$)/) && rest != "") {
        part = substr(rest, 1, RLENGTH); gsub(/^[ \t\r]+/, "", part); rest = substr(rest, RLENGTH + 1)
        if (part ~ /^[0-9]$/ && match(rest, /^[0-9]+/)) { part = part substr(rest, 1, RLENGTH); rest = substr(rest, RLENGTH + 1) }
        if (part != "") token[++tokens] = part
      }
      if (rest != "") stop("cannot read " rest)
    }
    END { if (bad) exit 1
      at = 0; next_is("{")
      if (token[at + 1] == "}") at++; else { do a_target(); while (token[++at] == ","); if (token[at] != "}") stop("no end") }
      if (at != tokens) stop("more after the end") }' "$1"
}
declare -A report=()
symbolizer=""
passed_re='^passed before \(run [1-9][0-9]*\)$'
gate/tools/buck2 kill > /dev/null 2>&1 || true
if [ -n "$key_mode" ]; then
  prep=()
  for target in "${all_targets[@]}"; do prep+=("${target}[needed]" "${target}__bin" "${target}[script]"); done
  "$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --show-full-output "${prep[@]}" > "$out.prep" || code=1
  arguments || code=1
  while read -r target path; do report[$target]="$path"; done < "$out.prep"
  symbolizer="$(find buck-out/v2/art/toolchains -path '*/__llvm__/tree/bin/llvm-symbolizer' 2> /dev/null | head -n 1)"
  for key in "${keys[@]}"; do
    target="${key_target[$key]}"
    kind="${key_kind[$key]}"
    asked="$(made "$key")"
    given="$out.d/given/$(kept_name "$target")"
    for seed in ${first[$key]} ${seeds[$key]}; do
      key_hex=""
      if [ -f "${report["${target}[needed]"]:-}" ]; then
        key_hex="$("$passed_sh" key "${report["${target}__bin"]:-}" "${report["$target[script]"]:-}" "$given" "$given.unnamed" \
          "$symbolizer" "$image_id" "$kind" "$seed" "$asked" "$seccomp" "$fuzz_sh" 2> /dev/null || true)"
      fi
      run_key["$key|$seed"]="$key_hex"
      if [ -n "$have_list" ] && [ -n "$key_hex" ]; then
        passed_run="$("$passed_sh" lookup "$FUZZ_PASSED" "$key_hex" 2> /dev/null || true)"
        if [ -n "$passed_run" ]; then
          skipped["$key|$seed"]="$passed_run"
          printf '%s\t%s\tpassed before (run %s)\t%s\t%s\n' "$target" "$seed" "$passed_run" "$kind" "$asked" >> "$out.verdicts"
          printf 'used\t%s\t%s\t%s\n' "$key_hex" "$target" "$passed_run" >> "$out.passed"
        fi
      fi
    done
  done
  run_built=()
  for target in "${built[@]}"; do
    [ -z "${first["$target|ordinary"]:-}" ] || [ -n "${skipped["$target|ordinary|1"]:-}" ] || run_built+=("$target")
  done
  if [ "${#run_built[@]}" -gt 0 ]; then
    "$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --show-full-output "${run_built[@]}" > "$out.listing" || code=1
    gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' > "$out.actions" || true
    while read -r target path; do report[$target]="$path"; done < "$out.listing"
  else
    : > "$out.listing"; : > "$out.actions"
  fi
else
  "$(dirname "${BASH_SOURCE[0]}")/downloads.sh" build "${flags[@]}" --show-full-output "${built[@]}" "${more[@]}" > "$out.listing" || code=1
  gate/tools/buck2 log show 2> /dev/null | grep '"SpanEnd".*"ActionExecution"' > "$out.actions" || true
  [ "${#more[@]}" = 0 ] || arguments || code=1
  while read -r target path; do report[$target]="$path"; done < "$out.listing"
fi
gate/tools/buck2 kill > /dev/null 2>&1 || true
for key in "${keys[@]}"; do
  target="${key_target[$key]}"
  kind="${key_kind[$key]}"
  [ -z "${first[$key]}" ] || [ -n "${skipped["$key|1"]:-}" ] || [ ! -f "${report[$target]:-}" ] || verdict "$target" "$kind" 1 "$(made "$key")" "$(dirname "${report[$target]}")"
done
if [ "${#more[@]}" -gt 0 ] || [ -n "$key_mode" ]; then
  [ -n "$symbolizer" ] || symbolizer="$(find buck-out/v2/art/toolchains -path '*/__llvm__/tree/bin/llvm-symbolizer' 2> /dev/null | head -n 1)"
  for key in "${keys[@]}"; do
    target="${key_target[$key]}"
    kind="${key_kind[$key]}"
    asked="$(made "$key")"
    for seed in ${seeds[$key]}; do
      [ -z "${skipped["$key|$seed"]:-}" ] || continue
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
      [ -z "${skipped["$key|$seed"]:-}" ] || continue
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
passed_before="$(awk -F'\t' '$3 ~ /^passed before \(run [1-9][0-9]*\)$/ { n++ } END { print n + 0 }' "$out.verdicts")"
failed="$(awk -F'\t' '$3 != "pass" && $3 !~ /^passed before \(run [1-9][0-9]*\)$/ { n++ } END { print n + 0 }' "$out.verdicts")"
reused_note=""
[ "$passed_before" -eq 0 ] || reused_note="$passed_before passed before, "
echo "fuzz: ${#all_targets[@]} targets, $wanted runs ($want_ord ordinary, $want_long long), $ran verdicts, ${reused_note}$failed failed (-runs=$FUZZ_RUNS, long=$long_runs)"
[ "${#tries[@]}" = 0 ] && [ "$want_long" = 0 ] || echo "fuzz: tries: $(for key in "${keys[@]}"; do printf '%s %s\n' "${key_kind[$key]}" "$(made "$key")"; done | sort -k1,1r -k2,2rn | uniq -c | awk '{ printf "%s%d %s with %d", (NR > 1 ? ", " : ""), $1, $2, $3 }'); $(wc -l < "$out.again") of the ordinary runs made all tries after all, since the fewer found nothing new"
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
    [ "$word" != pass ] && [[ ! "$word" =~ $passed_re ]] || continue
    text="$(kept "$target" "$kind" "$seed")/report.txt"
    echo "fuzz: $target: $kind seed $seed tries $asked: ${word:-no verdict}"
    if [ -f "$text" ]; then show "$text"; else echo "  no report: not built, or its run left none"; fi
    reproduce "$target" "$kind" "$seed" "$asked"
  done
done
[ "$ran" = "$wanted" ] || code=1
[ "$failed" = 0 ] || code=1
exit "$code"
