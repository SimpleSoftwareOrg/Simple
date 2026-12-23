#!/bin/bash
# Asks the guest to close Chrome and shut down; ends it after 20 s. Touches only the guest and the folder that start.sh made.
set -euo pipefail
. "$(cd "$(dirname "$0")" && pwd)/lib.sh"
run=$DESK_HOME/run
[ $# = 0 ] || { [ $# = 2 ] && [ "$1" = --run ] && run=$2; } || desk_fail "usage: stop.sh [--run FOLDER]"
guest=
[ ! -f "$run/qemu.pid" ] || guest=$(cat "$run/qemu.pid")
ours() { desk_guest_ours "$guest" "$run"; }
if ! desk_folder_ours "$run" || ! ours; then
  desk_running && desk_fail "a guest runs, but not one of $run; nothing was stopped"
  ! desk_folder_ours "$run" || desk_tidy "$run"
  echo "desk: no guest runs"
  exit 0
fi
# The process gives its memory back before it lets go of the lock; the next start needs the lock.
ended() { for _ in $(seq "$1"); do desk_running || return 0; sleep 0.1; done; return 1; }
printf '{"execute":"qmp_capabilities"}\n{"execute":"system_powerdown"}\n' | timeout 3 socat -t 2 - "UNIX-CONNECT:$run/stop.sock" > /dev/null || true
how="stopped"
if ! ended 200; then
  how="the guest did not stop within 20 s and was ended"
  ! ours || kill "$guest" || true
  ended 30 || { ! ours || kill -9 "$guest"; }
  ended 50 || desk_fail "the guest could not be ended"
fi
desk_tidy "$run"
echo "desk: $how"
