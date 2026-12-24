#!/bin/bash
# Waits until Chrome has written the last sign-in to the disk, asks the guest to close Chrome and shut down, and ends it after 20 s more.
# --now does not wait. Touches only the guest and the folder that start.sh made.
set -euo pipefail
. "$(cd "$(dirname "$0")" && pwd)/lib.sh"
usage="usage: stop.sh [--now] [--run FOLDER]"
run=$DESK_HOME/run now=
while [ $# -gt 0 ]; do
  case $1 in
    --now) now=1; shift ;;
    --run) [ $# -ge 2 ] || desk_fail "$usage"; run=$2; shift 2 ;;
    *) desk_fail "$usage" ;;
  esac
done
line=$(desk_scope || true)
scope=${line%% *}
ours() { [ -n "$scope" ] && [ "${line#* }" = "$(readlink -f "$run")" ] && desk_scope_runs "$scope"; }
if ! desk_folder_ours "$run" || ! ours; then
  desk_running && desk_fail "a guest runs, but not one of $run; nothing was stopped"
  ! desk_folder_ours "$run" || desk_tidy "$run"
  echo "desk: no guest runs"
  exit 0
fi
# The process gives its memory back before it lets go of the lock; the next start needs the lock.
ended() { for _ in $(seq "$1"); do desk_running || return 0; sleep 0.1; done; return 1; }
network() { desk_tell "$run" "{\"execute\":\"set_link\",\"arguments\":{\"name\":\"net\",\"up\":$1}}"; }
# How far the guest's network card has come, in and out. The same answer twice: nothing went through in between.
traffic() { local queue; for queue in 0 1; do
  desk_ask "$run" "{\"execute\":\"x-query-virtio-queue-status\",\"arguments\":{\"path\":\"/machine/peripheral/card/virtio-backend\",\"queue\":$queue}}"; done; }
# A page may just now be renewing its sign-in: the site has done it, and the answer is still on its way.
at_rest() {
  local before after since=$SECONDS limit=$((SECONDS + DESK_QUIET_MOST))
  before=$(traffic)
  while [ $SECONDS -lt $limit ] && [ -n "$before" ] && desk_running; do
    sleep 0.5
    after=$(traffic)
    [ "$after" = "$before" ] || { before=$after since=$SECONDS; }
    [ $((SECONDS - since)) -le $DESK_QUIET_SECONDS ] || return 0
  done
  return 1
}
again="a person may have to sign in again"
how="stopped"
if [ -n "$now" ]; then
  how="stopped at once; a sign-in may be lost, and $again"
else
  # Chrome writes a new cookie to the disk up to 30 s late, and not always when it closes. Nobody outside sees when a page set the last one,
  # so the network is cut first: from then on no page can load or renew a sign-in, and the wait covers all that came before.
  at_rest || echo "desk: the page did not come to rest; a sign-in that it renews just now may be lost"
  trap 'network true || true; desk_fail "the stop was broken off; the guest runs on"' INT TERM HUP
  cut="the guest's network is cut"
  network false || cut="the guest's network could not be cut"
  echo "desk: $cut; waiting $DESK_SIGN_IN_SECONDS s until the last sign-in is on the disk (stop.sh --now does not wait)"
  ended $((DESK_SIGN_IN_SECONDS * 10)) || true
  trap - INT TERM HUP
fi
desk_tell "$run" '{"execute":"system_powerdown"}' || true
if ! ended 200; then
  how="the guest did not stop within 20 s and was ended; $again"
  desk_scope_kill "$scope" TERM || true
  ended 30 || desk_scope_kill "$scope" KILL || true
  ended 50 || desk_fail "the guest could not be ended"
fi
desk_tidy "$run"
echo "desk: $how"
