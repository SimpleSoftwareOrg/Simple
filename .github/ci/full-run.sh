#!/usr/bin/env bash
# .github/ci/full-run.sh: starts a full run of main (ci.yml with the input `full`) when one is due, and says why or why not. One is due when main has moved
# since the last full run that ended green or red, at least 3 hours (FULL_EVERY seconds) after the last one was started, however that ended, and never while
# one is going. A last run that ended on the machine (main-red.sh: no test failed) judged nothing, so the same commit is due again. When GitHub
# does not answer, or not with what it should, the run is started: one too many costs places, one too few hides a red main. ci.yml lets one full run go
# at a time, and no newer one cancels it. Exits 1 when the run could not be started. GH_TOKEN with actions: write, issues: read. A test hands in FULL_RUN_NOW, the seconds since 1970.
# Called by main-full.yml, tested by main-red-test.sh.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
every="${FULL_EVERY:-10800}"
known() { "$here/full-runs.sh" main; }
no() { echo "full-run: not started: $1" | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"; exit 0; }
due() { # due: why a run is to be started; ends the script when none is
  local head runs created run commit end age issues
  head="$(gh api "repos/$repo/commits/main" --jq .sha 2> /dev/null)" && [[ "$head" =~ ^[0-9a-f]{40}$ ]] || { why="main's head could not be read"; return; }
  runs="$(known)" || { why="the full runs until now could not be read"; return; }
  [ -n "$runs" ] || { why="there was none yet"; return; }
  run="$(awk '$4 == "going" { print $2; exit }' <<< "$runs")"
  [ -z "$run" ] || no "full run $run is still going"
  read -r created run commit end <<< "$runs"
  age=$((${FULL_RUN_NOW:-$(date -u +%s)} - $(date -u -d "$created" +%s)))
  [ "$age" -ge "$every" ] || no "full run $run was started $((age / 60)) minutes ago, the next one comes $((every / 60)) minutes after it"
  read -r created run commit end < <(awk '$4 == "success" || $4 == "failure"' <<< "$runs") || { why="none has ended green or red yet"; return; }
  if [ "$commit" != "$head" ]; then why="main moved since full run $run ($end)"; return; fi
  issues="$(gh issue list -R "$repo" --label main:red --state open --limit 20 --json body --jq '.[].body' 2> /dev/null)" || issues=""
  if [ "$end" = failure ] && grep -q -F "<!-- main-red ref=refs/heads/main sha=$head run=$run kind=machine " <<< "$issues"; then
    why="full run $run of this commit ended on the machine, no test failed"
    return
  fi
  no "main has not moved since full run $run ($end)"
}
due
before="$(known 2> /dev/null | awk '{ print $2 }')" || before=""
gh workflow run ci.yml -R "$repo" --ref main -f full=true > /dev/null || { echo "full-run: a full run is due ($why), but GitHub did not start it" >&2; exit 1; }
echo "full-run: started: $why" | tee -a "${GITHUB_STEP_SUMMARY:-/dev/null}"
# GitHub lists a run a few seconds after it was started. The next tick must see it, so this one ends only then.
for wait in 2 3 5 10 10 0; do
  new="$(known 2> /dev/null | awk '{ print $2 }' | grep -vxF -e "$before" | sed -n 1p)" || new=""
  if [ -n "$new" ]; then echo "full-run: ${GITHUB_SERVER_URL:-https://github.com}/$repo/actions/runs/$new"; exit 0; fi
  sleep "$wait"
done
echo "full-run: GitHub does not list the new run yet"
