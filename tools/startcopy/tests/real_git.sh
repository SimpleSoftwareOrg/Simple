#!/usr/bin/env bash
# The tests of startcopy with a real box. Where a user may not make namespaces, as on GitHub's machines, root runs them:
# the box drops all rights either way, and the tests look at that from inside.
# reads: tools/startcopy tools/testtime
# needs: //tools/startcopy:boxgate //tools/startcopy:keys
set -euo pipefail
if unshare --user --map-root-user --net --mount --pid --fork true 2> /dev/null; then
    exec bash tools/startcopy/tests/test_startcopy.sh "$1" "$2"
fi
sudo -n true 2> /dev/null || { echo "startcopy: no box can be made here, neither by a user nor by root" >&2; exit 1; }
# In the box the root of outside has no right to a folder of another user, so the tests run on a copy that is root's own.
exec sudo -n env PATH="$PATH" LC_ALL=C bash -euo pipefail -c '
    own="$(mktemp -d /tmp/startcopy-root.XXXXXX)"
    trap "rm -rf -- \"$own\"" EXIT
    mkdir "$own/tools" "$own/tmp"
    cp -R --no-preserve=ownership tools/startcopy tools/testtime "$own/tools/"
    cp --no-preserve=ownership "$1" "$own/boxgate"
    cp --no-preserve=ownership "$2" "$own/keys"
    chmod 755 "$own/boxgate" "$own/keys"
    TMPDIR="$own/tmp" bash "$own/tools/startcopy/tests/test_startcopy.sh" "$own/boxgate" "$own/keys"' root "$1" "$2"
