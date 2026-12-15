#!/usr/bin/env bash
# tools/parity/rerecord.sh [kit...]: write the golden files of the parity kits again from the new side (the lead's
# decision on item 3 (b), 2026-12-15). Every kit under tools/parity/cases with a `record` program is recorded unless
# kits are named. Each kit's `record` runs every case that has a golden and writes data/golden/<group or case>.old.
# A feature PR whose texts or dumps change runs this, reviews `git diff -- tools/parity/cases`, and commits the goldens
# with the change. Exit 0 when every kit was written; 1 when a build or a kit failed; 2 for an unknown kit.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cases="$root/tools/parity/cases"
buck="${BUCK2:-$root/gate/tools/buck2}"

kits=("$@")
if [ "${#kits[@]}" -eq 0 ]; then
    for build in "$cases"/*/BUCK; do
        if grep -q 'name = "record"' "$build"; then kits+=("$(basename "$(dirname "$build")")"); fi
    done
fi
targets=()
for kit in "${kits[@]}"; do
    grep -qs 'name = "record"' "$cases/$kit/BUCK" || { echo "rerecord: $kit is not a kit with a record program" >&2; exit 2; }
    targets+=("//tools/parity/cases/$kit:record")
done

built="$(cd "$root" && "$buck" build "${targets[@]}" --target-platforms toolchains//:linux_release --show-full-output)" || {
    echo "rerecord: the record programs did not build" >&2; exit 1; }
for kit in "${kits[@]}"; do
    program="$(awk -v target="//tools/parity/cases/$kit:record" 'substr($1, length($1) - length(target) + 1) == target { print $2 }' <<< "$built")"
    [ -x "$program" ] || { echo "rerecord: no program for $kit" >&2; exit 1; }
    "$program" "$cases/$kit/data/golden" || { echo "rerecord: $kit failed" >&2; exit 1; }
    echo "rerecord: $kit written"
done
git -C "$root" status --short -- tools/parity/cases
