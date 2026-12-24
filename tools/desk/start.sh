#!/bin/bash
# Starts the guest and returns when its page reader answers. No root. See README.md.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/lib.sh"
usage="usage: start.sh --key FILE --page URL --filter FOLDER [--profile FILE] [--run FOLDER]"
key= page= filter=
profile=$DESK_HOME/profile.qcow2 run=$DESK_HOME/run
while [ $# -gt 0 ]; do
  case $1 in
    --key | --page | --filter | --profile | --run) [ $# -ge 2 ] || desk_fail "$usage"; printf -v "${1#--}" %s "$2"; shift 2 ;;
    *) desk_fail "$usage" ;;
  esac
done
[ -n "$key" ] && [ -n "$page" ] && [ -n "$filter" ] || desk_fail "$usage"

for path in "$key" "$filter" "$profile" "$run" "$DESK_IMAGE"; do
  desk_plain_path "$path" || desk_fail "paths must be absolute, with letters, digits and / _ . - only: $path"
done
hosts=$filter/list/hosts out=$filter/socket/filter.sock
[ -S "$out" ] && timeout 5 socat -u OPEN:/dev/null "UNIX-CONNECT:$out" 2> /dev/null || desk_fail "no filter answers in $filter; start it with filter/filter.sh"
problem=$(desk_hosts_problem "$hosts") || desk_fail "$problem"
desk_page_ok "$page" "$hosts" || desk_fail "the page is not an address on a listed host"
desk_hours_set || desk_fail "$DESK_HOURS_MISSING"
desk_hour_ok "$(date +%H)" || desk_fail "no start in this hour; it is listed in DESK_NO_START_HOURS"
desk_space_ok "$DESK_HOME" 0 || desk_fail "$DESK_HOME has $(desk_free_gb "$DESK_HOME") GB free; the desk needs $DESK_MIN_FREE_GB"
for file in system.qcow2 vmlinuz initrd.img; do [ -f "$DESK_IMAGE/$file" ] || desk_fail "no image in $DESK_IMAGE; run build.sh"; done
[ -z "$(find "$DESK_IMAGE/system.qcow2" -mtime +$DESK_IMAGE_MAX_DAYS)" ] ||
  echo "desk: warning: the image is older than $DESK_IMAGE_MAX_DAYS days; run pins.sh and build.sh for a current Chrome" >&2
(cd "$DESK_IMAGE" && sha256sum --quiet -c SHA256SUMS > /dev/null 2>&1) || desk_fail "the image is not what build.sh made; run build.sh"
desk_folder_ours "$run" || desk_folder_free "$run" || desk_fail "$run holds other files; the desk needs a folder of its own"
systemctl --user show-environment > /dev/null 2>&1 || desk_fail "no systemd user session; without it the guest's memory could go to the swap file"
[ -f "$profile" ] || desk_fail "no profile disk at $profile; make one with profile.sh"
problem=$(desk_key_ok "$key") || desk_fail "$problem"

command -v bwrap > /dev/null || desk_fail "bwrap is missing; QEMU does not start without a wall around it"

exec 9> "$DESK_LOCK"
flock -n 9 || desk_fail "a guest is running already"
! desk_guest_left || desk_fail "a guest gave the desk's lock back and still runs; end it with stop.sh"
desk_profile_opens "$profile" "$key" || desk_fail "the key does not open the profile disk; nothing was started"
state=$(desk_profile_state "$profile")
[ "$state" != returned ] || desk_fail "after a run that was broken off the profile went back to that of $(date -r "$profile" '+%F %H:%M'). Since then a sign-in may have become" \
  "too old, and something may have been done on the site. Look at the site by hand, then run profile.sh seen"
[ "$state" = none ] || [ "$state" = kept ] || desk_fail "the last run with this profile is not finished; run profile.sh good or back"

[ "$(desk_profile_check "$profile" "$key" yes)" = whole ] || desk_fail "the profile disk is damaged and nothing was started. Move $profile aside, make a new one with" \
  "profile.sh new, and sign in again"

umask 077
mkdir -p "$run"
chmod 700 "$run"
touch "$run/$DESK_MARK"
# Nothing that an earlier run left is written through or read: only the pictures for the page stay.
desk_clear_run "$run"
mkdir "$run/config" "$run/qemu"
chmod 755 "$run/config" "$run/media"
: > "$run/console.log"
for name in "${DESK_SOCKETS[@]}"; do ln -s "qemu/$name" "$run/$name"; done
cp "$hosts" "$run/hosts"
desk_write_policy "$run/hosts" "$here/guest/policy.json" "$run/config/policy.json"
desk_write_page "$page" "$run/config"
# One of these for each connection of the guest. After one side has finished the other may go on for 5 minutes, as in the filter.
# shut-down: socat's "-" would not tell the guest that the filter's side has ended.
outside="socat -t 300 FD:0,,shut-down UNIX-CONNECT:$out"

# Until the guest is ready, whatever ends this script ends the guest too. bwrap's end does not end QEMU, so the whole scope is ended, whoever is in it.
guest= inner= scope=desk-$$-$RANDOM.scope
undo() {
  local code=$?
  trap - EXIT
  trap '' INT TERM HUP # a second Ctrl-C must not leave a guest behind
  guest=${guest:-${!:-}}
  if [ -n "$guest" ]; then
    exec 9>&-
    desk_scope_kill "$scope" TERM || kill "$guest" 2> /dev/null || true
    for _ in {1..50}; do kill -0 "$guest" 2> /dev/null || desk_scope_runs "$scope" || break; sleep 0.1; done
    kill -9 "$guest" $inner 2> /dev/null || true # first the one that could still make the scope, then the scope
    wait "$guest" 2> /dev/null || true
    for _ in {1..50}; do desk_scope_kill "$scope" KILL || break; sleep 0.1; done
    for _ in {1..20}; do desk_running || break; sleep 0.1; done
    ! desk_running || echo "desk: something of the guest still runs in $scope; end it with stop.sh" >&2
    desk_tidy "$run"
  fi
  exit $code
}
trap undo EXIT
trap 'exit 130' INT TERM HUP

# The trace writes a line to qemu.log when the guest was too busy to take a key or a click, so that a loss is seen.
# QEMU keeps descriptor 9: the lock ends with the guest, whatever ends it.
# The guest's memory holds sessions, passwords and the disk's key: no swap, no core dumps, and a system disk that cannot be written.
# Processes and threads of QEMU and the proxies: the most we saw was 37, on public pages with many pictures. 1024 is a stop for a fault, not a budget.
# No file it writes grows over 4 GB: the profile disk stays below 3, and console.log cannot fill the disk.
[ "$state" = none ] || desk_profile_say "$profile" used

# QEMU sees the system's programs, the image, the key, the profile, the filter's socket and /dev/kvm. No home, no socket of the user's session or of a
# container service, no other process, no network. For it the run folder is run/qemu: there it makes its sockets, and it reaches nothing that the scripts
# write or read, but for console.log and the folder shots, which it may fill, and config and media, which it may read.
wall=(bwrap --unshare-user --disable-userns --unshare-pid --unshare-net --unshare-ipc --unshare-uts --new-session --as-pid-1
  --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib --symlink usr/lib64 /lib64 --proc /proc --dev /dev --dev-bind /dev/kvm /dev/kvm --tmpfs /tmp
  --ro-bind "$DESK_IMAGE" "$DESK_IMAGE" --ro-bind "$key" "$key" --bind "$profile" "$profile" --ro-bind "${out%/*}" "${out%/*}"
  --bind "$run/qemu" "$run" --ro-bind "$run/config" "$run/config" --ro-bind "$run/media" "$run/media" --bind "$run/shots" "$run/shots"
  --bind "$run/console.log" "$run/console.log" --clearenv --setenv PATH /usr/bin)
# Whoever calls this script can have a folder or a socket open, and that would go through the wall. Only the desk's lock does.
close_the_rest() { local handle; for handle in /proc/$BASHPID/fd/*; do handle=${handle##*/}; case $handle in 0 | 1 | 2 | 9) ;; *) exec {handle}>&- ;; esac; done; }
echo "$scope $(readlink -f "$run")" > "$DESK_GUEST"
ulimit -c 0
ulimit -f 4194304
(close_the_rest; umask 177; exec setsid systemd-run --user --scope --unit "$scope" --quiet --collect -p MemorySwapMax=0 -p MemoryMax=4G -p TasksMax=1024 \
  setpriv --no-new-privs "${wall[@]}" -- qemu-system-x86_64 \
  -name guest=desk -machine q35,accel=kvm,i8042=off,dump-guest-core=off -cpu host -smp 4 -m 3072 -nodefaults -no-user-config \
  -sandbox on,obsolete=deny,resourcecontrol=deny \
  -kernel "$DESK_IMAGE/vmlinuz" -initrd "$DESK_IMAGE/initrd.img" -append "console=ttyS0 quiet net.ifnames=0 panic=5" -no-reboot \
  -serial "file:$run/console.log" \
  -drive "file=$DESK_IMAGE/system.qcow2,format=qcow2,if=virtio,readonly=on" \
  -object "secret,id=profile-key,file=$key" \
  -drive "file=$profile,format=qcow2,if=virtio,encrypt.key-secret=profile-key,discard=unmap" \
  -device virtio-vga,edid=on,xres=1280,yres=800 -device virtio-keyboard-pci -device virtio-tablet-pci \
  -netdev "user,id=net,restrict=on,ipv6=off,guestfwd=tcp:10.0.2.100:3128-cmd:$outside" -device virtio-net-pci,netdev=net,id=card \
  -virtfs "local,path=$run/config,mount_tag=config,security_model=none,readonly=on" \
  -virtfs "local,path=$run/media,mount_tag=media,security_model=none,readonly=on" \
  -device virtio-serial-pci -chardev "socket,id=read,path=$run/read.sock,server=on,wait=off" -device virtserialport,chardev=read,name=desk.read \
  -qmp "unix:$run/qmp.sock,server=on,wait=off" -qmp "unix:$run/stop.sock,server=on,wait=off" -vnc "unix:$run/vnc.sock" \
  -trace enable=virtio_input_queue_full -pidfile "$run/qemu.pid") < /dev/null > "$run/qemu.log" 2>&1 &
guest=$!
# The scripts need QEMU's number as the host sees it. It is a child of bwrap, and on a busy host it can come late.
find_qemu() {
  local child
  for child in $(cat "/proc/$guest/task/$guest/children" 2> /dev/null); do
    [[ $(readlink "/proc/$child/exe") != */qemu-system-x86_64 ]] || { inner=$child; echo "$inner" > "$run/qemu.pid"; }
  done
}
limit=$((SECONDS + 180))
while [ $SECONDS -lt $limit ]; do
  if ! kill -0 $guest 2> /dev/null; then
    tail -5 "$run/qemu.log" >&2
    grep -a '^desk:' "$run/console.log" 2> /dev/null | tail -5 >&2 || true
    desk_fail "the guest ended during its start; see $run/qemu.log and $run/console.log"
  fi
  [ -n "$inner" ] || find_qemu
  if [ -n "$inner" ] && grep -aq '^desk: ready' "$run/console.log"; then
    trap - EXIT INT TERM HUP
    echo "desk: ready, process $inner, folder $run"
    exit 0
  fi
  sleep 0.1
done
why=$(grep -a '^desk: not ready yet' "$run/console.log" 2> /dev/null | tail -1 || true)
desk_fail "the guest was not ready after 180 s and was ended; its last word: ${why:-none}; see $run/console.log"
