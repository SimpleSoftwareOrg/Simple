#!/usr/bin/env bash
# .github/ci/needs.sh EVENT TESTED NEEDS: the jobs `ci green` requires, from NEEDS (the JSON of its `needs`), on stdout. Every job must
# have succeeded, except: clubd's release, release-twin and reproducible may be skipped outside merge groups (they run in merge groups,
# pushes and manual runs, not for pull requests); test, fuzz-plan and fuzz may be skipped only on a push with TESTED true (plan's
# tested.sh: this push to main carries exactly the commit a merge group already passed `ci green` on). Checked by needs-check.sh.
set -euo pipefail
event="$1" tested="$2" needs="$3"
jq -c --arg event "$event" --arg tested "$tested" 'with_entries(select(
    (.value.result == "skipped"
      and (($event != "merge_group" and (.key | test("^(release|release-twin|reproducible)$")))
        or ($event == "push" and $tested == "true" and (.key | test("^(test|fuzz-plan|fuzz)$"))))) | not))' <<< "$needs"
