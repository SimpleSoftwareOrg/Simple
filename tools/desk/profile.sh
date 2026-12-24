#!/bin/bash
# The encrypted profile disk, and its copy from before a run. See README.md.
set -euo pipefail
. "$(cd "$(dirname "$0")" && pwd)/lib.sh"
usage="usage: profile.sh new KEY_FILE PROFILE | keep PROFILE | snap KEY_FILE PROFILE RUN_FOLDER | good PROFILE | back PROFILE | seen PROFILE"
umask 077

new() { # an empty profile; makes the key file too when there is none
  local problem
  key=$1 profile=$2 plain=$2.plain  # the trap needs them after the function's end
  desk_plain_path "$key" && desk_plain_path "$profile" || desk_fail "paths must be absolute, with letters, digits and / _ . - only"
  [ ! -e "$profile" ] || desk_fail "$profile exists; a profile is never overwritten"
  if [ ! -e "$key" ]; then
    head -c 32 /dev/urandom | base64 -w0 > "$key"
    echo "desk: new key written to $key. Without it the profile cannot be opened again."
  fi
  problem=$(desk_key_ok "$key") || desk_fail "$problem"
  trap 'rm -f "$plain" "$profile.new"' EXIT
  mke2fs -q -t ext4 -m 0 -L desk-profile "$plain" 2G
  qemu-img convert --object "secret,id=key,file=$key" -f raw -O qcow2 -o encrypt.format=luks,encrypt.key-secret=key "$plain" "$profile.new"
  mv "$profile.new" "$profile"
  echo "desk: new empty profile $profile"
}

# Finishes what the state says. Each step can be done again, so whoever was ended in between only has to be called once more.
finish() {
  local profile=$1 state after=
  state=$(desk_profile_state "$1")
  rm -f "$profile.before.new"
  case $state in
    copying | good) sync "$profile"; rm -f "$profile.before" ;;                # the profile itself is the right one, and it is on the disk before the copy goes
    back) [ ! -e "$profile.before" ] || mv -fT "$profile.before" "$profile"; after=returned ;; # the used one is gone with this step; without a copy it was done already
  esac
  sync "$(dirname "$profile")"
  if [ -n "$after" ]; then desk_profile_say "$profile" "$after"; else rm -f "$profile.state"; fi
  sync "$(dirname "$profile")"
}

keep() {
  local profile=$1 state
  state=$(desk_profile_state "$1")
  [ "$state" != returned ] || desk_fail "the profile went back; look at the site, then run profile.sh seen"
  [ "$state" = none ] || desk_fail "the last run with this profile is not finished; run profile.sh good or back"
  [ ! -e "$profile.before" ] || desk_fail "$profile.before is there and nobody says why; look at it, nothing was changed"
  desk_profile_say "$profile" copying
  cp --reflink=auto "$profile" "$profile.before"
  sync "$profile.before"
  cmp -s "$profile" "$profile.before" || desk_fail "the copy is not like the profile; run profile.sh back"
  desk_profile_say "$profile" kept
  echo "desk: the profile from before the run is kept"
}

# The copy from before the run gives its place to one from the middle of it, while the guest runs. The guest stands still while its file is copied, so the copy is whole.
# The older one stays as it is until the new one is whole, checked and on the disk: whatever ends the guest, this script or QEMU, one whole copy is there.
snap() {
  local problem
  key=$1 profile=$2 run=$3
  problem=$(desk_key_ok "$key") || desk_fail "$problem"
  [ "$(desk_profile_state "$profile")" = used ] && [ -f "$profile.before" ] || desk_fail "no run with this profile is open; run profile.sh keep before the start"
  exec 8< "$profile"
  flock -n 8 || desk_fail "this profile is just being copied"
  desk_running && desk_ask "$run" '{"execute":"query-block"}' | grep -qF "\"$profile\"" || desk_fail "no guest with this profile runs in $run"
  rm -f "$profile.before.new"
  trap 'desk_tell "$run" "{\"execute\":\"cont\"}" || true; rm -f "$profile.before.new"' EXIT
  trap 'exit 130' INT TERM HUP
  desk_tell "$run" '{"execute":"stop"}' || desk_fail "the guest does not stand still; the older copy stays"
  cp --reflink=auto "$profile" "$profile.before.new"
  desk_tell "$run" '{"execute":"cont"}' || desk_fail "the guest does not go on; end it with stop.sh --now"
  [ "$(desk_profile_check "$profile.before.new" "$key" yes)" = whole ] || desk_fail "the new copy is not whole; the older one stays"
  sync "$profile.before.new"
  mv -fT "$profile.before.new" "$profile.before"
  sync "$(dirname "$profile")"
  trap - EXIT INT TERM HUP
  echo "desk: the profile of $(date -r "$profile.before" '+%F %T') is kept"
}

seen() {
  [ "$(desk_profile_state "$1")" = returned ] || desk_fail "this profile did not go back"
  rm -f "$1.state"
  sync "$(dirname "$1")"
  echo "desk: seen; the profile of $(date -r "$1" '+%F %H:%M') may be used"
}

good() {
  local profile=$1 state
  state=$(desk_profile_state "$1")
  case $state in
    none) echo "desk: no run is open"; return ;;
    returned) desk_fail "the profile went back already; run profile.sh seen" ;;
    copying | back) finish "$profile"; desk_fail "the run was not used or was given up before; the profile is the one from before the run" ;;
    kept | used) desk_profile_say "$profile" good ;;
  esac
  finish "$profile"
  echo "desk: the profile of the run stays, the copy is deleted"
}

back() {
  local profile=$1 state
  state=$(desk_profile_state "$1")
  case $state in
    none) echo "desk: no run is open"; return ;;
    returned) echo "desk: the profile went back already"; return ;;
    good) finish "$profile"; desk_fail "the run had ended well before; its profile stays" ;;
    kept) desk_profile_say "$profile" copying ;; # no guest had it: the profile itself is the right one
    used)
      [ -f "$profile.before" ] || desk_fail "$profile.before is missing; nothing was changed"
      desk_profile_say "$profile" back
      ;;
  esac
  finish "$profile"
  [ "$state" = kept ] || [ "$state" = copying ] || { echo "desk: the profile is the one of $(date -r "$profile" '+%F %H:%M') again; run profile.sh seen before the next start"; return; }
  echo "desk: the profile is the one from before the run"
}

case ${1:-} in
  new)
    [ $# = 3 ] || desk_fail "$usage"
    new "$2" "$3"
    ;;
  snap)
    [ $# = 4 ] || desk_fail "$usage"
    desk_plain_path "$2" && desk_plain_path "$3" && desk_plain_path "$4" && [ -f "$3" ] || desk_fail "no profile disk at $3"
    snap "$2" "$3" "$4"
    ;;
  keep | good | back | seen)
    [ $# = 2 ] || desk_fail "$usage"
    desk_plain_path "$2" && [ -f "$2" ] || desk_fail "no profile disk at $2"
    exec 9> "$DESK_LOCK"
    flock -n 9 && ! desk_guest_left || desk_fail "a guest is running; stop it first"
    "$1" "$2"
    ;;
  *) desk_fail "$usage" ;;
esac
