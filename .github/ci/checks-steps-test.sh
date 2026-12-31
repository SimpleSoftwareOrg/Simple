#!/usr/bin/env bash
# .github/ci/checks-steps-test.sh: ci.yml against checks-steps.tsv. Each line of the list stands in exactly one step of its job (`every`: of each
# checks job), under the condition that the list names; each step of these jobs that runs something has a line; each of these jobs is left out only in
# a ready pull request that leaves everything to the merge queue, by the one condition that way.sh is told too; and `ci green` needs each of them and
# is itself never left out. Then the same on workflows with one fault each, which it must refuse, each for its own reason. The rules and the
# faults stand in checks-steps.jq. Needs bash, awk and jq.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
awk -f "$here/yaml.awk" "$here/../workflows/ci.yml" > "$work/ci.json"
code=0
said="$(jq -n -r --rawfile list "$here/checks-steps.tsv" -f "$here/checks-steps.jq" "$work/ci.json")" || code=$?
echo "$said"
[ "$code" = 0 ] && [[ "$said" == *" faults refused" ]] || { echo "checks-steps: red (exit $code)" >&2; exit 1; }
