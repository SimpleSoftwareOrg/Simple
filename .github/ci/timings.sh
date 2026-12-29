#!/usr/bin/env bash
# .github/ci/timings.sh MODE ACTIONS: the seconds of action wall time per package of Simple in ACTIONS (the action-end events test.sh
# keeps), as lines "MODE<TAB>PACKAGE<TAB>SECONDS" for plan.sh, and those of the run of each test, which its package's seconds hold too, as
# lines "MODE<TAB>PACKAGE:TEST<TAB>SECONDS". Actions of other cells (the gate, the toolchains) are left out.
set -euo pipefail
jq -r '.Event.data.SpanEnd.data.ActionExecution | select(.key.owner.TargetLabel != null)
  | [.key.owner.TargetLabel.label.package, (.key.owner.TargetLabel.label.name // "" | split(" ")[0] // ""), (.name.category // ""), (.wall_time_us // 0)] | @tsv' "$2" \
  | awk -F'\t' -v mode="$1" '
    $1 !~ /^simple\/\// { next }
    { sub(/^simple\/\//, "", $1); us[$1] += $4 }
    $3 == "ctest_results" && $2 ~ /._results$/ { ran[$1 ":" substr($2, 1, length($2) - 8)] += $4 }
    END {
      for (p in us) printf "%s\t%s\t%.1f\n", mode, p, us[p] / 1e6
      for (t in ran) printf "%s\t%s\t%.1f\n", mode, t, ran[t] / 1e6
    }' | sort
