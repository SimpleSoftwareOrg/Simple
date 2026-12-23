#!/bin/bash
# A person's view of the desk. No root, listens on 127.0.0.1 only. See README.md.
#   viewer.sh open SITE REASON [--run FOLDER] [--port N] [--phone-name NAME]   prints a link for one visit
#   viewer.sh unlock [--run FOLDER]                                          after a crash: asks, then lets Simple work again
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
usage="usage: viewer.sh open SITE sign-in|code|check|terms|look [--run FOLDER] [--port N] [--phone-name NAME], or viewer.sh unlock [--run FOLDER]"
[ $# -ge 1 ] || desk_fail "$usage"
what=$1 site= reason=
shift
if [ "$what" = open ]; then
  [ $# -ge 2 ] || desk_fail "$usage"
  site=$1 reason=$2
  shift 2
elif [ "$what" != unlock ]; then
  desk_fail "$usage"
fi
run=$DESK_HOME/run port=18099 phone_name= limits=()
while [ $# -gt 0 ]; do
  [ $# -ge 2 ] || desk_fail "$usage"
  case $1 in
    --run) run=$2 ;;
    --port) port=$2 ;;
    --phone-name) phone_name=$2 ;;
    --limits) limits=(--limits "$2") ;; # shorter times, for the tests
    *) desk_fail "$usage" ;;
  esac
  shift 2
done
desk_plain_path "$run" && desk_folder_ours "$run" || desk_fail "no guest folder at $run"
lock=$run/config/person
connected() { [ -e "$run/viewer.lock" ] && ! flock -n "$run/viewer.lock" true && [ -e "$lock" ]; }

if [ "$what" = unlock ]; then
  connected && desk_fail "a person is connected; nothing was changed"
  [ -e "$lock" ] || { echo "desk: the desktop is not locked"; exit 0; }
  read -rp "The last visit was cut off. Is nobody working in the desktop any more, and may Simple go on? Type yes: " answer || answer=
  [ "$answer" = yes ] || desk_fail "nothing was changed"
  ! desk_guest_ours "$(cat "$run/qemu.pid" 2> /dev/null)" "$run" || "$here/../release.py" "$run" || desk_fail "nothing was changed"
  rm -f "$lock"
  echo "desk: unlocked; wait 3 s and load the start page before the next step"
  exit 0
fi

[[ $port =~ ^[1-9][0-9]{3,4}$ ]] || desk_fail "the port must be a number from 1024 to 65535"
[ -z "$phone_name" ] || [[ $phone_name =~ ^[a-z0-9-]+(\.[a-z0-9-]+)+$ ]] || desk_fail "the phone name must be a lowercase host name"
desk_host_listed "$site" "$run/hosts" || desk_fail "the site is not in the hosts file of this guest"
[ -f "$run/qemu.pid" ] && desk_guest_ours "$(cat "$run/qemu.pid")" "$run" || desk_fail "no guest runs in $run"
connected && desk_fail "a person is connected already"
[ ! -e "$lock" ] || desk_fail "the desktop is locked: the last visit was cut off; see viewer.sh unlock"

# noVNC is the pinned package, unpacked once for each version.
read -r sum address < <(awk '$2 == "novnc" {print $6, $7}' "$here/../versions.txt")
novnc=$DESK_HOME/novnc-${sum:0:12}
if [ ! -d "$novnc" ]; then
  package=$DESK_HOME/debs/$sum.deb
  desk_sum_ok "$package" "$sum" || desk_fetch "$address" "$sum" "$package" || desk_fail "the pinned noVNC package is missing; run pins.sh and build.sh"
  rm -rf "$novnc.new"
  dpkg-deb -x "$package" "$novnc.new"
  mv "$novnc.new" "$novnc"
fi

# A new link replaces one that nobody has used.
if ! flock -n "$run/viewer.lock" true 2> /dev/null; then
  kill "$(cat "$run/viewer.lock")" 2> /dev/null || true
  flock -w 5 "$run/viewer.lock" true || desk_fail "the last viewer does not end"
fi
# What a person types passes through the program: no swap, no core dump, like the guest.
ulimit -c 0
umask 077
exec 3< <(exec setsid systemd-run --user --scope --quiet --collect -p MemorySwapMax=0 -p MemoryMax=512M -p TasksMax=64 \
  "$here/viewer.py" --run "$run" --novnc "$novnc/usr/share/novnc" --port "$port" --site "$site" --reason "$reason" \
  ${phone_name:+--phone-name "$phone_name"} "${limits[@]}" 2> "$run/viewer-errors.log" < /dev/null)
links=()
while read -r -t 15 link <&3 && [ -n "$link" ]; do links+=("$link"); done
[ ${#links[@]} -gt 0 ] || { tail -2 "$run/viewer-errors.log" >&2; desk_fail "the viewer did not start"; }
echo "desk: for one visit, within 10 minutes:"
printf '%s\n' "${links[@]}"
