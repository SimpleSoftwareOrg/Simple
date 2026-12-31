#!/usr/bin/env bash
# The tests of startcopy with a real box. Where a user may not make namespaces, as on GitHub's machines, root runs them:
# the box drops all rights either way, and the tests look at that from inside.
# reads: tools/startcopy tools/testtime
# needs: //tools/startcopy:boxgate //tools/startcopy:keys
set -euo pipefail
tests=tools/startcopy/tests/test_startcopy.sh
if unshare --user --map-root-user --net --mount --pid --fork true 2> /dev/null; then
    exec bash "$tests" "$1" "$2"
fi
sudo -n true 2> /dev/null || { echo "startcopy: no box can be made here, neither by a user nor by root" >&2; exit 1; }
exec sudo -n env PATH="$PATH" TMPDIR="$TMPDIR" LC_ALL=C bash "$tests" "$1" "$2"
