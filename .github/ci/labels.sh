#!/usr/bin/env bash
# .github/ci/labels.sh [WORKFLOW]...: fails when a workflow (default: every file under .github/workflows) names a runner outside the
# one standard GitHub-hosted label the CI uses, ubuntu-24.04 (free for a public repository; pinned, so an image change is a commit). A
# larger runner, a runner group, a self-hosted label, another standard label, a list, or a label taken from an expression is refused.
# Owner's rule: no cost on Actions. guard.sh checks the runner itself at the start of each job.
set -euo pipefail
allowed='^ubuntu-24\.04$'
[ $# -gt 0 ] || set -- .github/workflows/*.yml .github/workflows/*.yaml
bad=0 seen=0
for file in "$@"; do
  [ -f "$file" ] || continue
  while IFS= read -r entry; do
    line="${entry%%:*}" value="${entry#*:}"
    seen=$((seen + 1))
    label="$(printf '%s' "$value" | sed -E 's/^[[:space:]]*runs-on:[[:space:]]*//; s/[[:space:]]+#.*$//; s/^["'\'']//; s/["'\'']$//; s/[[:space:]]+$//')"
    if ! [[ "$label" =~ $allowed ]]; then
      echo "labels: $file:$line: runs-on '$label' is not the pinned standard free hosted runner (allowed: ubuntu-24.04)"
      bad=1
    fi
  done < <(grep -n -E '^[[:space:]]*runs-on:' "$file" || true)
done
[ "$seen" -gt 0 ] || { echo "labels: no runs-on found" >&2; exit 1; }
[ "$bad" = 0 ] && echo "labels: $seen runs-on, all ubuntu-24.04"
exit "$bad"
