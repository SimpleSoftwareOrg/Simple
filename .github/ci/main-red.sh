#!/usr/bin/env bash
# .github/ci/main-red.sh find|write DIR: the issue `main:red`, after a full run (docs/ci.md, "When main is red"). There is one open issue for a branch at most.
#   find   reads into DIR what this run says: `verdict` (green; red; or machine: every job that failed did so before or beside its tests, or was cut off),
#          `jobs` and `tests` (what failed), `targets` (the red targets, for main-red-reach.sh) and `green` (the last green full run before it: COMMIT RUN)
#   write  opens or updates the issue, with the merges since `green`, first those that DIR/reached names (main-red-reach.sh); a green run closes it.
#          An issue about a later commit than this run's stays as it is.
# The issue of a branch that is not main says that it is a trial, and only a run of that branch touches it. This repository is public, and what tests,
# titles and commits say was written by anybody: `clean` keeps only printable ASCII without backticks, and all of it goes into code spans, where GitHub
# makes no mention, link or HTML of it. The names of red fuzz targets of the nightly are said, never its seed (ci.yml, FUZZ_NAMES_ONLY).
# Environment: GREEN (the result of `ci green`), EVENT, REF, SHA, RUN, ATTEMPT, GH_TOKEN (find: actions: read; write: issues: write).
# Needs git with the history of SHA. Tested by main-red-test.sh.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[ $# = 2 ] || { echo "usage: .github/ci/main-red.sh find|write DIR" >&2; exit 2; }
dir="$2"
repo="${GITHUB_REPOSITORY:-SimpleSoftwareOrg/Simple}"
url="${GITHUB_SERVER_URL:-https://github.com}/$repo"
branch="${REF#refs/heads/}"
[[ "$SHA" =~ ^[0-9a-f]{40}$ && "$RUN" =~ ^[0-9]+$ && "$REF" =~ ^refs/heads/[A-Za-z0-9._/-]+$ ]] || { echo "main-red: no commit, run or branch" >&2; exit 2; }
label=main:red
most_tests=30 most_merges=60

clean() { # standard input as one line each of printable ASCII, without backticks and workflow commands, 160 characters at most
  { iconv -c -f UTF-8 -t ASCII//TRANSLIT || true; } | tr '\011`' " '" | tr -cd '\012\040-\176' | sed -E -e 's/##\[/## [/g' -e 's/^ +//; s/ +$//' | cut -c 1-160 | sed 's/^$/-/'
}
again() { # again COMMAND...: up to 3 tries, since GitHub sometimes does not answer
  local try
  for try in 1 2 3; do "$@" && return 0; sleep "$((try * ${RED_WAIT:-5}))"; done
  return 1
}

find_() {
  local list failed file mode target id status reason known=""
  mkdir -p "$dir"
  : > "$dir/jobs"; : > "$dir/tests"; : > "$dir/targets"; : > "$dir/green"; : > "$dir/fuzz-red"; : > "$dir/reused"
  if [ "$GREEN" = success ]; then echo green > "$dir/verdict"; echo "main-red: this full run is green"; return; fi
  # "NAME<TAB>machine|job<TAB>STEP" of each job that failed or was cut off. A step before the tests is the machine's: the runner, a checkout, a download, the gate.
  jobs_() { gh api "repos/$repo/actions/runs/$RUN/attempts/${ATTEMPT:-1}/jobs?per_page=100" 2> /dev/null > "$dir/jobs.json" && jq -e '.jobs | type == "array"' "$dir/jobs.json" > /dev/null 2>&1; }
  failed=""
  if again jobs_; then
    failed="$(jq -r '.jobs[] | select(.conclusion != null and .conclusion != "success" and .conclusion != "skipped")
      | select(.name | test("^(timings|main red|fuzz passed)$") | not)
      | [.steps[]? | select(.conclusion != "success" and .conclusion != "skipped" and .conclusion != null) | .name] as $steps
      | [.name, (if .conclusion != "failure" or ($steps | length) == 0 or ($steps | all(test("^(Set up job|Standard free runner|Gate|Run actions/|Post |Complete job)")))
          then "machine" else "job" end), ($steps[0] // ("ended as " + .conclusion))] | map(gsub("[\t\n\r]"; " ")) | join("\t")' "$dir/jobs.json" 2> /dev/null)" || failed=""
  fi
  # `ci green` is red because of the others; it is named when it is red alone.
  if [ "$(grep -c . <<< "$failed" || true)" -gt 1 ]; then failed="$(grep -v -P '^ci green\t' <<< "$failed")"; fi
  if [ -z "$failed" ]; then echo red > "$dir/verdict"
  else
    clean <<< "$(tr '\t' '\001' <<< "$failed" | sed 's/\o001/ | /g')" > "$dir/jobs"
    if grep -q -P '\tjob\t' <<< "$failed"; then echo red > "$dir/verdict"; else echo machine > "$dir/verdict"; fi
  fi
  reports_() { rm -rf "$dir/reports" && gh run download "$RUN" -R "$repo" -p 'report-*' -D "$dir/reports" > /dev/null 2>&1; }
  again reports_ || echo "main-red: the reports of this run could not be read"
  # The names of the files say the mode and the shard (ci.yml's "Report and timings", fuzz-report.sh).
  while IFS= read -r file; do
    mode="$(basename "$file")"
    case "$mode" in
      release-*.report | san-*.report)
        mode="${mode%%-*}"
        while IFS=$'\t' read -r known target id status reason; do
          [ "$known" = fail ] || continue
          printf '%s %s\n' "$mode" "$target" >> "$dir/targets"
          printf '%s: %s %s: %s\n' "$mode" "$target" "$id" "${reason:-$status}" | clean >> "$dir/tests"
        done < "$file" ;;
      fuzz-*.red)
        cat "$file" >> "$dir/fuzz-red"
        sed 's/^/fuzz /' "$file" >> "$dir/targets"
        sed 's/^/fuzz: /' "$file" | clean >> "$dir/tests" ;;
      fuzz-*.reused)
        awk '{ sum += $1 } END { print sum + 0 }' "$file" >> "$dir/reused" ;;
    esac
  done < <(find "$dir/reports" -type f 2> /dev/null | sort)
  sort -u -o "$dir/targets" "$dir/targets"
  sort -u -o "$dir/fuzz-red" "$dir/fuzz-red"
  reused_total="$(awk '{ sum += $1 } END { print sum + 0 }' "$dir/reused")"
  printf '%s\n' "$reused_total" > "$dir/reused"
  [ ! -s "$dir/tests" ] || echo red > "$dir/verdict"
  # The newest green full run whose commit this one holds.
  local run commit end
  while read -r _ run commit end; do
    if [ "$end" = success ] && git merge-base --is-ancestor "$commit" "$SHA" 2> /dev/null; then echo "$commit $run" > "$dir/green"; break; fi
  done < <("$here/full-runs.sh" "$branch" || true)
  local extra=""
  [ "$reused_total" = 0 ] || extra=", $reused_total passed before"
  echo "main-red: $(cat "$dir/verdict"), $(wc -l < "$dir/jobs") jobs, $(wc -l < "$dir/tests") tests$extra"
}

merges() { # the merges since the last green full run, those that reach a red target first
  local green="" commit subject title number line reach=0 rest=0 count
  read -r green _ < "$dir/green" || true
  if [ -z "$green" ]; then
    echo "No green full run is known before this one. The newest merges:"
    git log --first-parent -n 20 --format=%H "$SHA" > "$dir/merges"
  else git rev-list --first-parent "$green..$SHA" > "$dir/merges"; fi
  : > "$dir/first"; : > "$dir/rest"
  count="$(wc -l < "$dir/merges")"
  while read -r commit; do
    subject="$(git log -1 --format=%s "$commit")"
    title="$subject" number=""
    if [[ "$subject" =~ ^Merge\ pull\ request\ #([0-9]{1,9})\ from\  ]]; then
      number="#${BASH_REMATCH[1]} "
      title="$(git log -1 --format=%b "$commit" | sed -n '/[^ ]/{p;q}')"
    fi
    line="- $number${commit:0:12} \`$(clean <<< "$title")\`"
    if grep -q "^$commit " "$dir/reached" 2> /dev/null; then echo "$line" >> "$dir/first"; reach=$((reach + 1)); else echo "$line" >> "$dir/rest"; rest=$((rest + 1)); fi
  done < <(head -n "$most_merges" "$dir/merges")
  if [ "$count" = 0 ]; then echo "None: the last green full run tested this very commit, so the same tree is once green and once red."; return; fi
  if [ "$reach" != 0 ]; then
    echo "These change something that a red target is built from (Buck2's target hashes), so look here first:"; echo; cat "$dir/first"
    [ "$rest" = 0 ] || { echo; echo "The others do not reach the red targets that were asked for (8 at most):"; }
  elif [ -e "$dir/reached" ]; then echo "None of them changes what the red targets that were asked for (8 at most) are built from: think of a test that is not always green, or of the machine."
  elif [ -n "$green" ]; then echo "Which of them reach what is red could not be told (no red target, or Buck2 did not answer)."; fi
  [ "$rest" = 0 ] || { echo; cat "$dir/rest"; }
  [ "$count" -le "$most_merges" ] || { echo; echo "... and $((count - most_merges)) older ones."; }
}

body() { # body VERDICT SINCE SINCE_RUN: the text of the issue
  local green="" run="" kind="a full run"
  [ "$EVENT" != schedule ] || kind="the nightly"
  read -r green run < "$dir/green" || true
  echo "<!-- main-red ref=$REF sha=$SHA run=$RUN kind=$1 since=$2 since_run=$3 -->"
  if [ "$REF" != refs/heads/main ]; then echo "**A trial on the branch \`$branch\`. It says nothing about \`main\`.**"; echo; fi
  if [ "$1" = machine ]; then echo "The run of everything on \`$branch\` ended without a verdict: no test failed, but a job lost its machine, could not download something, was cancelled or ran out of time. **This does not mean that \`$branch\` is red.** The next full run tests the same commit again. If it ends like this again, it is not chance."
  else echo "The run of everything on \`$branch\` is red. [docs/ci.md, \"When main is red\"]($url/blob/main/docs/ci.md#when-main-is-red) says what to do."; fi
  printf '\n| | |\n|---|---|\n| Commit | %s |\n| Run | %s/actions/runs/%s (%s) |\n' "$SHA" "$url" "$RUN" "$kind"
  [ "$3" = "$RUN" ] || printf '| Open since | %s, %s/actions/runs/%s |\n' "$2" "$url" "$3"
  if [ -n "$green" ]; then printf '| Last green full run | %s, %s/actions/runs/%s |\n' "$green" "$url" "$run"; else printf '| Last green full run | none is known |\n'; fi
  local reused_total=0
  [ ! -s "$dir/reused" ] || reused_total="$(cat "$dir/reused" 2> /dev/null || echo 0)"
  [ "$reused_total" = 0 ] || printf '| Fuzz passed before | %s runs |\n' "$reused_total"
  printf '\n### What failed\n\n'
  if [ -s "$dir/jobs" ]; then head -n 40 "$dir/jobs" | sed -E -e 's/^(.*) \| job \| (.*)$/- `\1`: `\2`/;t' -e 's/^(.*) \| machine \| (.*)$/- `\1`: `\2` (cancelled, cut off or failed before its tests: probably the machine)/;t' -e 's/.*/- `&`/'; else echo "GitHub did not say which jobs failed: see the run."; fi
  if [ -s "$dir/tests" ]; then
    printf '\nTests:\n\n'
    head -n "$most_tests" "$dir/tests" | sed 's/.*/- `&`/'
    [ "$(wc -l < "$dir/tests")" -le "$most_tests" ] || echo "- and $(($(wc -l < "$dir/tests") - most_tests)) more: see the run"
  elif [ "$1" = red ]; then printf '\nNo report names a failed test: a check, a build that broke, or a download inside a build. The log of the job says which.\n'; fi
  if [ "$1" = red ]; then printf '\n### Merges since the last green full run\n\n'; merges; fi
}

open_issues() { # "NUMBER SHA SINCE SINCE_RUN" of each open issue of this branch, the oldest first
  local list
  list="$(gh issue list -R "$repo" --label "$label" --state open --limit 50 --json number,body 2> /dev/null)" || return 1
  jq -r --arg ref "$REF" 'sort_by(.number)[] | . as $issue | ((.body // "") | split("\n")[0] // "" | rtrimstr("\r")
    | capture("^<!-- main-red ref=(?<ref>[^ ]+) sha=(?<sha>[0-9a-f]{40}) run=[0-9]+ kind=[a-z]+ since=(?<since>[0-9a-f]{40}) since_run=(?<run>[0-9]+) -->$")?)
    | select(.ref == $ref) | "\($issue.number) \(.sha) \(.since) \(.run)"' <<< "$list" 2> /dev/null
}
newer() { [ "$1" != "$SHA" ] && git merge-base --is-ancestor "$SHA" "$1" 2> /dev/null; } # newer COMMIT: it holds this run's commit and more

nightly_fuzz_issues() { # one open issue per red nightly fuzz target; comments on later nights; never closes; no seed or input
  local fuzz_label=fuzz:nightly list target safe_target number title file="$dir/fuzz-body.md"
  [ "$EVENT" = schedule ] && [ -s "$dir/fuzz-red" ] || return 0
  if ! list="$(again gh issue list -R "$repo" --label "$fuzz_label" --state open --limit 1000 --json number,body 2> /dev/null)" ||
    ! jq -e 'type == "array"' <<< "$list" > /dev/null 2>&1; then
    echo "main-red: open $fuzz_label issues could not be read; none updated" >&2
    return 0
  fi
  gh label create "$fuzz_label" -R "$repo" --color D93F0B --description "A nightly fuzz run failed for this target" > /dev/null 2>&1 || true
  while IFS= read -r target; do
    if [[ ! "$target" =~ ^simple//[A-Za-z0-9/._-]+:[A-Za-z0-9/._-]+$ ]]; then
      echo "main-red: left out invalid nightly fuzz target: $(clean <<< "$target")" >&2
      continue
    fi
    safe_target="$(clean <<< "$target")"
    number="$(jq -r --arg target "$target" --arg ref "$REF" '
      sort_by(.number)[] | . as $issue | ((.body // "") | split("\n")[0] // "" | rtrimstr("\r")) as $hdr
      | select($hdr == ("<!-- fuzz-red target=" + $target + " ref=" + $ref + " -->")) | $issue.number' <<< "$list" 2> /dev/null | head -n 1)"
    if [ -n "$number" ]; then
      if again gh issue comment "$number" -R "$repo" --body "Still red on nightly run $url/actions/runs/$RUN at $SHA." > /dev/null; then
        echo "main-red: commented nightly fuzz issue #$number for $safe_target"
      else
        echo "main-red: could not comment nightly fuzz issue #$number for $safe_target" >&2
      fi
    else
      title="Nightly fuzz failed: $safe_target"
      [ "$REF" = refs/heads/main ] || title="Trial: $title"
      {
        printf '<!-- fuzz-red target=%s ref=%s -->\n' "$target" "$REF"
        printf 'The nightly fuzz run failed for `%s` on `%s`.\n\n' "$safe_target" "$branch"
        printf 'First seen: %s, %s/actions/runs/%s\n\n' "$SHA" "$url" "$RUN"
        echo "No seed or input details are included because this repository is public. It blocks no merge."
      } > "$file"
      again gh issue create -R "$repo" --label "$fuzz_label" --title "$title" --body-file "$file" > /dev/null ||
        echo "main-red: could not open nightly fuzz issue for $safe_target" >&2
    fi
  done < "$dir/fuzz-red"
}

write_() {
  local verdict known number sha since since_run title short="${SHA:0:12}" file="$dir/body.md" at rc=0
  verdict="$(cat "$dir/verdict" 2> /dev/null)" || verdict=red
  if ! known="$(again open_issues)"; then
    [ "$verdict" != green ] || { echo "main-red: the open issues could not be read, so none is closed" >&2; exit 1; }
    echo "main-red: the open issues could not be read; this may open a second one" >&2; known=""
  fi
  if [ "$verdict" = green ]; then
    while read -r number sha since since_run; do
      [ -n "$number" ] || continue
      if newer "$sha"; then echo "main-red: issue #$number is about a later commit than this green run: left open"; continue; fi
      again gh issue close "$number" -R "$repo" --comment "Green again: $url/actions/runs/$RUN tested everything at $SHA." > /dev/null || exit 1
      echo "main-red: closed issue #$number"
    done <<< "$known"
    return
  fi
  read -r number sha since since_run <<< "$known" || true
  if [ -n "$number" ] && newer "$sha"; then echo "main-red: issue #$number is already about a later commit than this run: left as it is"; return; fi
  body "$verdict" "${since:-$SHA}" "${since_run:-$RUN}" > "$file"
  # The same text in the job's log and summary; no line of it can be a workflow command.
  sed 's/^/  | /' "$file"
  sed 1d "$file" >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
  title="$branch is red: the full run of $short failed"
  [ "$verdict" != machine ] || title="The full run of $branch at $short ended without a verdict (no test failed)"
  [ "$REF" = refs/heads/main ] || title="Trial: $title"
  if [ -n "$number" ]; then
    if again gh issue edit "$number" -R "$repo" --title "$title" --body-file "$file" > /dev/null; then
      at="Still red"; [ "$verdict" != machine ] || at="Without a verdict"
      gh issue comment "$number" -R "$repo" --body "$at: $url/actions/runs/$RUN at $SHA. The text above is new." > /dev/null || true
      echo "main-red: updated issue #$number"
    else
      echo "main-red: could not update issue #$number" >&2
      rc=1
    fi
  else
    gh label create "$label" -R "$repo" --color B60205 --description "A run of everything on main failed" > /dev/null 2>&1 || true
    if again gh issue create -R "$repo" --label "$label" --title "$title" --body-file "$file" > /dev/null; then
      echo "main-red: opened an issue"
    else
      echo "main-red: could not open the issue" >&2
      rc=1
    fi
  fi
  nightly_fuzz_issues
  return "$rc"
}

case "$1" in find) find_ ;; write) write_ ;; *) exit 2 ;; esac
