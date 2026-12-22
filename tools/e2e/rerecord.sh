#!/usr/bin/env bash
# tools/e2e/rerecord.sh [listed]: write the golden file of tools/e2e/app again from the application: the whole
# `tools/list` and `initialize` replies, split into lines by `e2e_app lines`. A feature PR that changes a tool runs
# this, reviews `git diff -- tools/e2e`, and commits the golden with the change. Exit 0 when the golden was written; 1 when the build or the run failed; 2 for
# an unknown name.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
golden="$root/tools/e2e/app/golden"
buck="${BUCK2:-$root/gate/tools/buck2}"
target="//tools/e2e/app:e2e_app"

if [ "$#" -gt 1 ] || [ "${1:-listed}" != listed ]; then
    echo "rerecord: the only name is 'listed'" >&2
    exit 2
fi

built="$(cd "$root" && "$buck" build "$target" --target-platforms toolchains//:linux_release --show-full-output)" || {
    echo "rerecord: the program did not build" >&2; exit 1; }
program="$(awk -v target="$target" 'substr($1, length($1) - length(target) + 1) == target { print $2 }' <<< "$built")"
[ -x "$program" ] || { echo "rerecord: no program" >&2; exit 1; }
scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT
"$program" sim "$golden/listed.case" - "$scratch/listed.txt" "$scratch/events.raw" &&
    "$program" lines "$scratch/listed.txt" "$scratch/lines.txt" && cp "$scratch/lines.txt" "$golden/listed.txt" || {
    echo "rerecord: the run failed" >&2; exit 1; }
echo "rerecord: listed written"
git -C "$root" status --short -- tools/e2e
