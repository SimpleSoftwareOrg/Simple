#!/usr/bin/env bash
# .github/ci/needs-check.sh: checks that a push to main skips test and fuzz legs only when plan's tested.sh said so, and a merge group only when plan let
# it select and it reaches none, and that `ci green` then forgives exactly those skips (needs.sh), against fixed cases and the workflow file, whose
# steps it runs with made-up targets and jobs. The rules for the file itself stand in needs-check.jq. Asks nobody: gh and date are stand-ins. Needs
# bash, awk and jq.
set -Eeuo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
fail=0
work="$(mktemp -d)"
trap 'wait; rm -rf -- "$work"' EXIT
trap 'echo "needs-check: line $LINENO: a command failed" >&2' ERR
stub_() { printf '#!/bin/sh\n%s\n' "$2" > "$1"; chmod +x "$1"; } # stub_ FILE LINE: a program of one line
mkdir "$work/bin"
stub_ "$work/bin/gh" 'echo "gh is not to be asked: $*" >&2; exit 1'
stub_ "$work/bin/date" '[ "$*" = "-u +%Y%m%d" ] || { echo "date is not to be asked: $*" >&2; exit 1; }; echo 20261224'
export PATH="$work/bin:$PATH" GH_TOKEN=""
awk -f "$here/yaml.awk" "$here/../workflows/ci.yml" > "$work/ci.json"

# The parts that run side by side with the fixed cases. Each judges with judge_, and is right only when it reaches its last line.
rules_() { jq -n "$@" -f "$here/needs-check.jq" "$work/ci.json"; } # rules_ OPTION...
step_() { # step_ JOB ID: the script of this step
  jq -r -e --arg job "$1" --arg id "$2" '[.jobs[$job].steps[] | select(.id == $id) | .run | strings] | if length == 1 then .[0] else error("\($job): \(length) steps \($id)") end' "$work/ci.json"
}
run_() { # run_ FOLDER RUN SCRIPT NAME=VALUE...: SCRIPT as GitHub runs a step, in FOLDER, with RUN as its folder for files; says what it said when it fails
  local folder="$1" run="$2" script="$3"
  shift 3
  env -C "$folder" RUNNER_TEMP="$run" GITHUB_OUTPUT="$run/output" "$@" bash -euo pipefail -c "$script" > "$run/log" 2>&1 || {
    echo "needs-check: a step fails with $(tr '\n' ' ' <<< "$*" | cut -c 1-300)"
    cat "$run/log"
    return 1
  }
}
bad=0
judge_() { [ "$1" = right ] || { echo "needs-check: ${1:-a case without an answer}"; bad=1; }; } # judge_ ANSWER: anything but `right` is a fault
end_() { [ "$bad" = 0 ] || exit 1; echo "needs-check: $1: ok"; } # end_ WHAT

workflow_part() { rules_ -r --arg part workflow --rawfile image "$here/in-image.sh"; }

fuzz_() { # fuzz_ TARGETS EVENT SWITCH NEXT SELECTED NEAR: the step `plan` of fuzz-plan when Buck2 knows TARGETS; its matrix goes to $run/matrix
  local nightly=false
  run="$(mktemp -d "$work/fuzz.XXXXXX")"
  tr ' ' '\n' <<< "$1" > "$run/targets"
  stub_ "$run/buck2" "[ \"\$1\" != uquery ] || cat '$run/targets'"
  [ "$2" != schedule ] || nightly=true
  run_ "$root" "$run" "$fuzz_script" BUCK2="$run/buck2" EVENT="$2" SWITCH="$3" NEXT="$4" SELECTED="$5" NEAR="$6" NIGHTLY="$nightly" FUZZ_RUNS=15000 FUZZ_LONG_RUNS=2000
  sed -n 's/^matrix=//p' "$run/output" > "$run/matrix"
}
fuzz_judge_() { # fuzz_judge_ WHAT RULE OPTION...: RULE says whether $ran, the sorted items of the jobs $legs, are right
  local what="$1" rule="$2"
  shift 2
  judge_ "$(jq -s -r "$@" --arg what "$what" 'if length != 1 then "\($what): \(length) matrices" else .[0].include as $legs | ([$legs[].targets | splits(" +")] | sort) as $ran
    | if '"$rule"' then "right" else "\($what): \($legs | length) fuzz jobs in the places \([$legs[].place]) with \($ran | length) items, first \($ran[:4])" end end' "$run/matrix")"
}
turn_() { # turn_ EVENT SWITCH AT JOBS TARGETS SEEDS LONG: a run whose test jobs ended AT places after its first one
  local width from many selected=all
  width="$("$here/width.sh" "$1" "$2")"
  from="$(sed -n 's/^from=//p' <<< "$width")" many="$(sed -n 's/^many=//p' <<< "$width")"
  [ "$5" = "$names" ] || selected="$5"
  fuzz_ "$names" "$1" "$2" "$((from + $3))" "$selected" "$few"
  # shellcheck disable=SC2016 # jq
  fuzz_judge_ "$1 '$2' after place $((from + $3)), want $4 jobs with the seeds $6 and long $7@2000" '
    $ran == ([$chosen | split(" ")[] | "\(.)=\($seeds)", "\(.)=\($long)@2000+long"] | sort) and ($legs | length) == $jobs
    and [$legs | sort_by(-(.targets | split(" ") | length))[].place] == [range($jobs) | $from + ($at + .) % $many] # the best place for the job with the most targets
    ' --arg chosen "$5" --arg seeds "$6" --arg long "$7" --argjson jobs "$4" --argjson at "$3" --argjson from "$from" --argjson many "$many"
}
heavy_() { # heavy_ EVENT SWITCH MANY FEWER LONG: MANY of 300 heavy targets, few of them near the change; whether those far from it make fewer tries
  local selected=all chosen
  chosen="$(cut -d ' ' -f "1-$3" <<< "$names")"
  [ "$3" = 300 ] || selected="$chosen"
  fuzz_ "$names" "$1" "$2" "" "$selected" "$few"
  # shellcheck disable=SC2016 # jq
  fuzz_judge_ "$1 '$2', $3 of 300 heavy targets, want fewer tries: $4" '
    ($chosen | split(" ")) as $chosen | [$ran[] | split("=") | select(.[1] | endswith("+long") | not)] as $ordinary
    | [$ran[] | select(endswith("+long"))] == [$chosen[] | "\(.)=\($long)@2000+long"] and [$ordinary[][0]] == $chosen and all($ordinary[]; length == 2)
    and [$ordinary[] | select(.[1] | contains("@")) | .[0]] == (if $fewer then $chosen[6:] else [] end)
    ' --arg chosen "$chosen" --arg long "$5" --argjson fewer "$4"
}
shared_() { # shared_ EVENT SWITCH SLOW QUICK: everything, a slow and a quick target; the ordinary seeds of the one, and those of the other, which are its long ones
  local slow=simple//lib/drv/outstore:outstore_fuzz quick=simple//apps/club/face/night:night_join_fuzz
  fuzz_ "$slow $quick" "$1" "$2" "" all ""
  # shellcheck disable=SC2016 # jq
  fuzz_judge_ "$1 '$2', everything, want the slow target with $3" '$ran == ($want | split(" ") | sort)' \
    --arg want "$slow=$3 $slow=$4@2000+long $quick=$4 $quick=$4@2000+long"
}

turns() {
  #     event switch at jobs targets seeds long
  turn_ merge_group "" 10 8 "$names" 1 1
  turn_ push "" 14 8 "$names" 1 1
  turn_ pull_request "" 0 8 "$names" 1 1
  turn_ pull_request "" 23 8 "$names" 1 1
  turn_ pull_request "" 24 2 "$few" 1,2,3,4,5 1
  turn_ schedule "" 8 8 "$names" 20261224 20261224
  turn_ merge_group on 13 8 "$names" 1 1
  turn_ merge_group on 14 2 "$few" 1,2,3,4,5 1
  turn_ pull_request on 9 2 "$few" 1,2,3,4,5 1
  turn_ workflow_dispatch on 8 8 "$names" 1 1
  turn_ schedule on 8 8 "$names" 20261224 20261224
  [ "$bad" = 0 ] || exit 1
}
fuzz_part() {
  local fuzz_script names few run half
  fuzz_script="$(step_ fuzz-plan plan)"
  names="$(for ((number = 0; number < 300; number++)); do echo "simple//made/up$number:up_fuzz"; done | LC_ALL=C sort | paste -sd ' ')"
  few="$(cut -d ' ' -f 1-6 <<< "$names")"
  turns > "$work/turns.said" 2>&1 & # one half of the runs beside the other
  half="$!"
  trap wait EXIT
  # A heavy selection: the targets far from the change make fewer tries, only where the switch is on; and with it on, never in a run of everything.
  heavy_ merge_group on 299 true 1
  heavy_ pull_request on 299 true 1
  heavy_ pull_request "" 299 false 1
  heavy_ merge_group on 300 false 1
  heavy_ push on 300 false 1
  heavy_ schedule on 300 false 20261224
  # Everything in the queue: a slow target shares its ordinary tries among up to 3 seeds (>=5000 each), a quick one does not; long stays one seed of 2000.
  shared_ merge_group on 1,2,3@5000 1
  shared_ merge_group "" 1 1
  shared_ push on 1 1
  shared_ workflow_dispatch on 1 1
  shared_ schedule on 20261224 20261224
  wait "$half" || { bad=1; cat "$work/turns.said"; }
  end_ "every chosen fuzz target runs once with its seeds, each job in the next place, and only what is far from a heavy change makes fewer tries"
}

values='([split("\n")[] | select(. != "") | split("=") | {key: .[0], value: (.[1:] | join("="))}] | from_entries)' # the lines NAME=VALUE that a step left
width_() { # width_ EVENT SWITCH FROM MANY LENT: a run of EVENT keeps to the MANY places from FROM on, and to LENT, and never needs more
  local run="$work/width $1 $2"
  mkdir "$run"
  run_ "$root" "$run" "$width_script" EVENT="$1" SWITCH="$2" FIXED=""
  own["$1 $2"]="$3 $4"
  # shellcheck disable=SC2016 # jq
  judge_ "$(jq -R -s -r --arg run "$1 runs (switch '$2')" --arg lent "$5" --argjson from "$3" --argjson many "$4" "$values"' as $width
    | def number($name): $width[$name] | tonumber;
      def most($name): $width[$name] | split("/")[1] | tonumber;
      def gcd($a; $b): if $b == 0 then $a else gcd($b; $a % $b) end;
      ($width.shards | if contains("/") then most("shards") else split(",") | map(tonumber) | add end) as $shards
    | ($shards + number("smokes")) as $full | (most("tests") + most("fuzz")) as $chosen | ([number("step"), number("many") - number("step")] | min / number("many")) as $spread
    | [if number("from") == $from and number("many") == $many then empty else "\($run) must keep to their own places" end,
       if $width.lent == $lent then empty else "\($run) take places of others by \($width.lent), not \($lent):"
         + " a pull request those of the queue while 20 stay free, the queue those of pull requests while 8 do" end,
       if $full <= $many and $chosen <= $many then empty else "\($run) have up to \($full) jobs, of a selection up to \($chosen): more than their \($many) places, so one would wait for itself" end,
       if gcd(number("step"); number("many")) == 1 and $spread > 0.3 and $spread < 0.45 then empty else "the step \($width.step) does not spread the \($many) places of \($run)" end]
    | if . == [] then "right" else join("; ") end' "$run/output")"
}
tests_() { # tests_ EVENT SWITCH NUMBER JOBS: the step `plan` of the run NUMBER when plan.sh makes JOBS test jobs: their places, the next one, and what the jobs unpack
  local run from many name value packed shard packages unpacked=0 some="" fuzz=none
  local -A width=()
  run="$(mktemp -d "$work/tests.XXXXXX")"
  mkdir -p "$run/.github/ci" "$run/select"
  ln -s "$here/places.sh" "$here/pack.sh" "$run/.github/ci/" # without a token: the order of places
  jq -n -c --argjson jobs "$4" '{include: [range($jobs) | {mode: "san", shard: (. + 1), packages: "simple//a:\(.)"}]}' > "$run/planned"
  stub_ "$run/.github/ci/plan.sh" "cat '$run/planned'"
  : > "$run/select/san"
  if [ "$4" = 0 ]; then echo none > "$run/select/scope"; : > "$run/select/release"; else echo some > "$run/select/scope"; echo a > "$run/select/release"; some=1 fuzz=simple//a:a_fuzz; fi
  while IFS='=' read -r name value; do width["$name"]="$value"; done < "$work/width $1 $2/output"
  run_ "$run" "$run" "$tests_script" GITHUB_RUN_NUMBER="$3" GITHUB_REF=refs/heads/x EVENT="$1" PR="" FUZZ="$fuzz" \
    SHARDS="${width[shards]}" TESTS="${width[tests]}" FROM="${width[from]}" MANY="${width[many]}" STEP="${width[step]}" LENT="${width[lent]}"
  read -r from many <<< "${own["$1 $2"]}"
  # shellcheck disable=SC2016 # jq
  judge_ "$(jq -R -s -r --arg run "$1 run $3" --arg some "$some" --argjson jobs "$4" --argjson first "$(($3 * width[step]))" --argjson from "$from" --argjson many "$many" "$values"' as $out
    | [$out.matrix | fromjson | .include[].place] as $taken | [range($jobs + 1) | $from + ($first + .) % $many] as $places
    | if [$taken, $out.next, $out.test, $out.unreached] == [$places[:-1], "\($places[-1])", if $some == "" then "false", "test fuzz" else "true", "" end] then "right"
      else "\($run): \($jobs) test jobs take places \($taken), the fuzz jobs go on at \($out.next), test is \($out.test), unreached is \($out.unreached)" end' "$run/output")"
  packed="$(jq -R -r 'select(startswith("matrix=")) | .[7:] | fromjson | .include[] | "\(.shard) \(.packages)"' "$run/output")"
  while read -r shard packages; do # what a test job is given must be what pack.sh unpacks there
    [ -n "$shard" ] || continue
    unpacked=$((unpacked + 1))
    [ "$("$here/pack.sh" -d <<< "$packages" && echo .)" = "simple//a:$((shard - 1))"$'\n.' ] || judge_ "$1 run $3: the list of test job $shard is not handed on by pack.sh"
  done <<< "$packed"
  [ "$unpacked" = "$4" ] || judge_ "$1 run $3: $unpacked of $4 test jobs have a list"
}
places_part() {
  local width_script tests_script
  local -A own=()
  width_script="$(step_ plan width)" tests_script="$(step_ plan plan)"
  #      event switch from many lent
  width_ merge_group "" 0 27 ""
  width_ push "" 0 27 ""
  width_ pull_request "" 27 36 ""
  width_ schedule "" 27 36 ""
  width_ workflow_dispatch "" 27 36 ""
  width_ merge_group on 0 41 41/22/8
  width_ push on 0 41 41/22/8
  width_ pull_request on 41 22 0/41/20
  width_ schedule on 41 22 ""
  width_ workflow_dispatch on 41 22 ""
  #      event switch number jobs
  tests_ pull_request "" 100 8
  tests_ pull_request "" 101 8
  tests_ workflow_dispatch "" 102 8
  tests_ pull_request "" 103 0
  tests_ schedule "" 104 3
  tests_ merge_group "" 105 10
  tests_ push "" 106 10
  tests_ merge_group on 107 16
  tests_ merge_group on 108 0
  tests_ pull_request on 109 10
  tests_ workflow_dispatch on 110 8
  end_ "the queue has places for itself and lends only to pull requests, no run has more jobs than its event has places, and a run's jobs take one place each"
}

verdict_part() { # what ci green's own step says in a merge group, when GitHub gives these results; a job it asks for and does not need has none
  local script run job result given code said want event tried=0
  run="$(mktemp -d "$work/verdict.XXXXXX")"
  script="$(jq -r -e '[.jobs["ci-green"].steps[].run | strings | select(contains(".github/ci/green.sh"))]
    | if length == 1 then .[0] else error("ci green has \(length) verdict steps") end' "$work/ci.json")"
  jq --raw-output0 '.jobs["ci-green"] | .needs as $needs | ([.steps[] | select(.run // "" | contains(".github/ci/green.sh"))][0].env
      | if . == null then error("the verdict step has no env") else .RESULTS // "" end) as $asked
    | (["", "success"], ($needs[] as $job | ("failure", "cancelled", "skipped") | [$job, .])) as [$job, $result]
    | $job, $result, ($asked | gsub("\\$\\{\\{ needs\\.(?<name>[a-z-]+)\\.result \\}\\}";
        .name as $name | if any($needs[]; . == $name) then if $name == $job then $result else "success" end else "" end))
    ' "$work/ci.json" > "$run/results"
  while IFS= read -r -d '' job && IFS= read -r -d '' result && IFS= read -r -d '' given; do
    tried=$((tried + 1)) code=0 event=merge_group
    case "$job" in facts | mutants) event=schedule ;; esac # a merge group has no facts to judge and no list of changes to make
    said="$(env -C "$root" RUNNER_TEMP="$run" EVENT="$event" TESTED="" UNREACHED="" WAY="" WORDS="" GITHUB_STEP_SUMMARY="$run/summary" RESULTS="$given" \
      bash -euo pipefail -c "$script" 2> "$run/log")" || code=$?
    case "$result" in
      success) want="0 ci green: every required job succeeded" ;;
      failure) want="1 ci green: a required job did not succeed: failed: $job" ;;
      *) want="1 ci green: a required job did not succeed: none failed; $result: $job" ;;
    esac
    [ "$code ${said##*$'\n'}" = "$want" ] || { judge_ "the verdict step ends with $code and '${said##*$'\n'}' although ${job:-every job} ended with $result"; cat "$run/log"; }
  done < "$run/results"
  [ "$tried" = "$(jq '.jobs["ci-green"].needs | length * 3 + 1' "$work/ci.json")" ] || judge_ "the verdict step was tried only $tried times"
  end_ "the verdict step sees the result of every job it needs, and nothing long"
}

cancels_() { # cancels_ EXIT SCRIPT: what the last step of a stop job does when gh ends with EXIT: its exit code, whether it warned, and what it asked gh for
  local run said code=0 warned=silent
  run="$(mktemp -d "$work/cancels.XXXXXX")"
  stub_ "$run/gh" "echo \"gh \$*\" >> '$run/asked'; exit $1"
  echo -n > "$run/asked"
  said="$(env PATH="$run:$PATH" GITHUB_REPOSITORY=o/r GITHUB_RUN_ID=7 GITHUB_JOB=stop-x bash --noprofile --norc -euo pipefail -c "$2" 2> "$run/log")" || code=$?
  [[ "$said" != *::warning::* ]] || warned=warned
  echo "exit $code, $warned, $(cat "$run/asked")"
}
stops_part() { # in a merge group a red job stops the others: by a job of its own for each job that ci green needs
  local text texts tried=()
  rules_ --raw-output0 --arg part texts --arg image "" > "$work/texts"
  mapfile -d '' -t texts < "$work/texts"
  for text in "${texts[@]}"; do tried+=("$text" "$(cancels_ 0 "$text")" "$(cancels_ 1 "$text")"); done
  jq -n -r --arg part stops --arg image "" -f "$here/needs-check.jq" "$work/ci.json" --args "${tried[@]}"
}

parts=(workflow fuzz places verdict stops) pids=() # in the order in which they are shown
workflow_part > "$work/workflow.said" 2>&1 & pids+=("$!")
fuzz_part > "$work/fuzz.said" 2>&1 & pids+=("$!")
places_part > "$work/places.said" 2>&1 & pids+=("$!")
verdict_part > "$work/verdict.said" 2>&1 & pids+=("$!")
stops_part > "$work/stops.said" 2>&1 & pids+=("$!")

all="$(jq -c -n '[("plan", "test", "checks", "checks-debt", "checks-git", "checks-tools", "fuzz-plan", "fuzz", "release", "release-twin", "reproducible", "facts", "mutants") | {(.): {result: "skipped"}}]
  | add | .plan.result = "success"')"
case_() { # case_ NAME EVENT TESTED NEEDS WANT [UNREACHED [WAY]]: WANT is the sorted keys needs.sh must keep
  local got
  got="$("$here/needs.sh" "$2" "$3" "$4" "${6:-}" "${7:-}" | jq -r 'keys | join(" ")')" || got="an error, $got"
  if [ "$got" = "$5" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: kept '$got', want '$5'"; fail=$((fail + 1)); fi
}
case_ "tested push forgives skipped test and fuzz legs and clubd, never checks" push true "$all" "checks checks-debt checks-git checks-tools plan"
case_ "untested push requires every leg" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "pull request forgives clubd only" pull_request false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "pull request never forgives legs, even if told tested" pull_request true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test"
case_ "pull request that reaches no test or smoke" pull_request false "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz"
case_ "pull request that reaches no smoke" pull_request false "$all" "checks checks-debt checks-git checks-tools plan test" "fuzz"
case_ "pull request that reaches no test" pull_request false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan" "test "
case_ "pull request never forgives checks or plan" pull_request false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "checks checks-debt checks-git checks-tools plan"
case_ "an unreached leg that failed still fails" pull_request false '{"test":{"result":"failure"},"fuzz":{"result":"cancelled"}}' "fuzz test" "test fuzz"
case_ "merge group forgives no unreached leg" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz"
case_ "merge group of everything forgives no unreached leg" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz" everything
case_ "quick check is no way for a merge group" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz" quick
case_ "selecting merge group that reaches no test or smoke forgives them, never clubd or a check" merge_group false "$all" "checks checks-debt checks-git checks-tools plan release release-twin reproducible" "test fuzz" selected
case_ "selecting merge group that reaches no smoke" merge_group false "$all" "checks checks-debt checks-git checks-tools plan release release-twin reproducible test" "fuzz" selected
case_ "selecting merge group that reaches no test" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible" "test " selected
case_ "selecting merge group that reaches both requires both" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "" selected
case_ "an unreached leg of a selecting merge group that failed still fails" merge_group false '{"test":{"result":"failure"},"fuzz":{"result":"cancelled"}}' "fuzz test" "test fuzz" selected
case_ "quick check of a pull request forgives legs, never a check" pull_request false "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz" quick
case_ "ready pull request that leaves all to the queue forgives checks and legs, never plan" pull_request false "$all" "plan" "test fuzz" queue
case_ "ready pull request that leaves all to the queue, but plan names no leg" pull_request false "$all" "fuzz fuzz-plan plan test" "" queue
case_ "a check that ran before the queue and failed still fails" pull_request false '{"checks":{"result":"failure"},"checks-git":{"result":"cancelled"},"checks-tools":{"result":"skipped"}}' "checks checks-git" "test fuzz" queue
case_ "draft whose checks were skipped" pull_request false "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz" selected
case_ "leaving all to the queue is no way for a merge group" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test" "test fuzz" queue
case_ "leaving all to the queue is no way for a push" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz" queue
case_ "leaving all to the queue is no way for a tested push" push true "$all" "checks checks-debt checks-git checks-tools plan" "test fuzz" queue
case_ "selected is no way for a push" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz" selected
case_ "push forgives no unreached leg" push false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan test" "test fuzz"
case_ "merge group requires everything" merge_group false "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test"
case_ "merge group requires everything, even if told tested" merge_group true "$all" "checks checks-debt checks-git checks-tools fuzz fuzz-plan plan release release-twin reproducible test"
case_ "manual run never forgives legs, facts or mutants, even if told tested" workflow_dispatch true "$all" "checks checks-debt checks-git checks-tools facts fuzz fuzz-plan mutants plan test"
case_ "the nightly never forgives legs, facts or mutants" schedule false "$all" "checks checks-debt checks-git checks-tools facts fuzz fuzz-plan mutants plan test"
case_ "facts that failed are red in a merge group too" merge_group false '{"facts":{"result":"failure"}}' "facts"
case_ "tested never forgives a failure" push true '{"plan":{"result":"success"},"test":{"result":"failure"},"checks":{"result":"cancelled"}}' "checks plan test"
but_() { jq -c --argjson jobs "$1" 'map_values({result: "success"}) + ($jobs | map_values({result: .}))' <<< "$all"; } # but_ JOBS: all jobs succeeded but these
green_() { # green_ NEEDS: the exit code of green.sh and its last line
  local said code=0
  said="$("$here/green.sh" "$here/no-reports" /dev/null "$1")" || code=$?
  echo "$code ${said##*$'\n'}"
}
verdict_() { # verdict_ NAME WANT JOBS [UNREACHED WAY]: what ci green says in a merge group whose jobs all succeeded but those in JOBS
  local needs got
  needs="$(but_ "$3")"
  needs="$("$here/needs.sh" merge_group false "$needs" "${4:-}" "${5:-}")" || needs="needs.sh failed"
  got="$(green_ "$needs")"
  case "$got" in "0 ci green: every required job succeeded") got=green ;; "1 ci green: a required job did not succeed: "*) got=red ;; esac
  if [ "$got" = "$2" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: $got, want $2"; fail=$((fail + 1)); fi
}
verdict_ "merge group whose jobs all succeeded is green" green '{}'
verdict_ "merge group with a cancelled test matrix is red" red '{"test":"cancelled"}'
verdict_ "merge group with a cancelled fuzz matrix is red" red '{"fuzz":"cancelled"}'
verdict_ "merge group with a test matrix skipped by cancellation is red" red '{"test":"skipped"}'
verdict_ "merge group with a fuzz matrix skipped by cancellation is red" red '{"fuzz":"skipped"}'
verdict_ "selecting merge group that reaches nothing is green" green '{"test":"skipped","fuzz-plan":"skipped","fuzz":"skipped"}' "test fuzz" selected
verdict_ "selecting merge group that reaches something but ran nothing is red" red '{"test":"skipped","fuzz-plan":"skipped","fuzz":"skipped"}' "" selected
verdict_ "selecting merge group that reaches nothing, without a release build, is red" red '{"test":"skipped","fuzz-plan":"skipped","fuzz":"skipped","release":"skipped"}' "test fuzz" selected
for job in checks checks-debt checks-git checks-tools; do
  for end in skipped cancelled failure; do
    for way in everything selected quick queue; do verdict_ "merge group ($way) whose job $job ended as $end is red" red "{\"$job\":\"$end\"}" "test fuzz" "$way"; done
  done
done
verdict_ "merge group with a failed and a cancelled matrix is red" red '{"fuzz":"failure","test":"cancelled"}'
said_() { # said_ NAME JOBS WANT: the last line of ci green in a merge group whose jobs all succeeded but those in JOBS
  local got
  got="$(green_ "$(but_ "$2")")"
  if [ "$got" = "1 ci green: a required job did not succeed: $3" ]; then echo "needs-check: $1: ok"; else echo "needs-check: $1: '$got'"; fail=$((fail + 1)); fi
}
said_ "the verdict names the red job, apart from those it stopped" '{"test":"cancelled","checks-debt":"failure","fuzz":"cancelled","reproducible":"skipped"}' \
  "failed: checks-debt; cancelled: test fuzz; skipped: reproducible"
said_ "the verdict of a group that somebody cancelled names no red job" '{"test":"cancelled"}' "none failed; cancelled: test"

for at in "${!parts[@]}"; do
  code=0
  wait "${pids[at]}" || code=$?
  said="$(cat "$work/${parts[at]}.said")"
  echo "$said"
  [ "$code" = 0 ] && [[ "$said" == *": ok" ]] || { echo "needs-check: the part ${parts[at]} is red (exit $code)"; fail=$((fail + 1)); }
done
ended_() { [ "$1" = 0 ] || { echo "needs-check: RED: $1 of the cases and parts above failed"; return 1; }; } # the last line, so that it says how it ends
if said="$(ended_ 2)" || [ "$said" != "needs-check: RED: 2 of the cases and parts above failed" ] || ! said="$(ended_ 0)" || [ -n "$said" ]; then
  echo "needs-check: the last line does not say that the check is red"; fail=$((fail + 1))
fi
ended_ "$fail" || exit 1
