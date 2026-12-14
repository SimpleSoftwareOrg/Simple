#!/usr/bin/env bash
# .github/ci/timings.sh MODE ACTIONS: the seconds of action wall time per package of Simple in ACTIONS (the action-end events test.sh
# keeps), as lines "MODE<TAB>PACKAGE<TAB>SECONDS" for plan.sh. Actions of other cells (the gate, the toolchains) are left out.
set -euo pipefail
jq -r '.Event.data.SpanEnd.data.ActionExecution | select(.key.owner.TargetLabel != null)
  | [.key.owner.TargetLabel.label.package, (.wall_time_us // 0)] | @tsv' "$2" \
  | awk -F'\t' -v mode="$1" '$1 ~ /^simple\/\// { sub(/^simple\/\//, "", $1); us[$1] += $2 } END { for (p in us) printf "%s\t%s\t%.1f\n", mode, p, us[p] / 1e6 }' \
  | sort
