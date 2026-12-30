#!/usr/bin/env bash
# .github/ci/timings.sh MODE ACTIONS [PATTERNS-FILE]: the seconds of action wall time per package of Simple in ACTIONS (the action-end events test.sh
# keeps), as lines "MODE<TAB>PACKAGE<TAB>SECONDS" for plan.sh, and those of the run of each test, which its package's seconds hold too, as
# lines "MODE<TAB>PACKAGE:TEST<TAB>SECONDS". Actions of other cells (the gate, the toolchains) are left out.
# PATTERNS-FILE has the targets and packages the job was to test ("simple//a: simple//b:c ...", which can be too long for an argument):
# only their packages count then. The job also builds what they need of others, a library without its tests; in a run of a selection no other job builds the whole of such a package, and timings-join.sh would
# take the seconds of the library for those of the package.
set -euo pipefail
jq -r '.Event.data.SpanEnd.data.ActionExecution | select(.key.owner.TargetLabel != null)
  | [.key.owner.TargetLabel.label.package, (.key.owner.TargetLabel.label.name // "" | split(" ")[0] // ""), (.name.category // ""), (.wall_time_us // 0)] | @tsv' "$2" \
  | awk -F'\t' -v mode="$1" '
    input == "asked" { if (sub(/^simple\/\//, "")) { sub(/:.*/, ""); asked[$0] = 1; some = 1 } next }
    $1 !~ /^simple\/\// { next }
    { sub(/^simple\/\//, "", $1) }
    some && !($1 in asked) { next }
    { us[$1] += $4 }
    $3 == "ctest_results" && $2 ~ /._results$/ { ran[$1 ":" substr($2, 1, length($2) - 8)] += $4 }
    END {
      for (p in us) printf "%s\t%s\t%.1f\n", mode, p, us[p] / 1e6
      for (t in ran) printf "%s\t%s\t%.1f\n", mode, t, ran[t] / 1e6
    }' input=asked <(tr ' ' '\n' < "${3:-/dev/null}") input=actions - | sort
