#!/bin/bash
# Starts the guest and returns when its page reader answers. No root. See README.md.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/lib.sh"
usage="usage: start.sh --key FILE --hosts FILE --page URL --proxy PROGRAM [--profile FILE] [--run FOLDER] [--test-host NAME SOCKET]"
key= hosts= page= proxy= test_host=
profile=$DESK_HOME/profile.qcow2 run=$DESK_HOME/run
while [ $# -gt 0 ]; do
  case $1 in
    --key | --hosts | --page | --proxy | --profile | --run) [ $# -ge 2 ] || desk_fail "$usage"; printf -v "${1#--}" %s "$2"; shift 2 ;;
    --test-host) [ $# -ge 3 ] || desk_fail "$usage"; test_host="$2 $3"; shift 3 ;;
    *) desk_fail "$usage" ;;
  esac
done
[ -n "$key" ] && [ -n "$hosts" ] && [ -n "$page" ] && [ -n "$proxy" ] || desk_fail "$usage"

for path in "$key" "$hosts" "$proxy" "$profile" "$run" "$DESK_IMAGE" ${test_host#* }; do
  desk_plain_path "$path" || desk_fail "paths must be absolute, with letters, digits and / _ . - only: $path"
done
[[ -z $test_host || $test_host =~ ^[a-z0-9.-]+\.test\.example\ / ]] || desk_fail "a test host must end in .test.example"
[ -x "$proxy" ] || desk_fail "the proxy is not a program: $proxy"
[ -r "$hosts" ] || desk_fail "the hosts file is missing: $hosts"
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

exec 9> "$DESK_LOCK"
flock -n 9 || desk_fail "a guest is running already"
desk_profile_opens "$profile" "$key" || desk_fail "the key does not open the profile disk; nothing was started"

umask 077
mkdir -p "$run"
chmod 700 "$run"
touch "$run/$DESK_MARK"
mkdir -p "$run/config" "$run/media"
chmod 755 "$run/config" "$run/media"
desk_clear_sockets "$run"
rm -f "$run/console.log" "$run/config/person"
desk_move_log "$run/proxy.log"
cp "$hosts" "$run/hosts"
desk_write_policy "$run/hosts" "$here/guest/policy.json" "$run/config/policy.json"
desk_write_page "$page" "$run/config"
outside="$proxy --hosts $run/hosts --log $run/proxy.log${test_host:+ --test-host $test_host}"

# Until the guest is ready, whatever ends this script ends the guest too.
guest=
undo() {
  local code=$?
  trap - EXIT INT TERM HUP
  if [ -n "$guest" ]; then
    kill "$guest" 2> /dev/null || true
    exec 9>&-
    for _ in {1..50}; do kill -0 "$guest" 2> /dev/null || break; sleep 0.1; done
    kill -9 "$guest" 2> /dev/null || true
    wait "$guest" 2> /dev/null || true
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
ulimit -c 0
ulimit -f 4194304
setsid systemd-run --user --scope --quiet --collect -p MemorySwapMax=0 -p MemoryMax=4G -p TasksMax=1024 \
  setpriv --no-new-privs qemu-system-x86_64 \
  -name guest=desk -machine q35,accel=kvm,i8042=off,dump-guest-core=off -cpu host -smp 4 -m 3072 -nodefaults -no-user-config \
  -sandbox on,obsolete=deny,resourcecontrol=deny \
  -kernel "$DESK_IMAGE/vmlinuz" -initrd "$DESK_IMAGE/initrd.img" -append "console=ttyS0 quiet net.ifnames=0 panic=5" -no-reboot \
  -serial "file:$run/console.log" \
  -drive "file=$DESK_IMAGE/system.qcow2,format=qcow2,if=virtio,readonly=on" \
  -object "secret,id=profile-key,file=$key" \
  -drive "file=$profile,format=qcow2,if=virtio,encrypt.key-secret=profile-key,discard=unmap" \
  -device virtio-vga,edid=on,xres=1280,yres=800 -device virtio-keyboard-pci -device virtio-tablet-pci \
  -netdev "user,id=net,restrict=on,ipv6=off,guestfwd=tcp:10.0.2.100:3128-cmd:$outside" -device virtio-net-pci,netdev=net \
  -virtfs "local,path=$run/config,mount_tag=config,security_model=none,readonly=on" \
  -virtfs "local,path=$run/media,mount_tag=media,security_model=none,readonly=on" \
  -device virtio-serial-pci -chardev "socket,id=read,path=$run/read.sock,server=on,wait=off" -device virtserialport,chardev=read,name=desk.read \
  -qmp "unix:$run/qmp.sock,server=on,wait=off" -qmp "unix:$run/stop.sock,server=on,wait=off" -vnc "unix:$run/vnc.sock" \
  -trace enable=virtio_input_queue_full -pidfile "$run/qemu.pid" < /dev/null > "$run/qemu.log" 2>&1 &
guest=$!

limit=$((SECONDS + 180))
while [ $SECONDS -lt $limit ]; do
  if ! kill -0 $guest 2> /dev/null; then
    tail -5 "$run/qemu.log" >&2
    grep -a '^desk:' "$run/console.log" 2> /dev/null | tail -5 >&2 || true
    desk_fail "the guest ended during its start; see $run/qemu.log and $run/console.log"
  fi
  if grep -aq '^desk: ready' "$run/console.log" 2> /dev/null; then
    for name in "${DESK_SOCKETS[@]}"; do chmod 600 "$run/$name"; done
    trap - EXIT INT TERM HUP
    echo "desk: ready, process $guest, folder $run"
    exit 0
  fi
  sleep 0.1
done
why=$(grep -a '^desk: not ready yet' "$run/console.log" 2> /dev/null | tail -1 || true)
desk_fail "the guest was not ready after 180 s and was ended; its last word: ${why:-none}; see $run/console.log"
