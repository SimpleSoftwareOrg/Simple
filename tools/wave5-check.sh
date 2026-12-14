#!/usr/bin/env bash
# The interim checks of plan/wave5/runtime.md section 7, run by the lead before every merge (ruling H1):
# evlock.py lint, check and grows against <base-rev>, then evborders.py, then evlimits.py against <base-rev>
# (the limits of plan/wave5.md section 2), then debtcheck.sh (the gate-debt ratchet), then tagtypedefs.py --check (every
# struct and union typedef tagged, ruling CB2), then oldreach.py (no target outside the old side reaches old code but
# those of tools/parity/oldreach.txt, plan/wave5/port.md section 9), on the git work tree around the current directory.
# Every check runs; the script exits non-zero when any of them found something or failed.
set -u

if [ "$#" -ne 1 ] || [ -z "$1" ]; then
    echo "usage: tools/wave5-check.sh <base-rev>" >&2
    exit 2
fi
base="$1"
tools="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)" || exit 2
root="$(git rev-parse --show-toplevel)" || { echo "wave5-check: not inside a git work tree" >&2; exit 2; }

failed=0
run_check() {
    "$@"
    status=$?
    if [ "$status" -ne 0 ]; then
        echo "wave5-check: '${*:2}' exited $status" >&2
        failed=$((failed + 1))
    fi
}

run_check python3 -I -B "$tools/evlock.py" --root "$root" lint
run_check python3 -I -B "$tools/evlock.py" --root "$root" check
run_check python3 -I -B "$tools/evlock.py" --root "$root" grows "$base"
run_check python3 -I -B "$tools/evborders.py" --root "$root"
run_check python3 -I -B "$tools/evlimits.py" --root "$root" "$base"
run_check bash "$tools/debtcheck.sh" "$base"
run_check python3 -I -B "$tools/tagtypedefs.py" --root "$root" --check lib apps systems tools
run_check python3 -I -B "$tools/oldreach.py" --root "$root"

if [ "$failed" -ne 0 ]; then
    echo "wave5-check: $failed of 8 checks failed against $base" >&2
    exit 1
fi
echo "wave5-check: 8 of 8 checks passed against $base"
