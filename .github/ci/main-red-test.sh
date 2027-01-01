#!/usr/bin/env bash
# .github/ci/main-red-test.sh: the full runs of main and their issue, with a stand-in gh that keeps issues in a folder, on a small repository with merges:
# when full-run.sh starts a run; what main-red.sh writes, also of hostile titles and tests, and which issue it opens, updates, closes or leaves;
# which merges main-red-reach.sh names, with a stand-in Buck2; what the fuzz jobs leave (fuzz-report.sh, fuzz-seconds.sh); and that ci.yml and
# main-full.yml use them as docs/ci.md says. Run by the `checks` job. Needs bash, git and jq.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/repo" "$work/hub" "$work/reports"
export HUB="$work/hub" REPORTS="$work/reports" PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r GITHUB_SERVER_URL=https://hub RED_WAIT=0
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
unset GITHUB_STEP_SUMMARY
# gh: answers from the files of HUB; a file that is not there is an answer that does not come. Issues are HUB/issue-N, open while HUB/open-N is there.
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
of() { while [ $# -gt 1 ]; do [ "$1" != "$OPT" ] || { printf '%s\n' "$2"; return; }; shift; done; }
opt() { OPT="$1" of "${args[@]}"; }
args=("$@")
filtered() { local query; query="$(opt --jq)"; if [ -n "$query" ]; then jq -r "$query"; else cat; fi; }
case "$1 $2" in
  "api "*runs\?event=*) event="${2#*event=}"; cat "$HUB/runs-${event%%&*}" 2> /dev/null ;;
  "api "*/commits/main) [ -f "$HUB/head" ] && filtered < "$HUB/head" ;;
  "api "*/jobs\?*) cat "$HUB/jobs" 2> /dev/null ;;
  "api "*artifacts\?name=fuzz-seconds*) [ -f "$HUB/artifacts" ] && filtered < "$HUB/artifacts" ;;
  "api https://zip/"*) cat "$HUB/${2##*/}" 2> /dev/null ;;
  "run download") [ -f "$HUB/no-reports" ] && exit 1; mkdir -p "$(opt -D)" && cp -r "$REPORTS/." "$(opt -D)" ;;
  "workflow run") [ ! -f "$HUB/no-start" ] || exit 1; echo "$*" >> "$HUB/started"; [ ! -f "$HUB/runs-after" ] || cp "$HUB/runs-after" "$HUB/runs-workflow_dispatch" ;;
  "issue list") [ ! -f "$HUB/no-issues" ] || exit 1
    for file in "$HUB"/open-*; do [ -f "$file" ] && jq -n --argjson number "${file##*-}" --rawfile body "$HUB/issue-${file##*-}" '{number: $number, body: $body}'; done | jq -s . | filtered ;;
  "issue create") [ ! -f "$HUB/no-create" ] || exit 1
    number=$(($(find "$HUB" -name 'issue-*' | wc -l) + 1)); cp "$(opt --body-file)" "$HUB/issue-$number"; touch "$HUB/open-$number"; opt --title > "$HUB/title-$number"; opt --label > "$HUB/label-$number" ;;
  "issue edit") cp "$(opt --body-file)" "$HUB/issue-$3"; opt --title > "$HUB/title-$3" ;;
  "issue comment") opt --body >> "$HUB/comments-$3" ;;
  "issue close") rm "$HUB/open-$3"; opt --comment >> "$HUB/comments-$3" ;;
  "label create") echo "$3" > "$HUB/label" ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
printf '#!/bin/sh\n:\n' > "$work/bin/sleep"
chmod +x "$work"/bin/*
n=0 bad=0
is() { # is NAME WANT HAVE
  n=$((n + 1))
  [ "$2" = "$3" ] || { bad=1; printf 'main-red-test: %s: got\n%s\nwanted\n%s\n' "$1" "$3" "$2"; }
}
has() { n=$((n + 1)); grep -q -F -e "$2" "$3" || { bad=1; printf 'main-red-test: %s: no "%s" in\n%s\n' "$1" "$2" "$(cat "$3")"; }; } # has NAME WORDS FILE
hasnt() { n=$((n + 1)); ! LC_ALL=C grep -q -E -e "$2" "$3" || { bad=1; printf 'main-red-test: %s: "%s" is in\n%s\n' "$1" "$2" "$(cat "$3")"; }; } # hasnt NAME PATTERN FILE

# --- a small main: five merges, with what titles may hold
cd "$work/repo" && git init -q -b main . && mkdir -p gate/tools .github/ci && echo 1 > gate/pin && echo base > a && git add -A && git commit -qm base
merge() { # merge NUMBER FILE TITLE
  git checkout -q -b "side$1" && mkdir -p "$(dirname "$2")" && echo "$1" >> "$2" && git add -A && git commit -qm work && git checkout -q main &&
    git merge -q --no-ff -m "Merge pull request #$1 from o/side$1" -m "$3" "side$1"
  git rev-parse HEAD
}
zero="$(git rev-parse HEAD)"
one="$(merge 11 a 'the first change')"
two="$(merge 12 b '`@everyone` closes #1 <img src=x> ##[error]no ::error::no $(touch '"$work"'/ran) [x](http://bad)')"
three="$(merge 13 a "$(printf 'bidi \342\200\256 bell \007 escape \033[31m red, an umlaut \303\244')")"
four="$(merge 14 gate/pin 'a new gate')"
git commit -q --allow-empty -m 'straight to main @somebody'
five="$(git rev-parse HEAD)"

# --- what GitHub answers
export FULL_RUN_NOW=1700000000 # the time of full-run.sh stands still here
ago() { date -u -d "@$((FULL_RUN_NOW - $1 * 60))" +%Y-%m-%dT%H:%M:%SZ; }
run() { # run ID COMMIT END MINUTES [BRANCH [TITLE [REPOSITORY]]]: one run; END is going for one that has not ended
  jq -n --argjson id "$1" --arg sha "$2" --arg end "$3" --arg at "$(ago "$4")" --arg branch "${5:-main}" --arg title "${6:-full run}" --arg repo "${7:-o/r}" --arg event "$event" '
    {id: $id, head_sha: $sha, created_at: $at, head_branch: $branch, display_title: $title, event: $event, head_repository: {full_name: $repo}}
    + (if $end == "going" then {status: "in_progress", conclusion: null} else {status: "completed", conclusion: $end} end)'
}
listed() { jq -s '{workflow_runs: .}' > "$HUB/runs-$event"; }
runs() { # runs LINE...: the full runs started by hand or by the clock, one "ID COMMIT END MINUTES" each; the nightly has none
  local event=schedule line
  listed < /dev/null
  event=workflow_dispatch
  for line in "$@"; do
    # shellcheck disable=SC2086 # LINE is a list of words
    run $line
  done | listed
}
fresh() { rm -rf "$HUB" "$REPORTS" && mkdir -p "$HUB" "$REPORTS"; }

# --- when a full run starts
started() { # started: "yes" or "no", as full-run.sh does it
  local code=0
  rm -f "$HUB/started"
  "$here/full-run.sh" > "$work/said" 2>&1 || code=$?
  [ "$code" = 0 ] || { echo "exit $code"; return; }
  if [ -f "$HUB/started" ]; then echo yes; else echo no; fi
}
head_() { jq -n --arg sha "$1" '{sha: $sha}' > "$HUB/head"; }
fresh; head_ "$two"
runs; is "the first full run ever" yes "$(started)"
is "it is a run of ci.yml on main with the input" "workflow run ci.yml -R o/r --ref main -f full=true" "$(cat "$HUB/started")"
runs "1 $one success 200"; is "main moved since a green one" yes "$(started)"
runs "1 $one failure 200"; is "main moved since a red one" yes "$(started)"
runs "1 $two success 200"; is "main did not move since a green one" no "$(started)"
runs "1 $two failure 200"; is "main did not move since a red one" no "$(started)"
runs "2 $two cancelled 200" "1 $one success 400"; is "the last one was cancelled" yes "$(started)"
runs "2 $two cancelled 200" "1 $two success 400"; is "the last one was cancelled, and one before it judged this commit" no "$(started)"
runs "1 $two cancelled 200"; is "only a cancelled one" yes "$(started)"
runs "1 $one success 170"; is "less than three hours after the last one" no "$(started)"
runs "2 $two cancelled 10" "1 $one success 400"; is "somebody has just cancelled one" no "$(started)"
runs "2 $one going 300" "1 $zero success 600"; is "one is still going" no "$(started)"
event=schedule; { run 3 "$two" success 200; } | listed; is "the nightly counts" no "$(started)"
{ run 3 "$two" going 1; } | listed; is "the nightly is going" no "$(started)"
runs "1 $one success 400"
event=workflow_dispatch
{ run 1 "$one" success 400; run 5 "$two" success 10 main ci; run 6 "$two" success 10 other; run 7 "$two" success 10 main 'full run' x/r; } | listed
is "a run by hand without the input, on another branch or in another repository is none" yes "$(started)"
body_="<!-- main-red ref=refs/heads/main sha=$two run=1 kind=KIND since=$two since_run=1 -->"
runs "1 $two failure 200"; echo "${body_/KIND/machine}" > "$HUB/issue-1"; touch "$HUB/open-1"; is "the last one ended on the machine" yes "$(started)"
echo "${body_/KIND/red}" > "$HUB/issue-1"; is "the last one was red" no "$(started)"
rm "$HUB/open-1"; echo "${body_/KIND/machine}" > "$HUB/issue-1"; touch "$HUB/no-issues"; is "the issues cannot be read" no "$(started)"
rm "$HUB/no-issues"
runs "1 $two success 200"; rm "$HUB/head"; is "main's head cannot be read" yes "$(started)"
echo '{"message": "no"}' > "$HUB/head"; is "a broken answer for main's head" yes "$(started)"
head_ "$two"
rm "$HUB/runs-schedule"; is "no answer about the nightly" yes "$(started)"
runs; rm "$HUB/runs-workflow_dispatch"; is "no answer about the others" yes "$(started)"
for broken in '' '<html>' '{}' '{"workflow_runs": {}}' '{"workflow_runs": [{"event": "workflow_dispatch", "head_branch": "main", "display_title": "full run", "head_repository": {"full_name": "o/r"}, "id": "x"}]}'; do
  runs; echo "$broken" > "$HUB/runs-workflow_dispatch"; is "the broken answer '$broken'" yes "$(started)"
done
runs "1 $one success 200"; { event=workflow_dispatch; run 9 "$two" going 0; run 1 "$one" success 200; } | jq -s '{workflow_runs: .}' > "$HUB/runs-after"
is "the new run is waited for" yes "$(started)"; has "the new run is named" "https://hub/o/r/actions/runs/9" "$work/said"
rm "$HUB/runs-after"
runs "1 $one success 200"; touch "$HUB/no-start"; is "GitHub does not start it" "exit 1" "$(started)"

# --- the issue
jobs() { # jobs "NAME|CONCLUSION|STEP"...: STEP is the one that failed
  local line name end step
  for line in "$@"; do
    IFS='|' read -r name end step <<< "$line"
    jq -n --arg name "$name" --arg end "$end" --arg step "$step" '{name: $name, conclusion: $end, steps: ([{name: "Set up job", conclusion: "success"}]
      + if $step == "" then [] else [{name: $step, conclusion: "failure"}, {name: "Collect the failures", conclusion: "success"}] end)}'
  done | jq -s '{jobs: .}' > "$HUB/jobs"
}
full() { # full COMMIT RUN RESULT [REF [EVENT]]: main-red.sh after a full run of COMMIT whose `ci green` ended as RESULT; REACHED holds what main-red-reach.sh said
  local code=0
  rm -rf "$work/red"
  export GREEN="$3" SHA="$1" RUN="$2" REF="${4:-refs/heads/main}" EVENT="${5:-workflow_dispatch}" ATTEMPT=1
  "$here/main-red.sh" find "$work/red" > "$work/log" 2>&1 || code=$?
  [ -z "${REACHED-}" ] || printf '%s\n' "$REACHED" > "$work/red/reached"
  "$here/main-red.sh" write "$work/red" >> "$work/log" 2>&1 || code=$?
  [ "$code" = 0 ] || echo "exit $code"
}
open() { (cd "$HUB" && find . -name 'open-*' | sed 's/.*-//' | sort | tr '\n' ' '); }
row() { local IFS=$'\t'; echo "$*"; }

fresh
runs "1 $one success 400" "2 $two failure 200"
jobs "plan|success|" "test san 6|failure|Build and test san shard 6" "fuzz 3|failure|Fuzz smoke, shard 3" "ci green|failure|Every required job succeeded"
mkdir -p "$REPORTS/report-san-6" "$REPORTS/report-fuzz-3" "$REPORTS/report-release-1"
row counts 3 9 9 0 > "$REPORTS/report-release-1/release-1.report"
{ row fail simple//a/b:c_test_results c/one fail "timeout after 10 s"
  row fail simple//a/b:c_test_results 'c/`@everyone` #1' fail '`</details><script>x</script> ##[error]no ::set-output name=x::y'
  row quarantined simple//a/b:held_results held/one fail; row counts 3 9 7 1; } > "$REPORTS/report-san-6/san-6.report"
echo simple//a/b:x_fuzz > "$REPORTS/report-fuzz-3/fuzz-3.red"
is "a red run ends well itself" "" "$(REACHED="$two 1" full "$three" 3 failure)"
is "it opens one issue" "1 " "$(open)"
is "with its label" "main:red main:red" "$(cat "$HUB/label-1") $(cat "$HUB/label")"
is "and its title" "main is red: the full run of ${three:0:12} failed" "$(cat "$HUB/title-1")"
issue="$HUB/issue-1"
has "the commit" "| Commit | $three |" "$issue"
has "the run" "https://hub/o/r/actions/runs/3 (a full run)" "$issue"
has "the last green full run" "| Last green full run | $one, https://hub/o/r/actions/runs/1 |" "$issue"
# shellcheck disable=SC2016 # the backticks are Markdown
{
  has "a red job with its step" '- `test san 6`: `Build and test san shard 6`' "$issue"
  has "a test that ran out of time" '- `san: simple//a/b:c_test_results c/one: timeout after 10 s`' "$issue"
  has "a red fuzz target" '- `fuzz: simple//a/b:x_fuzz`' "$issue"
  hasnt "a quarantined test is not red" 'held' "$issue"
  hasnt "ci green is red because of the others" 'ci green' "$issue"
  has "a hostile test stands in one code span" "- \`san: simple//a/b:c_test_results c/'@everyone' #1: '</details><script>x</script> ## [error]no ::set-output name=x::y\`" "$issue"
  has "a hostile title too" "- #12 ${two:0:12} \`'@everyone' closes #1 <img src=x> ## [error]no ::error::no \$(touch $work/ran) [x](http://bad)\`" "$issue"
  has "control and direction signs are gone" "- #13 ${three:0:12} \`bidi ? bell  escape [31m red, an umlaut ?\`" "$issue"
}
is "nothing ran" no "$([ -e "$work/ran" ] && echo yes || echo no)"
quiet() { # quiet NAME FILE: outside of code spans nobody is named, nothing is HTML but the first line, and every line has whole spans
  is "$1: whole code spans" "" "$(awk '{ if (gsub(/`/, "`") % 2) print }' "$2")"
  sed -e 1d -e 's/`[^`]*`//g' "$2" > "$work/bare"
  hasnt "$1: no mention, HTML or command outside of code" '@|<|::|##\[' "$work/bare"
  hasnt "$1: only printable ASCII" '[^ -~]' "$2"
}
quiet "the hostile issue" "$issue"
hasnt "no line of the log is a command" '^ *(::|##\[)|##\[' "$work/log"
hasnt "a merge before the last green run" '#11' "$issue"
first() { grep -n -F -e "$1" "$issue" | head -n 1 | cut -d: -f1; }
is "the merge that reaches a red target stands first" yes "$([ "$(first '#12')" -lt "$(first 'The others')" ] && [ "$(first 'The others')" -lt "$(first '#13')" ] && echo yes)"

runs "1 $one success 400" "3 $three failure 200"
is "a second red" "" "$(full "$five" 4 failure)"
is "updates the same issue" "1 " "$(open)"
has "to the new commit" "| Commit | $five |" "$issue"
has "and says since when" "| Open since | $three, https://hub/o/r/actions/runs/3 |" "$issue"
is "with one line" "Still red: https://hub/o/r/actions/runs/4 at $five. The text above is new." "$(cat "$HUB/comments-1")"
has "a commit without a pull request" "- ${five:0:12} \`straight to main @somebody\`" "$issue"
has "nobody could tell which merges reach it" "could not be told" "$issue"
is "an older red run" "" "$(full "$four" 5 failure)"
has "leaves the newer text" "| Commit | $five |" "$issue"
is "an older green run" "" "$(full "$four" 6 success)"
is "closes nothing" "1 " "$(open)"
is "a red run of another branch" "" "$(full "$five" 7 failure refs/heads/agent/trial)"
is "has an issue of its own" "1 2 " "$(open)"
has "which says so" "Trial: agent/trial is red" "$HUB/title-2"
is "a green run of that branch" "" "$(full "$five" 8 success refs/heads/agent/trial)"
is "closes only that" "1 " "$(open)"
touch "$HUB/no-issues"
is "a green run that cannot read the issues is red" "exit 1" "$(full "$five" 9 success)"
rm "$HUB/no-issues"
is "a green run" "" "$(full "$five" 9 success)"
is "closes the issue" "" "$(open)"
is "with one line more" "Green again: https://hub/o/r/actions/runs/9 tested everything at $five." "$(tail -n 1 "$HUB/comments-1")"
is "a green run without an issue" "" "$(full "$five" 9 success)"

fresh
runs
jobs "test san 2|cancelled|" "fuzz-plan|failure|Gate and pinned Buck2" "checks|failure|Set up job" "fuzz 1|failure|" "fuzz passed|failure|Join fuzz passed" "ci green|failure|Every required job succeeded"
is "a run that ended on the machine" "" "$(full "$three" 3 failure)"
has "says so in the title" "ended without a verdict (no test failed)" "$HUB/title-1"
has "a job that was cut off is said to be one" "\`test san 2\`: \`ended as cancelled\` (cancelled, cut off" "$HUB/issue-1"
hasnt "fuzz passed is left out of failed jobs" "fuzz passed" "$HUB/issue-1"
has "and in the text" "This does not mean that \`main\` is red." "$HUB/issue-1"
has "and in the line that full-run.sh reads" "<!-- main-red ref=refs/heads/main sha=$three run=3 kind=machine " "$HUB/issue-1"
has "no green run is known" "none is known" "$HUB/issue-1"
hasnt "and blames no merge" 'Merges since' "$HUB/issue-1"
jobs "checks|failure|tools/wave5-check.sh" "test san 2|cancelled|"
is "a check that failed is red" "" "$(full "$three" 4 failure)"
has "in the same issue" "main is red" "$HUB/title-1"
has "and the newest merges are listed" "#12" "$HUB/issue-1"
mkdir -p "$REPORTS/report-san-6" && row fail simple//a:b_results b/c fail x > "$REPORTS/report-san-6/san-6.report"
jobs "test san 6|cancelled|"
is "a failed test in a job that was cut off is red" "" "$(full "$three" 5 failure)"
has "also there" "kind=red" "$HUB/issue-1"
fresh
is "GitHub answers nothing" "" "$(touch "$HUB/no-reports" && full "$three" 3 failure)"
is "and there is an issue all the same" "1 " "$(open)"
has "which is red" "kind=red" "$HUB/issue-1"
fresh; touch "$HUB/no-create"
is "an issue that cannot be opened makes the job red" "exit 1" "$(full "$three" 3 failure)"
fresh; runs "1 $one success 400"; jobs "test san 1|failure|Build and test"
mkdir -p "$REPORTS/report-san-1"
for ((i = 0; i < 3000; i++)); do row fail "simple//a:t${i}_results" "t/$(printf 'x%.0s' {1..150})" fail y; done > "$REPORTS/report-san-1/san-1.report"
is "three thousand red tests" "" "$(full "$three" 3 failure)"
is "still make an issue that GitHub takes" yes "$([ "$(wc -c < "$HUB/issue-1")" -lt 60000 ] && echo yes)"
has "and the number of the others" "and 2970 more" "$HUB/issue-1"
fresh; runs "1 $three success 400"; jobs "test san 1|failure|Build and test"
is "the same commit was green before" "" "$(full "$three" 3 failure)"
has "and the issue says it" "once green and once red" "$HUB/issue-1"

# --- which merges reach a red target: a stand-in Buck2 hashes the file `a` for one target and `b` for the other; `fresh` is there since #13
cat > gate/tools/buck2 << 'BUCK'
#!/usr/bin/env bash
for target; do :; done
case "$target" in *:one) file=a ;; *:two) file=b ;; *:late) [ "$(wc -l < a)" -ge 3 ] || exit 1; file=a ;; *) exit 1 ;; esac
echo "$target $(cat "$file" 2> /dev/null | sha256sum | cut -c1-32)"
BUCK
chmod +x gate/tools/buck2
reach() { printf '%s\n' "${@:3}" > "$work/targets"; "$here/main-red-reach.sh" "$1" "$2" "$work/targets" 2> "$work/said" || echo "exit $?"; }
is "a merge that changes what the target is built from" "$one 1"$'\n'"$three 1" "$(reach "$zero" "$three" "san simple//x:one")"
is "two targets" "$one 1"$'\n'"$two 1"$'\n'"$three 1" "$(reach "$zero" "$three" "san simple//x:one" "fuzz simple//x:two")"
is "a moved gate reaches every target" "$three 1"$'\n'"$four 2" "$(reach "$two" "$five" "san simple//x:one" "fuzz simple//x:two")"
is "a target that is new" "$three 1" "$(reach "$zero" "$three" "release simple//x:late")"
is "no merge reaches it" "" "$(reach "$two" "$three" "san simple//x:two")"
is "a target that Buck2 does not know" "exit 1" "$(reach "$zero" "$three" "san simple//x:gone")"
# shellcheck disable=SC2016 # not to be run
is "a target that is no target" "exit 1" "$(reach "$zero" "$three" 'san $(touch '"$work"'/ran)' "san --help" "elsewhere simple//x:one")"
is "no merge at all" "exit 1" "$(reach "$three" "$three" "san simple//x:one")"
is "too many merges" "exit 1" "$(REACH_MOST=2 reach "$zero" "$three" "san simple//x:one")"
is "it leaves no tree behind" 1 "$(git worktree list | wc -l)"
git checkout -q -- . 2> /dev/null || true

# --- what a fuzz job of a full run leaves
{ row simple//a:x 1 pass; row simple//a:x 2 'fail rc=77'; row simple//a:y 1 pass; } > "$work/out.verdicts"
row simple//a:x 3.5 > "$work/out.seconds"
"$here/fuzz-report.sh" "$work/out" "$work/left" 4 simple//a:x=1,2 simple//a:y=1 simple//a:z=1
is "the red targets by name, also one without a verdict" "simple//a:x simple//a:z" "$(paste -s -d ' ' "$work/left/fuzz-4.red")"
is "and the seconds" "$(cat "$work/out.seconds")" "$(cat "$work/left/fuzz-4.seconds")"
printf '%s\t%s\t%s\t%s\t%s\n' simple//a:x 1 pass ordinary 15000 simple//a:x 1 'fail rc=77' long 2000 simple//a:y 1 'fail rc=77' ordinary 15000 simple//a:y 1 pass long 2000 simple//a:w 1 pass ordinary 15000 simple//a:w 1 pass long 2000 > "$work/out.verdicts"
"$here/fuzz-report.sh" "$work/out" "$work/left" 5 simple//a:x=1 simple//a:x=1@2000+long simple//a:y=1 simple//a:y=1@2000+long simple//a:w=1 simple//a:w=1@2000+long
is "a failure in either kind names the target once" "simple//a:x simple//a:y" "$(paste -s -d ' ' "$work/left/fuzz-5.red")"
{
  printf '%s\t%s\t%s\t%s\t%s\n' \
    simple//a:wt 1 pass ordinary 1000 \
    simple//a:wtl 1 pass long 1000 \
    simple//a:ws 2 pass ordinary 15000 \
    simple//a:dup 1 pass ordinary 15000 \
    simple//a:dup 1 pass ordinary 15000 \
    simple//a:dupf 1 pass ordinary 15000 \
    simple//a:dupf 1 'fail rc=77' ordinary 15000 \
    simple//a:at 1 pass ordinary 4000 \
    simple//a:ok 1 pass ordinary 15000 \
    simple//a:ok 1 pass long 2000
} > "$work/out.verdicts"
"$here/fuzz-report.sh" "$work/out" "$work/left" 6 \
  simple//a:wt=1 simple//a:wtl=1@2000+long simple//a:ws=1 simple//a:dup=1 simple//a:dupf=1 simple//a:at=1@5000 simple//a:ok=1 simple//a:ok=1@2000+long
is "wrong tries, wrong seed, or doubled line makes target red" \
  "simple//a:at simple//a:dup simple//a:dupf simple//a:ws simple//a:wt simple//a:wtl" \
  "$(paste -s -d ' ' "$work/left/fuzz-6.red")"
rm -r "$work/left" && : > "$work/out.verdicts" && rm "$work/out.seconds"
"$here/fuzz-report.sh" "$work/out" "$work/left" 4 simple//a:x=20261224
is "a build that broke names no target" "" "$(ls "$work/left")"
table() { { row simple//a:x 10; row simple//a:gone 7; } > "$work/table"; }
table; row simple//a:x 20 > "$work/m1"; row simple//a:new 5 > "$work/m2"; echo broken > "$work/m3"
is "half old, half new; a broken file is left out" "$(row simple//a:gone 7; row simple//a:new 5.0; row simple//a:x 15.0)" \
  "$("$here/fuzz-seconds.sh" join "$work/table" "$work/new" "$work"/m? "$work/none" > /dev/null; cat "$work/new")"
is "nothing measured makes no table" "exit 1" "$("$here/fuzz-seconds.sh" join "$work/table" "$work/never" "$work/m3" > /dev/null || echo "exit $?")"
{ echo "# mix ordinary=15000 long=2000"; row simple//a:x 4.0; } > "$work/mm1"
{ echo "# mix ordinary=15000 long=2000"; row simple//a:new 2.0; } > "$work/mm2"
is "a mix mismatch takes the new seconds whole" "$(echo "# mix ordinary=15000 long=2000"; row simple//a:gone 7; row simple//a:new 2.0; row simple//a:x 4.0)" \
  "$("$here/fuzz-seconds.sh" join "$work/table" "$work/newmix" "$work/mm1" "$work/mm2" "$work/m1" > /dev/null; cat "$work/newmix")"
{ echo "# mix ordinary=15000 long=2000"; row simple//a:x 8.0; } > "$work/mm3"
is "matching mix headers blend half old, half new" "$(echo "# mix ordinary=15000 long=2000"; row simple//a:gone 7; row simple//a:new 2.0; row simple//a:x 6.0)" \
  "$("$here/fuzz-seconds.sh" join "$work/newmix" "$work/blended" "$work/mm3" > /dev/null; cat "$work/blended")"
echo "# mix ordinary=15000 long=2000" > "$work/hdr_only"
is "a header-only file is left out" "exit 1" "$("$here/fuzz-seconds.sh" join "$work/table" "$work/never" "$work/hdr_only" > /dev/null || echo "exit $?")"
zip() { "$here/zip-one.sh" "$HUB/$1" fuzz-seconds.tsv; }
artifact() { echo "{\"expired\": $4, \"archive_download_url\": \"https://zip/$1\", \"workflow_run\": {\"head_branch\": \"$2\", \"repository_id\": 1, \"head_repository_id\": $3}}"; }
fetched() { table; "$here/fuzz-seconds.sh" fetch "$work/table" > "$work/said"; cat "$work/table"; }
same="$(row simple//a:x 10; row simple//a:gone 7)"
is "no answer leaves the committed table" "$same" "$(fetched)"
row simple//a:x 30 | zip good; row simple//a:x 1 | zip foreign; echo broken | zip torn
{ artifact foreign main 2 false; artifact foreign side 1 false; artifact foreign main 1 true; artifact torn main 1 false; artifact lost main 1 false; } | jq -s '{artifacts: .}' > "$HUB/artifacts"
is "nor does that of a fork, a branch, or a broken one" "$same" "$(fetched)"
{ artifact torn main 1 false; artifact good main 1 false; } | jq -s '{artifacts: .}' > "$HUB/artifacts"
is "main's table goes over the committed one" "$(row simple//a:gone 7; row simple//a:x 30)" "$(fetched)"
{ echo "# mix ordinary=15000 long=2000"; row simple//a:x 12.0; } | zip mixgood
{ artifact mixgood main 1 false; } | jq -s '{artifacts: .}' > "$HUB/artifacts"
is "fetch accepts new mix header over legacy table" "$(echo "# mix ordinary=15000 long=2000"; row simple//a:gone 7; row simple//a:x 12.0)" "$(fetched)"
{ artifact good main 1 false; } | jq -s '{artifacts: .}' > "$HUB/artifacts"
cp "$work/newmix" "$work/table"
"$here/fuzz-seconds.sh" fetch "$work/table" > "$work/said"
is "fetch skips legacy artifact when table already has mix header" "$(cat "$work/newmix")" "$(cat "$work/table")"

# --- the workflows
for name in ci main-full; do awk -f "$here/yaml.awk" "$here/../workflows/$name.yml" > "$work/$name.json" || bad=1; done
cat > "$work/rules.jq" << 'JQ'
def there: if . == null then error("a part of the workflow is missing") else . end;
def want($right; $words): if $right then empty else "main-red-test: \($words)" end;
def full: "github.event_name == 'schedule' || inputs.full";
.jobs as $jobs | $jobs["main-red"] as $red | $clock[0].jobs.due as $due | . as $ci |
want($red.if == "${{ !cancelled() && (" + full + ") }}"; "main red must run after the nightly and a full run only, never after a pull request, a merge group or a push"),
want($red.needs == "ci-green"; "main red must judge by ci green"),
want($red.permissions == {contents: "read", actions: "read", issues: "write"}; "main red needs these permissions and no other"),
want(($red.steps[0].with | has("ref") | not) and $red.steps[0].with["persist-credentials"] == false; "main red must check out the commit of its run, without the token"),
want(([$red.steps[] | .run // "" | contains(".github/ci/main-red.sh")] == [$red.steps[] | .env // {} | has("GH_TOKEN")]) and ($red.env | there | has("GH_TOKEN") | not);
  "only main-red.sh gets the token"),
want($jobs["ci-green"].needs | there | index("main-red") | not; "ci green must not wait for main red"),
([$jobs | to_entries[] | select((.value.permissions // {}).issues == "write") | .key] | sort) as $writers |
want($writers == ["deploy", "deploy-again", "deploy-fallback", "main-red"] and .permissions == {contents: "read"}; "only main red and the deploy jobs may write issues, not \($writers)"),
want($ci["run-name"] | contains("&& 'full run' ||"); "a full run must be named full run (full-runs.sh)"),
want(($ci.concurrency.group | contains("inputs.full && format('full-{0}', github.ref)")) and $ci.concurrency["cancel-in-progress"] == "${{ github.event_name == 'pull_request' }}";
  "one full run of a branch at a time, and none cancels another"),
($jobs.release.steps[] | select((.uses // "" | contains("attest") or contains("upload-artifact")) or (.run // "" | contains("sigstore")))
  | want(.if == "${{ !inputs.full }}"; "a full run must neither attest nor publish clubd")),
("promote", "deploy", "deploy-fallback" | . as $name
  | want($jobs[$name].if | contains("github.event_name == 'push' && github.ref == 'refs/heads/main'"); "\($name) must run on a push to main only")),
want($jobs.timings.if | contains("inputs.full"); "a full run must refresh the times"),
([($jobs["fuzz-plan"].steps[].env // {} | select(has("NIGHTLY")) | .NIGHTLY), ($jobs.fuzz.steps[].env // {} | select(has("FUZZ_NAMES_ONLY")) | .FUZZ_NAMES_ONLY)] | map(tostring)) as $seeds |
want(($seeds | length) == 2 and ($seeds | any(contains("full")) | not); "a full run must use seed 1 and show its reports"),
want($ci.on.schedule == [{cron: "37 2 * * *"}]; "ci.yml has one schedule, the nightly"),
want($due.if == "github.ref == 'refs/heads/main' && (vars.CI_FULL_ON_MAIN == 'on' || github.event_name == 'workflow_dispatch')";
  "the clock must wait for CI_FULL_ON_MAIN=on, but for a run by hand"),
want(($clock[0].on | keys) == ["push", "schedule", "workflow_dispatch"] and $clock[0].on.push == {branches: ["main"]}; "the clock must ask on a push to main, by schedule and by hand"),
want($clock[0].on.schedule | all(.cron | startswith("0 ") | not); "the clock must not tick at the full hour"),
want($due.permissions == {contents: "read", actions: "write", issues: "read"} and ($clock[0].jobs | keys) == ["due"]; "the clock has one job, which may start runs and write nothing else"),
want($due.steps[1].run == ".github/ci/guard.sh" and $due.steps[-1].run == ".github/ci/full-run.sh"; "the clock must begin with guard.sh and run full-run.sh"),
(["main red", $red], ["the clock", $due] | .[0] as $name | want(.[1].concurrency.group | startswith("rb-pr-"); "\($name) must take a place of the pull requests"))
JQ
jq -r --slurpfile clock "$work/main-full.json" -f "$work/rules.jq" "$work/ci.json" > "$work/wrong" || bad=1
if [ -s "$work/wrong" ]; then cat "$work/wrong"; bad=1; fi
[ "$bad" = 0 ] || exit 1
echo "main-red-test: $n of $n cases and the workflows ok"
