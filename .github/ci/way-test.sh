#!/usr/bin/env bash
# .github/ci/way-test.sh: what a run tests with the switch CI_QUEUE_SELECTS on and off (way.sh), for each event, with a stand-in gh in throwaway
# repositories; what the steps of ci.yml make of it, with a stand-in select.sh that answers well, not at all or with nonsense, and whether `ci green`
# then forgives the jobs that are left out, and those alone; which pull requests leave the checks jobs to the queue, by the condition of ci.yml, and that
# each kind of run is green with the jobs it leaves out and red without any other; when a push to main may call itself tested (tested.sh, chain.sh, promote.sh);
# which jobs of ci.yml run for each event, by their conditions read as GitHub reads them (way-test.jq); and which files the job club-app signs.
# The groups of cases run side by side, each in its own folder, and print in the order of the list `groups`. A group that stops early is red, and so is
# another number of cases than `cases`: whoever adds a case raises it. Needs bash, git, jq and awk. Run by the `checks` job.
set -euo pipefail
shopt -s inherit_errexit nullglob dotglob
export LC_ALL=C
cases=1016
ci="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
for tool in git jq awk sha256sum; do command -v "$tool" > /dev/null || { echo "way-test: no $tool here"; exit 1; }; done
work="$(mktemp -d)"
trap 'rm -rf "${work:?}"' EXIT
trap 'exit 1' INT TERM
count=0 bad=0

same() { # same NAME WANT HAVE
  count=$((count + 1))
  [ "$2" = "$3" ] || { bad=$((bad + 1)); echo "way-test: $1: '$3', wanted '$2'"; }
}
stop() { echo "$1" >&2; exit 1; }
# Runs a command with the stand-ins and nothing else of this shell's environment. Git reaches no other machine.
clean() { env -i PATH="$work/bin:$PATH" HOME="$work" TMPDIR="$own" GIT_ALLOW_PROTOCOL=file ANSWERS="$own/answers" GITHUB_REPOSITORY=o/r "$@"; }
git_in() { local folder="$1"; shift; clean git -C "$folder" -c user.name=t -c user.email=t@localhost "$@"; }
answer() { # answer NAME TEXT: what the stand-in gh says
  local file="$own/answers/$1"
  [ -d "${file%/*}" ] || mkdir -p "${file%/*}"
  printf '%s' "$2" > "$file"
}

own="$work"
mkdir "$work/bin" "$work/steps"
# A stand-in gh: its answers are files named after the address without what follows `?`; the file of the runs of a commit ends in the commit.
cat > "$work/bin/gh" << 'END'
#!/usr/bin/env bash
if [ "$1" = run ]; then # run download ID -R REPOSITORY -n NAME -D FOLDER
  from="$ANSWERS/artifact"; [ "$7" = clubd ] || from="$from-$7"
  [ -e "$from" ] && cp "$from"/* "${@: -1}"; exit
fi
if [ "$1" = attestation ]; then [ ! -e "$ANSWERS/foreign-${3##*/}" ]; exit; fi
[ "$1" = api ] || exit 1
name="${2%%\?*}"
[[ "$2" != *head_sha=* ]] || { name="${2##*head_sha=}"; name="runs/${name%%&*}"; }
[ -f "$ANSWERS/$name" ] || exit 1
filter=.
while [ $# -gt 0 ]; do [ "$1" != --jq ] || filter="$2"; shift; done
jq -r "$filter" "$ANSWERS/$name"
END
# A stand-in sleep: what the queue's run was still doing is done after the first one.
cat > "$work/bin/sleep" << 'END'
#!/usr/bin/env bash
[ ! -e "$ANSWERS/later" ] || { cp -r "$ANSWERS"/later/. "$ANSWERS/" && rm -r "${ANSWERS:?}/later"; }
END
printf '#!/bin/sh\necho simple//a:a\n' > "$work/buck2"

# A repository whose HEAD is a merge on top of another merge, as the queue makes them. No case changes it.
tree="$work/tree"
mkdir -p "$tree/.github"
cp -Rp "$ci" "$tree/.github/ci"
git_in "$tree" init -q -b main
git_in "$tree" commit -q --allow-empty -m main
git_in "$tree" checkout -q -b for-entry
git_in "$tree" commit -q --allow-empty -m entry
git_in "$tree" checkout -q main
git_in "$tree" merge -q --no-ff -m merge for-entry
base="$(git_in "$tree" rev-parse HEAD^1)"
other=0123456789012345678901234567890123456789
branch="refs/heads/gh-readonly-queue/main/pr-7-$base"
# There select.sh and plan.sh are stand-ins, too: select.sh does what SELECT says, a text of this table.
declare -A select=()
says=()
while IFS='|' read -r said script; do says+=("$said") select[$said]="$script"; done << 'END'
some|mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; echo simple//a:a_fuzz > $2/fuzz; echo 'select: some: 1 changed file'
some, one near|mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; printf 'simple//a:a_fuzz\nsimple//b:b_fuzz\n' > $2/fuzz; echo simple//b:b_fuzz > $2/near
some, none near|mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; echo simple//a:a_fuzz > $2/fuzz; : > $2/near
no smoke|mkdir -p $2; echo some > $2/scope; echo a > $2/release; echo a > $2/san; : > $2/fuzz; echo 'select: some: 1 changed file'
only a smoke|mkdir -p $2; echo some > $2/scope; : > $2/release; : > $2/san; echo simple//a:a_fuzz > $2/fuzz; echo 'select: some: 1 changed file'
none|echo none > $2/scope; echo 'select: none: 1 changed file, none changes a target'
all|echo all > $2/scope; echo 'select: all: the gate changed'
no answer|true
a failure|echo some > $2/scope; echo a > $2/release; echo a > $2/san; echo x > $2/fuzz; exit 3
a word nobody knows|echo few > $2/scope; echo 'select: few'
an empty scope|: > $2/scope
two words|printf 'none\nsome\n' > $2/scope
a list missing|echo some > $2/scope; echo a > $2/release; echo a > $2/san
END
cat > "$tree/.github/ci/select.sh" << 'END'
#!/usr/bin/env bash
eval "$SELECT"
END
cat > "$tree/.github/ci/plan.sh" << 'END'
#!/usr/bin/env bash
case "$(cat "$3/scope")" in
  all) echo '{"include": [{"mode": "san", "shard": 1}, {"mode": "release", "shard": 1}]}' ;;
  none) echo '{"include": []}' ;;
  some) if [ -s "$3/san" ] && [ -z "$LOSES" ]; then echo '{"include": [{"mode": "san", "shard": 1}]}'; else echo '{"include": []}'; fi ;;
esac
END
chmod 755 "$work/bin/gh" "$work/bin/sleep" "$work/buck2" "$tree/.github/ci/select.sh" "$tree/.github/ci/plan.sh"

awk -f "$ci/yaml.awk" "$ci/../workflows/ci.yml" > "$work/ci.json"
step() { # step NAME JOB WHICH: the text of the one step of JOB for which the jq expression WHICH holds, as steps/NAME
  jq -er -L "$ci" --arg job "$2" "include \"way-test\"; .jobs[\$job] | there | .steps | there
    | [.[] | select($3)] | if length == 1 then .[0].run | there else error(\"\(length) steps instead of one: $1\") end" "$work/ci.json" > "$work/steps/$1"
}
jq -e -L "$ci" 'include "way-test"; [.jobs.plan.steps[] | select(has("id")) | .run | there] | length > 0' "$work/ci.json" > /dev/null # plan puts out what these say
step select plan '.id == "select"'
step plan plan '.id == "plan"'
step verdict ci-green '.run // "" | contains(".github/ci/green.sh")'
step missing club-app-missing '.env // {} | has("PAIR")'
step files club-app '.id == "files"'
in_step() { # in_step NAME [VARIABLE=VALUE...]: runs the step in the folder `home`; what it says goes to home/said
  local name="$1"
  shift
  clean RUNNER_TEMP="$home" GITHUB_OUTPUT="$home/output" GITHUB_STEP_SUMMARY="$home/summary" "$@" \
    bash --noprofile --norc -euo pipefail "$work/steps/$name" > "$home/said" 2> /dev/null
}
homes=0
new_home() { home="$own/home$((homes += 1))"; mkdir "$home"; }

# way.sh. The functions that run something put what came of it into `have`.
rules() { # rules STRATEGY...: the rules of main, one of the queue for each STRATEGY
  local list='{"type": "pull_request", "parameters": {}}' strategy
  for strategy in "$@"; do list+=", {\"type\": \"merge_queue\", \"parameters\": {\"grouping_strategy\": $strategy}}"; done
  answer repos/o/r/rules/branches/main "[$list]"
}
pull() { # pull DRAFT LABEL...: what GitHub says about the pull request
  local draft="$1" list="" label
  shift
  for label in "$@"; do list+="${list:+, }{\"name\": \"$label\"}"; done
  answer repos/o/r/pulls/7 "{\"draft\": $draft, \"labels\": [$list]}"
}
way() { # way EVENT SWITCH [VARIABLE=VALUE...]
  local event="$1" switch="$2" said code=0 lines=$'^way=([a-z]*)\nswitch=$'
  shift 2
  said="$(clean QUEUE_SELECTS="$switch" PR=7 REF="$branch" BASE="$base" "$@" "$ci/way.sh" "$event" 2> /dev/null)" || code=$?
  [ "$switch" != on ] || lines="${lines%$}on$"
  if [ "$code" = 0 ] && [[ "$said" =~ $lines ]]; then have="${BASH_REMATCH[1]}"; else have="broken: $code $said"; fi
}
ways() {
  local switch event ready want ran
  rules '"ALLGREEN"'
  pull false
  for switch in "" off ON true "on "; do
    for event in merge_group push schedule workflow_dispatch; do way "$event" "$switch"; same "$event, switch '$switch'" everything "$have"; done
    way pull_request "$switch"; same "a pull request, switch '$switch'" selected "$have"
  done
  for event in push schedule workflow_dispatch ""; do way "$event" on; same "'$event', switch on" everything "$have"; done
  way merge_group on; same "a merge group, switch on" selected "$have"
  way merge_group on BASE="$other"; same "a group whose event has another base" everything "$have"
  way merge_group on BASE=; same "a group whose event has no base" everything "$have"
  way merge_group on REF="${branch/$base/$other}"; same "a group whose branch has another base" everything "$have"
  way merge_group on REF="${branch/\/main\///wave5/}"; same "a group of another branch's queue" everything "$have"
  way merge_group on REF=; same "a group without a branch" everything "$have"
  rules '"HEADGREEN"'; way merge_group on; same "a group and HEADGREEN" everything "$have"
  rules '"ALLGREEN"' '"HEADGREEN"'; way merge_group on; same "a group and two rules of a queue" everything "$have"
  rules; way merge_group on; same "a group and no rule of a queue" everything "$have"
  rules null; way merge_group on; same "a group and no strategy" everything "$have"
  answer repos/o/r/rules/branches/main nonsense; way merge_group on; same "a group and nonsense for rules" everything "$have"
  rm "${own:?}/answers/repos/o/r/rules/branches/main"; way merge_group on; same "a group and no answer about the rules" everything "$have"
  rules '"ALLGREEN"'
  way pull_request on; same "a ready pull request, switch on" quick "$have"
  pull true; way pull_request on; same "a pull request, switch on: a draft" selected "$have"
  pull false oneway:ok tests:run; way pull_request on; same "a pull request, switch on: a ready one with the label" selected "$have"
  answer repos/o/r/pulls/7 nonsense; way pull_request on; same "a pull request, switch on: nonsense" selected "$have"
  answer repos/o/r/pulls/7 '{"labels": []}'; way pull_request on; same "a pull request, switch on: an answer without draft" selected "$have"
  pull false tests:run-not oneway:ok; way pull_request on; same "a ready pull request with other labels" quick "$have"
  while IFS='|' read -r ready want; do
    way pull_request on READY="$ready" CHECKS=true; same "a ready pull request whose checks run, CI_READY '$ready'" "$want" "$have"
  done <<< $'|quick\nquick|quick\non|quick\nselected|selected'
  way pull_request on CHECKS=false; same "a ready pull request whose checks do not run" queue "$have"
  way pull_request "" CHECKS=false; same "a pull request whose checks do not run, switch off" selected "$have"
  while IFS='|' read -r event want; do
    way "$event" on CHECKS=false READY=queue; same "a $event is never left to the queue" "$want" "$have"
  done <<< $'merge_group|selected\npush|everything\nschedule|everything\nworkflow_dispatch|everything'
  rm "${own:?}/answers/repos/o/r/pulls/7"; way pull_request on; same "a pull request GitHub does not know" selected "$have"
  way pull_request on PR=; same "a pull request without a number" selected "$have"
  # The variable written ON: GitHub takes that for `on`, way.sh does not. Nothing is forgiven.
  checks_run ON
  IFS='|' read -r ran _ < "$own/kinds"
  way pull_request ON CHECKS=false; same "a ready pull request, switch 'ON'" "false, selected" "$ran, $have"
}

# The steps `select` and `plan` of ci.yml, and the verdict of `ci green` when the jobs without work are left out.
declare -A out=()
planned() { # planned WAY EVENT SAID [VARIABLE=VALUE...]: `plan` is green or says which step is red; `out` is what the job puts out, `names` what plan.sh cuts by
  local way="$1" event="$2" said="$3" line name code=0
  shift 3
  new_home
  out=() names=""
  for name in select plan; do
    in_step "$name" WAY="$way" EVENT="$event" SELECT="${select[$said]}" BUCK2="$work/buck2" FUZZ="${out[fuzz]:-}" PR="" SHARDS=3,7 TESTS=240/9 FROM=0 MANY=18 STEP=11 LENT="" \
      GITHUB_REF=refs/heads/x GITHUB_RUN_NUMBER=4 LOSES="" "$@" || code=$?
    [ "$code" = 0 ] || { plan="red: $name, exit $code"; return 0; }
    while IFS= read -r line; do
      [[ "$line" == *=* ]] || stop "the step $name puts out: $line"
      out[${line%%=*}]="${line#*=}"
    done < "$home/output"
  done
  plan=green
  [ ! -e "$home/targets.txt" ] || IFS= read -r -d '' names < "$home/targets.txt" || true
}
all_jobs=(plan test checks checks-debt checks-git checks-tools fuzz-plan fuzz release release-twin reproducible facts)
green() { # green WAY EVENT [JOB=END...]: yes or no, the verdict when each job ended well but those named; `first` is the first line it says
  local way="$1" event="$2" job results="" code=0 said
  local -A ended=()
  shift 2
  have="the plan is $plan" first=""
  [ "$plan" = green ] || return 0
  for job in "${all_jobs[@]}"; do ended[$job]=success; done
  [ "$event" = merge_group ] || for job in release release-twin reproducible; do ended[$job]=skipped; done
  [ "$event" = schedule ] || [ "$event" = workflow_dispatch ] || ended[facts]=skipped
  for job in "$@"; do
    job="${job//_/-}"
    [ -n "${ended[${job%%=*}]:-}" ] || stop "no job ${job%%=*}"
    ended[${job%%=*}]="${job#*=}"
  done
  for job in "${all_jobs[@]}"; do results+="${results:+$'\n'}$job=${ended[$job]}"; done
  new_home
  in_step verdict EVENT="$event" TESTED=false WAY="$way" WORDS="${out[words]}" UNREACHED="${out[unreached]}" RESULTS="$results" || code=$?
  said="$(< "$home/said")"
  first="${said%%$'\n'*}"
  case "$code $said" in
    "0 "*) have=yes ;;
    "1 "*"ci green: a required job did not succeed: "*) have=no ;;
    *) have="broken: $code $said" ;;
  esac
}
skipped=(test=skipped fuzz_plan=skipped fuzz=skipped)
plans() { # plans WAY EVENT
  local way="$1" event="$2" said name reach want near cut start job left test fuzz
  for said in "${says[@]}"; do
    name="$event, $way, select.sh says $said"
    planned "$way" "$event" "$said"
    case "$way, $said" in
      quick,* | queue,*) reach=none ;;
      everything,*) reach=all ;;
      *", some" | *", some, one near" | *", some, none near" | *", no smoke" | *", only a smoke" | *", none") reach="$said" ;;
      *) reach=all ;;
    esac
    case "$reach" in
      some | "some, none near") want="true|simple//a:a_fuzz|" ;;
      "some, one near") want="true|simple//a:a_fuzz simple//b:b_fuzz|" ;;
      "no smoke") want="true|none|fuzz" ;;
      "only a smoke") want="false|simple//a:a_fuzz|test " ;;
      none) want="false|none|test fuzz" ;;
      all) want="true|all|" ;;
    esac
    [ "$plan" = green ] || { same "$name" "$want" "$plan"; continue; }
    same "$name" "$want" "${out[test]}|${out[fuzz]}|${out[unreached]}"
    cut=$'simple//a:a\n' # width.sh cuts by time what a merge waits for
    case "$reach $event" in "none "* | "all pull_request") cut="" ;; esac
    same "$name: the names of the targets are there when a heavy package is cut" "$cut" "$names"
    IFS='|' read -r test fuzz _ <<< "$want"
    if [ "$fuzz" != none ]; then
      near="$fuzz"
      case "$reach" in "some, one near") near=simple//b:b_fuzz ;; "some, none near" | all) near="" ;; esac
      same "$name: near the change; without a word from select.sh all of them" "$near" "${out[near]}"
    fi
    left=()
    [ "$test" != false ] || left+=(test=skipped)
    [ "$fuzz" != none ] || left+=(fuzz_plan=skipped fuzz=skipped)
    green "$way" "$event" "${left[@]}"; same "$name: what is left out is forgiven" yes "$have"
    want=no
    [ "$reach" != none ] || want=yes
    green "$way" "$event" "${skipped[@]}"; same "$name: all of it left out" "$want" "$have"
    [[ "$said" =~ ^(some|none)$ && "$event" != push ]] || continue # needs-check.sh has the rest
    for job in test fuzz fuzz_plan; do green "$way" "$event" "${left[@]}" "$job=cancelled"; same "$name: a cancelled $job" no "$have"; done
    want=no
    [ "$way" != queue ] || want=yes
    for job in checks release reproducible; do
      [ "$job" = checks ] || [ "$event" = merge_group ] || continue
      green "$way" "$event" "${left[@]}" "$job=skipped"; same "$name: a $job left out" "$want" "$have"
    done
    case "$way" in
      queue) start="This run CHECKED NOTHING YET: " ;;
      quick) start="This run is a QUICK CHECK ONLY: no test " ;;
      selected) start="This run tests what the change reaches (" ;;
      everything) start="This run tests everything (" ;;
    esac
    green "$way" "$event"; same "$name: the log says which of the two it was" "$start" "${first:0:${#start}}"
  done
}
no_plan() {
  have=other
  ! cmp -s "$ci/needs.sh" "$tree/.github/ci/needs.sh" || have=equal
  same "the stand-ins leave the other scripts as they are" equal "$have"
  planned selected merge_group some LOSES=1; same "packages are selected, but plan.sh makes no job" "red: plan, exit 1" "$plan"
  planned "" merge_group some; same "a way nobody knows" "red: select, exit 1" "$plan"
}

# The condition of the checks jobs, read as GitHub reads it, and the whole way of a run.
# kind | event | what the event says, where it is not a ready pull request of this repository to main | CI_READY | draft and labels when plan asks GitHub | the way
kinds='a ready pull request|pull_request|{}||false|queue
a ready one with another label|pull_request|{"labels": ["oneway:ok"]}||false oneway:ok|queue
a ready one that got the label after its start|pull_request|{}||false tests:run|queue
a ready one with the label|pull_request|{"labels": ["tests:run"]}||false tests:run|selected
a re-run after the label|pull_request|{"attempt": "2"}||false tests:run|selected
a re-run|pull_request|{"attempt": "2"}||false|quick
a draft|pull_request|{"draft": true}||true|selected
a draft made ready meanwhile|pull_request|{"draft": true}||false|quick
a ready one from a fork|pull_request|{"head": "somebody/r"}||false|quick
a ready one from a fork that is gone|pull_request|{"head": ""}||false|quick
a ready one to another branch|pull_request|{"base": "wave5"}||false|quick
a ready one, CI_READY=quick|pull_request|{}|quick|false|quick
a ready one, CI_READY=selected|pull_request|{}|selected|false|selected
a merge group|merge_group|{}||false|selected
a merge group, second attempt|merge_group|{"attempt": "2"}||false|selected
an untested push|push|{}||false|everything
a run by hand|workflow_dispatch|{}||false|everything'
checks_run() { # checks_run SWITCH: own/kinds, the lines of `kinds` with true or false before each: whether the checks jobs run. Their condition is reasons with || alone.
  jq -n -R -r -L "$ci" --arg switch "$1" --slurpfile ci "$work/ci.json" '
    include "way-test";
    ($ci[0].jobs.checks | there | .if | there) as $text
    | at("checks"; $text; $text | signs | if any(.[]; . == ("&&", "==", "!")) then refuse("\(join(" ")): only || is expected") else tree end) as $condition
    | inputs | . as $line | split("|") as [$kind, $event, $said, $ready]
    | ({base: "main", draft: false, labels: [], attempt: "1", head: "o/r"} + ($said | fromjson)) as $all
    | (if $event == "pull_request" then $all else $all + {base: "", draft: false, labels: [], head: ""} end) as $its
    | {"github.event_name": $event, "github.base_ref": $its.base, "github.run_attempt": $its.attempt, "github.repository": "o/r",
        "vars.CI_QUEUE_SELECTS": $switch, "vars.CI_READY": $ready, "github.event.pull_request.draft": $its.draft,
        "github.event.pull_request.labels.*.name": $its.labels, "github.event.pull_request.head.repo.full_name": $its.head} as $facts
    | "\(at("checks"; $text; $condition | worth(fact($facts); refuse("\(.)() here"))))|\($line)"' <<< "$kinds" > "$own/kinds"
}
kinds() { # kinds SWITCH
  local switch="$1" ran kind event ready asked want name legs checks job left way words
  rules '"ALLGREEN"'
  checks_run "$switch"
  while IFS='|' read -r -u 3 ran kind event _ ready asked want; do
    name="$kind, switch '$switch'"
    if [ "$switch" != on ]; then want=everything; [ "$event" != pull_request ] || want=selected; fi
    left=no legs=() checks=()
    case "$want" in queue | quick) left=yes legs=("${skipped[@]}") ;; esac
    if [ "$want" = queue ]; then same "$name: the checks jobs run" false "$ran"; else same "$name: the checks jobs run" true "$ran"; fi
    [ "$ran" = true ] || checks=(checks=skipped checks_debt=skipped checks_git=skipped checks_tools=skipped)
    read -ra words <<< "$asked"
    pull "${words[@]}"
    way "$event" "$switch" CHECKS="$ran" READY="$ready"; same "$name" "$want" "$have"
    way="$have"
    planned "$way" "$event" some
    green "$way" "$event" "${legs[@]}" "${checks[@]}"; same "$name: green" yes "$have"
    for job in checks checks_debt checks_git checks_tools; do
      green "$way" "$event" "${legs[@]}" "${checks[@]}" "$job=skipped"
      if [ "$want" = queue ]; then same "$name: $job skipped" yes "$have"; else same "$name: $job skipped" no "$have"; fi
    done
    green "$way" "$event" "${skipped[@]}" "${checks[@]}"; same "$name: test and fuzz skipped" "$left" "$have"
    green "$way" "$event" "${legs[@]}" "${checks[@]}" checks=failure; same "$name: a failed check" no "$have"
    green "$way" "$event" "${legs[@]}" "${checks[@]}" plan=failure; same "$name: plan failed" no "$have"
  done 3< "$own/kinds"
}

jobs_that_run() {
  local name want far pair code
  jq -r -L "$ci" '
    include "way-test";
    (.jobs | graph) as $jobs
    | def ran($event; $ends; $outputs; $facts): $jobs | ran({"github.event_name": $event,
          "github.ref": (if any("push", "schedule", "workflow_dispatch"; . == $event) then "refs/heads/main" else "refs/heads/other" end),
          "github.base_ref": (if $event == "pull_request" then "main" else "" end), "github.run_attempt": "1", "github.repository": "o/r", "vars.CI_QUEUE_SELECTS": "on",
          "vars.CI_READY": "", "inputs.full": "", "inputs.nightly": "", "github.event.pull_request.draft": false, "github.event.pull_request.labels.*.name": [],
          "github.event.pull_request.head.repo.full_name": (if $event == "pull_request" then "o/r" else "" end)} + $facts;
        $ends; {plan: {tested: "false", test: "true", fuzz: "all"}, release: {app: "sums"}, promote: {found: "true"}} + $outputs);
      def ran($event; $ends; $outputs): ran($event; $ends; $outputs; {});
      def ran($event; $ends): ran($event; $ends; {}; {});
      def ran($event): ran($event; {}; {}; {});
      def row($name; $want; $have): # the jobs that should not run with a +, those that are missing with a -
        "\($name)|\([($have.ran - $want)[] | "+" + .] + [($want - $have.ran)[] | "-" + .] | join(" "))|\($have.far | join(" "))";
      ["plan", "ci-green", "checks", "checks-debt", "checks-git", "checks-tools"] as $planned
    | ["test", "fuzz-plan", "fuzz"] as $legs
    | ["release", "release-twin", "reproducible"] as $built
    | ($planned + $built + ["supersede"]) as $group
    | ($planned + ["promote", "club-app-main"]) as $main
    | {plan: {tested: "true", test: "true", fuzz: "all"}} as $tested
    | {plan: {tested: "false", test: "false", fuzz: "none"}} as $none
    | {promote: {found: "false"}} as $alone
    | row("a merge group"; $group + $legs + ["club-app", "fuzz-passed"]; ran("merge_group")),
      row("a merge group that reaches no test"; $group + ["club-app"]; ran("merge_group"; {}; $none)),
      row("a merge group with a red test"; $group + $legs + ["club-app", "stop-test"]; ran("merge_group"; {test: "failure", "ci-green": "failure"})),
      row("a merge group whose twin is red"; $group + $legs + ["stop-release-twin"] - ["reproducible"]; ran("merge_group"; {"release-twin": "failure", "ci-green": "failure"})),
      row("a merge group whose release is red"; $group + $legs + ["stop-release"] - ["reproducible"]; ran("merge_group"; {release: "failure", "ci-green": "failure"}; {release: {}})),
      row("a merge group whose two builds differ"; $group + $legs + ["stop-reproducible"]; ran("merge_group"; {reproducible: "failure", "ci-green": "failure"})),
      row("a merge group that could not sign"; $group + $legs + ["club-app", "club-app-missing", "fuzz-passed"]; ran("merge_group"; {"club-app": "failure"})),
      row("a merge group whose signing was cancelled"; $group + $legs + ["club-app", "club-app-missing", "fuzz-passed"]; ran("merge_group"; {"club-app": "cancelled"})),
      row("a push that the queue tested"; $main + ["deploy"]; ran("push"; {}; $tested)),
      row("a push that the queue did not test"; $main + $legs + ["timings", "deploy", "fuzz-passed"]; ran("push")),
      row("a push that builds clubd itself"; $main + $legs + $built + ["timings", "deploy-fallback", "fuzz-passed"]; ran("push"; {}; $alone)),
      row("a push that builds clubd itself, two builds differ"; $main + $legs + $built + ["timings", "fuzz-passed"]; ran("push"; {reproducible: "failure"}; $alone)),
      row("a push whose VM is not reached"; $main + ["deploy", "deploy-again"]; ran("push"; {}; $tested + {deploy: {unreachable: "true"}})),
      row("a ready pull request"; ["plan", "ci-green"]; ran("pull_request"; {}; $none)),
      row("a draft"; $planned + $legs; ran("pull_request"; {}; {}; {"github.event.pull_request.draft": true})),
      row("a labelled pull request"; $planned + $legs; ran("pull_request"; {}; {}; {"github.event.pull_request.labels.*.name": ["tests:run"]})),
      row("the nightly"; $planned + $legs + $built + ["facts", "timings", "main-red"]; ran("schedule")),
      row("a full run"; $planned + $legs + $built + ["facts", "timings", "main-red", "fuzz-passed"]; ran("workflow_dispatch"; {}; {}; {"inputs.full": "true"})),
      row("a run by hand"; $planned + $legs + $built + ["facts"]; ran("workflow_dispatch"))' "$work/ci.json" > "$own/rows"
  while IFS='|' read -r name have far; do
    same "$name: the jobs that run" "" "$have"
    same "$name: jobs left out only because one far above them was" "" "$far"
  done < "$own/rows"
  while IFS='|' read -r pair want; do
    code=0
    new_home
    in_step missing PAIR="$pair" SIGNING=skipped || code=$?
    have="$code $(< "$home/said")"
    same "nobody signed, CI_PAIR='$pair'" "$want" "${have:0:${#want}}"
  done <<< $'|0 ::warning::\noff|0 ::warning::\non|1 ::error::'
}

# A push: main stood at `old`, and the entries a, b and c were merged together. Each group's branch names the commit it was built on.
printf -v old %040x 1
printf -v a %040x 10
printf -v b %040x 11
printf -v c %040x 12
app=(club.so club_host host-now.txt)
declare -A sum=()
for name in clubd other "${app[@]}"; do sum[$name]="$(printf %s "$name" | sha256sum | cut -c 1-64)"; done
passed=("ci green=success" reproducible=success)
jobs_of() { # jobs_of RUN NAME=END...: the jobs of a run and how each ended (None: it still runs)
  local run="$1" list="" job end
  shift
  for job in "$@"; do
    end="\"${job##*=}\""
    [ "$end" != '"None"' ] || end=null
    list+="${list:+, }{\"name\": \"${job%=*}\", \"conclusion\": $end}"
  done
  answer "repos/o/r/actions/runs/$run/jobs" "{\"jobs\": [$list]}"
}
stand() { # stand [END [ENTRY HOW]]: END is how the runs ended (None: they still run); that of ENTRY is `gone`, not listed as green, or `red`: its `ci green` did not pass
  local end="\"${1:-success}\"" entry="${2:-}" how="${3:-}" name sha on list run=20
  [ "$end" != '"None"' ] || end=null
  rm -rf "${own:?}/answers"
  while read -r name sha on; do
    list=""
    [ "$name $how" = "$entry gone" ] || list="{\"id\": $run, \"event\": \"merge_group\", \"head_sha\": \"$sha\", \"conclusion\": $end, \"path\": \".github/workflows/ci.yml\",
      \"head_branch\": \"gh-readonly-queue/main/pr-$run-$on\", \"repository\": {\"full_name\": \"o/r\"}, \"head_repository\": {\"full_name\": \"o/r\"}}"
    answer "runs/$sha" "{\"workflow_runs\": [$list]}"
    if [ "$name $how" = "$entry red" ]; then jobs_of "$run" "ci green=failure"; else jobs_of "$run" "${passed[@]}"; fi
    run=$((run + 1))
  done <<< "a $a $old"$'\n'"b $b $a"$'\n'"c $c $b"
  answer artifact/clubd clubd
  answer artifact/clubd.sigstore.json '{}'
  answer artifact/clubd.sha256 "${sum[clubd]}  -"$'\n'
}
push() { # push SHA BEFORE SWITCH [EVENT [HISTORY]]: what tested.sh and promote.sh say; the turn goes to own/turns
  local sha="$1" before="$2" switch="$3" event="${4:-push}" history="${5:-$work/none}" said code=0
  said="$(clean QUEUE_SELECTS="$switch" "$ci/tested.sh" "$event" refs/heads/main "$sha" "$before" 2> /dev/null)" || code=$?
  [ "$code" = 0 ] || said="exit $code"
  have="$said" code=0
  said="$(clean QUEUE_SELECTS="$switch" HISTORY="$history" "$ci/promote.sh" "$own/clubd" "$sha" "$before" 2> /dev/null)" || code=$?
  echo "${said%%$'\n'*}" >> "$own/turns"
  if [ "$code" != 0 ]; then said="exit $code"; elif [[ "$said" == *$'\n'* ]]; then said="${said#*$'\n'}"; else said=""; fi
  have="$have, $said"
}
yes="tested=true, found=true" no="tested=false, found=false"
pushes() {
  local switch name how
  stand
  for switch in "" on; do
    push "$a" "$old" "$switch"; same "one entry, switch '$switch'" "$yes" "$have"
    push "$c" "$old" "$switch"; same "three entries, all green, switch '$switch'" "$yes" "$have"
    push "$c" "$old" "$switch" workflow_dispatch; same "no push, switch '$switch'" tested=false "${have%%, *}"
  done
  push "$c" "" ""; same "an unknown commit before, switch off: as ever" "$yes" "$have"
  push "$c" "" on; same "an unknown commit before" "$no" "$have"
  push "$c" "$other" on; same "a commit before that the groups do not stand on" "$no" "$have"
  for name in a b; do
    for how in gone red; do
      stand success "$name" "$how"
      push "$c" "$old" on; same "three entries, $name $how (HEADGREEN merges that), switch on" "$no" "$have"
      push "$c" "$old" ""; same "three entries, $name $how, switch off: as ever" "$yes" "$have"
    done
  done
  stand success c red; push "$c" "$old" on; same "the entry itself red" "tested=false, exit 1" "$have"
  stand success c gone; push "$c" "$old" on; same "a push that no group tested" "$no" "$have"
}
# What the signing jobs and fuzz passed do says nothing about the commit; any other job that is not over, or red, does.
beside_green() { # beside_green SWITCH
  local switch="$1" job end run
  [ "$switch" != off ] || switch=""
  for job in club-app club-app-missing "fuzz passed"; do
    for end in None failure cancelled timed_out skipped; do
      if [ "$end" = skipped ]; then stand; else stand "$end"; fi
      for run in 20 21 22; do jobs_of "$run" "${passed[@]}" "$job=$end"; done
      push "$c" "$old" "$switch"; same "three entries whose $job ended as $end, switch '$switch'" "$yes" "$have"
    done
  done
  for end in None failure cancelled timed_out; do
    stand "$end"
    jobs_of 22 "${passed[@]}" "test release 3=$end"
    push "$c" "$old" "$switch"; same "a group with a test that ended as $end, switch '$switch'" tested=false "${have%%, *}"
  done
}

# The club's application goes with clubd: all its files as the queue built and attested them, or none, and clubd in every case.
application() { # application NAME...: the queue signed these files
  local name
  stand
  for name in "$@"; do
    answer "artifact-club-app/$name" "$name"
    answer "artifact-club-app/$name.sha256" "${sum[$name]}  -"$'\n'
    answer "artifact-club-app/$name.sigstore.json" '{}'
  done
}
promoted() { # `have`: how promote.sh ends and what it says after the turn (this alone is `said`), then the files of the application and whether clubd is there
  local code=0 folder="$own/club-app" found words
  said="$(clean QUEUE_SELECTS=on HISTORY="$work/none" "$ci/promote.sh" "$own/clubd" "$a" "$old" "$folder" 2> /dev/null)" || code=$?
  read -ra words <<< "${said//$'\n'/ }"
  said="$code ${words[*]:1}"
  found=("$folder"/*)
  have="$said: ${found[*]##*/}"
  if [ -e "$own/clubd/clubd" ]; then have+=" and clubd"; else have+=" and no clubd"; fi
}
two="club.so club.so.sha256 club_host club_host.sha256"
all="0 found=true app=true mark=true: $two host-now.txt host-now.txt.sha256 and clubd"
alone="0 found=true app=false:  and clubd"
wrong_file() { # wrong_file NAME: each thing that can be wrong with one of the three
  local name="$1" what end text file
  while IFS='|' read -r what end text; do
    application "${app[@]}"
    file="$own/answers/artifact-club-app/$name$end"
    [ -s "$file" ] || stop "no $file"
    if [ "$text" = gone ]; then rm "${file:?}"; else printf %s "$text" > "$file"; fi
    promoted; same "$name $what: clubd alone" "$alone" "$have"
  done << 'END'
missing||gone
empty||
of another build||other
without a sum|.sha256|gone
with an empty sum|.sha256|
with a foreign sum|.sha256|0000000000000000000000000000000000000000000000000000000000000000
without a bundle|.sigstore.json|gone
END
  application "${app[@]}"
  answer "foreign-$name" ""
  promoted; same "$name with a foreign signature: clubd alone" "$alone" "$have"
}
signing() { # signing STATUS: the jobs of a run whose club-app has no conclusion yet
  echo "{\"jobs\": [{\"name\": \"ci green\", \"conclusion\": \"success\"}, {\"name\": \"reproducible\", \"conclusion\": \"success\"},
    {\"name\": \"club-app\", \"status\": \"$1\", \"conclusion\": null}]}"
}
applications() {
  application "${app[@]}"
  promoted; same "club.so, club_host and host-now.txt of the queue" "$all" "$have"
  application club.so club_host
  promoted; same "a commit without host-now.txt" "0 found=true app=true: $two and clubd" "$have"
  stand
  promoted; same "a queue run without them: clubd alone" "$alone" "$have"
  application "${app[@]}"
  answer repos/o/r/actions/runs/20/jobs "$(signing in_progress)"
  answer later/repos/o/r/actions/runs/20/jobs "$(signing completed)"
  mv "$own/answers/artifact-club-app" "$own/answers/later/artifact-club-app"
  promoted; same "the queue's run still signs them" "$all" "$have"
  stand
  answer repos/o/r/actions/runs/20/jobs "$(signing queued)"
  promoted; same "the signing never begins: clubd alone" "$alone" "$have"
  application "${app[@]}"
  answer foreign-clubd ""
  promoted; same "clubd with a foreign signature, the two others good" "1 " "$said"
}

# group.sh by itself: `ci green` has to be there and have succeeded, and only the three names it leaves out are left out.
group() { # group NAME=END...: what group.sh says to these jobs
  local code=0
  stand
  jobs_of 22 "$@"
  have="$(clean "$ci/group.sh" "$c" 2> "$own/why")" || code=$?
  have="$code $have"
  [ "$code" = 0 ] || [ "$(tail -n 1 "$own/why")" = "group: no merge group run of $c passed" ] || have="broken: $have $(< "$own/why")"
}
groups_of_jobs() {
  local green="ci green=success" name end
  group "$green" reproducible=success; same "group.sh: a group that passed" "0 22 $b" "$have"
  group; same "group.sh: no job at all" "1 " "$have"
  group reproducible=success; same "group.sh: no ci green" "1 " "$have"
  group "ci green 1=success"; same "group.sh: a ci green of another name" "1 " "$have"
  for end in skipped failure cancelled neutral None; do group "ci green=$end" reproducible=success; same "group.sh: a ci green that ended as $end" "1 " "$have"; done
  for name in club-app-main "club-app 1" "club-app-missing 1" "my club-app" club-ap Club-app "fuzz passed 1" "my fuzz passed" "Fuzz passed"; do
    for end in failure cancelled None; do group "$green" "$name=$end"; same "group.sh: $name that ended as $end" "1 " "$have"; done
  done
}

# The job club-app signs three names and no other, so its step must refuse a folder where these are not the files that release built.
lay_file() { printf %s "$2" > "$files/$1"; echo "${sum[$3]}  $1" > "$files/$1.sha256"; } # lay_file NAME TEXT SUM: beside it stands the sum of the text SUM
lay() { # lay NAME...: a new folder with these files and their sums
  local name
  new_home
  files="$home/club-app"
  mkdir "$files"
  for name in "$@"; do lay_file "$name" "$name" "$name"; done
}
judged() { # judged SUMS: what the step says to the folder when release built files with these sums
  local code=0
  : > "$home/output"
  in_step files BUILT="$1" || code=$?
  case "$code" in 0) have="signed $(< "$home/output")" ;; 1) have=refused ;; *) have="broken: $code" ;; esac
}
signs() {
  local three="${sum[club.so]} ${sum[club_host]} ${sum[host-now.txt]}" name words of link one rest alias
  lay "${app[@]}"; judged "$three"; same "what release built, with host-now.txt: signed" "signed mark=true" "$have"
  lay club.so club_host; judged "${three% *}"; same "what release built, without host-now.txt: signed" "signed " "$have"
  for name in "${app[@]}"; do
    while IFS='|' read -r words of link; do
      lay "${app[@]}"
      lay_file "$name" other "${of:-$name}"
      [ -z "$link" ] || { mv "$files/$name" "$home/other"; ln -s ../other "$files/$name"; }
      judged "$three"; same "another $name with $words: refused" refused "$have"
    done <<< $'the sum of the right one||\nits own sum|other|\na link and the sum of the right one||link\na link and its own sum|other|link'
    rest=()
    for one in "${app[@]}"; do [ "$one" = "$name" ] || rest+=("$one"); done
    lay "${rest[@]}"; judged "$three"; same "$name is missing: refused" refused "$have"
    lay "${app[@]}"; rm "${files:?}/${name:?}.sha256"; judged "$three"; same "$name without a sum: refused" refused "$have"
  done
  # The right files under other names, with their sums, and others without a sum under the names that are signed.
  lay
  while read -r name alias; do printf %s other > "$files/$name"; lay_file "$alias" "$name" "$name"; done <<< $'club.so aa\nclub_host ab\nhost-now.txt ac'
  judged "$three"; same "other files under the signed names, the right ones beside them: refused" refused "$have"
  lay club.so club_host; printf %s other > "$files/host-now.txt"
  judged "${three% *}"; same "a host-now.txt without a sum that release never built: refused" refused "$have"
  lay "${app[@]}"; judged "${three% *}"; same "a host-now.txt with a sum that release never built: refused" refused "$have"
  lay "${app[@]}"; printf %s more > "$files/more"; judged "$three"; same "one file more: refused" refused "$have"
  lay "${app[@]}"; judged ""; same "release built nothing: refused" refused "$have"
  lay "${app[@]}"; judged "${sum[club_host]} ${sum[club.so]} ${sum[host-now.txt]}"; same "the two files changed places: refused" refused "$have"
}

# The turn of a push: even or odd merges on main, whatever was committed on the branches; two after each other never share a group.
turns() {
  local story="$own/story" commits number
  stand
  mkdir "$story"
  git_in "$story" init -q -b main
  git_in "$story" config uploadpack.allowAnySHA1InWant true
  git_in "$story" commit -q --allow-empty -m first
  for commits in 1 2 3; do
    git_in "$story" checkout -q -b "branch$commits"
    for ((number = 0; number < commits; number++)); do git_in "$story" commit -q --allow-empty -m "$number"; done
    git_in "$story" checkout -q main
    git_in "$story" merge -q --no-ff -m merge "branch$commits"
    number="$(git_in "$story" rev-parse HEAD)"
    push "$number" "" "" push "$story"; same "a push without a group, $commits commits merged" found=false "${have#*, }"
  done
  mv "$own/turns" "$own/counted"
  same "the turns of three merges" $'turn=0\nturn=1\nturn=0' "$(< "$own/counted")"
}

groups=(ways no_plan "plans selected pull_request" "plans selected merge_group" "plans quick pull_request" "plans queue pull_request" "plans everything merge_group"
  "plans everything push" "kinds on" "kinds off" jobs_that_run pushes "beside_green off" "beside_green on" applications "wrong_file club.so" "wrong_file club_host"
  "wrong_file host-now.txt" groups_of_jobs signs turns)
running=()
for number in "${!groups[@]}"; do
  own="$work/$number"
  mkdir "$own"
  read -ra words <<< "${groups[number]}"
  (
    cd "$tree"
    "${words[@]}"
    echo "$count $bad" > "$own/end"
  ) < /dev/null > "$own/lines" 2> "$own/errors" &
  running+=("$!")
done
stopped=""
for number in "${!groups[@]}"; do
  code=0
  wait "${running[number]}" || code=$?
  cat "$work/$number/lines"
  if [ "$code" = 0 ]; then
    read -r count_of_group bad_of_group < "$work/$number/end"
    count=$((count + count_of_group)) bad=$((bad + bad_of_group))
  else
    stopped=yes
    echo "way-test: the cases '${groups[number]}' stopped with exit $code:"
    tail -n 5 "$work/$number/errors" | sed 's/^/  /'
  fi
done
same "merges that cannot be counted are turn 0" turn=0 "$(sort -u "$work"/*/turns)"
echo "way-test: $((count - bad)) of $count cases ok"
[ "$count" = "$cases" ] || { echo "way-test: $cases cases were expected"; stopped=yes; }
[ "$bad" = 0 ] && [ -z "$stopped" ]
