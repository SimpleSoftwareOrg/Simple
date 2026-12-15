#!/usr/bin/env bash
# tools/parity/rerecord.sh [name...]: write the golden files of the end-to-end tests again from the application.
# `listed` is the whole `tools/list` and `initialize` golden of tools/parity/new; any other name is a kit under
# tools/parity/cases with a `record` program, which runs every case that has a golden. Without a name, all of them.
# A feature PR that changes a tool, a pinned text or a dump runs this, reviews `git diff -- tools/parity`, and commits
# the goldens with the change. Exit 0 when every golden was written; 1 when a build or a run failed; 2 for an unknown
# name.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cases="$root/tools/parity/cases"
golden="$root/tools/parity/new/golden"
buck="${BUCK2:-$root/gate/tools/buck2}"

names=("$@")
if [ "${#names[@]}" -eq 0 ]; then
    names=(listed)
    for build in "$cases"/*/BUCK; do
        if [ -f "$build" ] && grep -q 'name = "record"' "$build"; then names+=("$(basename "$(dirname "$build")")"); fi
    done
fi

target_of() {
    if [ "$1" = listed ]; then echo "//tools/parity/new:parity_new"; else echo "//tools/parity/cases/$1:record"; fi
}

write_listed() {
    local scratch
    scratch="$(mktemp -d)" || return 1
    "$1" sim "$golden/listed.case" - "$scratch/listed.txt" "$scratch/events.raw" && cp "$scratch/listed.txt" "$golden/listed.txt" || {
        rm -rf "$scratch"; return 1; }
    rm -rf "$scratch"
}

targets=()
for name in "${names[@]}"; do
    [ "$name" = listed ] || grep -qs 'name = "record"' "$cases/$name/BUCK" || {
        echo "rerecord: $name is neither 'listed' nor a kit with a record program" >&2; exit 2; }
    targets+=("$(target_of "$name")")
done

built="$(cd "$root" && "$buck" build "${targets[@]}" --target-platforms toolchains//:linux_release --show-full-output)" || {
    echo "rerecord: the programs did not build" >&2; exit 1; }
for name in "${names[@]}"; do
    program="$(awk -v target="$(target_of "$name")" 'substr($1, length($1) - length(target) + 1) == target { print $2 }' <<< "$built")"
    [ -x "$program" ] || { echo "rerecord: no program for $name" >&2; exit 1; }
    if [ "$name" = listed ]; then write_listed "$program"; else "$program" "$cases/$name/data/golden"; fi || {
        echo "rerecord: $name failed" >&2; exit 1; }
    echo "rerecord: $name written"
done
git -C "$root" status --short -- tools/parity
