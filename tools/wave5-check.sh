#!/usr/bin/env bash
# The interim checks of plan/wave5/runtime.md section 7, run by the lead before every merge (ruling H1):
# evlock.py lint, check and grows against <base-rev>, then evborders.py, then evlimits.py against <base-rev>
# (the limits of plan/wave5.md section 2), then debtcheck.sh (the gate-debt ratchet), then tagtypedefs.py --check (every
# struct and union typedef tagged, ruling CB2), on the git work tree around the current directory. Every check runs, all at the
# same time (they only read the work tree); what each printed comes in that order, one check after the other. The script exits
# non-zero when any of them found something or failed.
set -u

if [ "$#" -ne 1 ] || [ -z "$1" ]; then
    echo "usage: tools/wave5-check.sh <base-rev>" >&2
    exit 2
fi
base="$1"
tools="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)" || exit 2
root="$(git rev-parse --show-toplevel)" || { echo "wave5-check: not inside a git work tree" >&2; exit 2; }

kept="$(mktemp -d "${TMPDIR:-/tmp}/wave5-check.XXXXXX")" || { echo "wave5-check: cannot make a temporary directory" >&2; exit 2; }
names=()
jobs=()
trap '[ "${#jobs[@]}" -eq 0 ] || kill "${jobs[@]}" 2> /dev/null; rm -rf -- "$kept"' EXIT
trap 'exit 130' INT TERM
run_check() {
    local at="${#jobs[@]}"
    "$@" > "$kept/$at.out" 2> "$kept/$at.err" &
    jobs+=("$!")
    names+=("${*:2}")
}

run_check python3 -I -B "$tools/evlock.py" --root "$root" lint
run_check python3 -I -B "$tools/evlock.py" --root "$root" check
run_check python3 -I -B "$tools/evlock.py" --root "$root" grows "$base"
run_check python3 -I -B "$tools/evborders.py" --root "$root"
run_check python3 -I -B "$tools/evlimits.py" --root "$root" "$base"
run_check bash "$tools/debtcheck.sh" "$base"
run_check python3 -I -B "$tools/tagtypedefs.py" --root "$root" --check lib apps systems tools

failed=0
for at in "${!jobs[@]}"; do
    wait "${jobs[$at]}"
    status=$?
    cat "$kept/$at.out"
    cat "$kept/$at.err" >&2
    if [ "$status" -ne 0 ]; then
        echo "wave5-check: '${names[$at]}' exited $status" >&2
        failed=$((failed + 1))
    fi
done
jobs=()

if [ "$failed" -ne 0 ]; then
    echo "wave5-check: $failed of 7 checks failed against $base" >&2
    exit 1
fi
echo "wave5-check: 7 of 7 checks passed against $base"
