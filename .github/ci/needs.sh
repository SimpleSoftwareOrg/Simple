#!/usr/bin/env bash
# .github/ci/needs.sh EVENT TESTED NEEDS [UNREACHED [WAY]]: the jobs `ci green` requires, from NEEDS (the JSON of its `needs`), on stdout. Every job must
# have succeeded, except: clubd's release, release-twin and reproducible may be skipped outside merge groups (they run in merge groups,
# pushes and manual runs, not for pull requests); facts and mutants may be skipped everywhere but in a run of everything (the nightly and manual runs); test, fuzz-plan and fuzz may be skipped only on a push with TESTED true (plan's
# tested.sh: this push to main carries exactly the commit a merge group already passed `ci green` on), or on a
# pull request that did not run them (UNREACHED, from plan: `test`, `fuzz` or both: the changes reach none, or a quick check, way.sh), or in a merge
# group that plan let test only what it reaches (WAY is `selected`) and that reaches none (UNREACHED again). The four checks
# jobs may be skipped only on a pull request that left everything to the merge queue (WAY is `queue`), never in a merge group. Checked by needs-check.sh.
set -euo pipefail
event="$1" tested="$2" needs="$3" unreached="${4:-}" way="${5:-}"
jq -c --arg event "$event" --arg tested "$tested" --arg unreached "$unreached" --arg way "$way" '($unreached | split(" ")) as $none | with_entries(select(
    (.value.result == "skipped"
      and (((.key == "facts" or .key == "mutants") and $event != "schedule" and $event != "workflow_dispatch")
        or ($event != "merge_group" and (.key | test("^(release|release-twin|reproducible)$")))
        or ($event == "push" and $tested == "true" and (.key | test("^(test|fuzz-plan|fuzz)$")))
        or ($event == "pull_request" and $way == "queue" and (.key | test("^checks(-debt|-git|-tools)?$")))
        or (($event == "pull_request" or ($event == "merge_group" and $way == "selected")) and ((.key | if . == "fuzz-plan" then "fuzz" else . end) as $job | ($job == "test" or $job == "fuzz") and ($none | index($job)))))) | not))' <<< "$needs"
