#!/usr/bin/env bash
# .github/ci/pack.sh: a matrix of plan.sh on stdin, on stdout with each `packages` compressed into one word (gzip, base64). GitHub fails a job whose
#                     outputs exceed 1,048,576 bytes, and seems to count two for a character: on 30 December 2026 the lists of a selection of 1,099
#                     packages, 434,000 characters, were too much. Compressed they have 55,000.
# .github/ci/pack.sh -d: such a word on stdin, its list on stdout. A word that is broken or holds no list is an error.
set -euo pipefail
if [ "${1:-}" = -d ]; then
  list="$(base64 -d | gzip -dc)"
  [ -n "$list" ] || { echo "pack: the list is empty" >&2; exit 1; }
  printf '%s\n' "$list"
  exit
fi
matrix="$(jq -c .)"
words=()
while IFS= read -r list; do
  words+=("$(printf '%s' "$list" | gzip -9n | base64 -w 0)")
done < <(jq -r '.include[] | .packages // ""' <<< "$matrix")
jq -c --slurpfile words <(printf '%s\n' "${words[@]+"${words[@]}"}" | jq -R .) \
  '{include: [.include | to_entries[] | .value + (if .value.packages then {packages: $words[.key]} else {} end)]}' <<< "$matrix"
