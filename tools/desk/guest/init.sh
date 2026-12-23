#!/bin/bash
# The guest's first program (there is no systemd): mounts, devices, Weston, Chrome, and a clean end.
PATH=/usr/sbin:/usr/bin:/sbin:/bin
bb=/usr/bin/busybox
mount -t proc -o nosuid,nodev,noexec proc /proc
mount -t sysfs -o nosuid,nodev,noexec sys /sys
ln -s /proc/self/fd /dev/fd
mkdir -p /dev/pts /dev/shm
mount -t devpts devpts /dev/pts
mount -t tmpfs -o mode=1777,nosuid,nodev shm /dev/shm
mount -t tmpfs -o nosuid,nodev run /run
mount -t tmpfs -o mode=1777,nosuid,nodev tmp /tmp
# Whatever Chrome writes outside its profile stays in memory: the system disk is not encrypted.
mount -t tmpfs -o size=512M,mode=755,nosuid,nodev,noexec home /home/desk
end() { echo "desk: $1"; sync; $bb poweroff -f; sleep 60; }

$bb hostname desk
$bb ip link set lo up
$bb ip link set eth0 up
$bb ip addr add 10.0.2.15/24 dev eth0
mount -t 9p -o trans=virtio,version=9p2000.L,ro,nosuid,nodev,noexec config /config || end "no config folder"
mount -t 9p -o trans=virtio,version=9p2000.L,ro,nosuid,nodev,noexec media /media || end "no media folder"

profile=/home/desk/profile
mkdir -p $profile /home/desk/.config/gtk-3.0 /home/desk/cache
printf '[Settings]\ngtk-dialogs-use-header=false\n' > /home/desk/.config/gtk-3.0/settings.ini
chown -R 1500:1500 /home/desk
e2fsck -p /dev/vdb > /tmp/profile-check.log 2>&1
[ $? -le 1 ] || end "the profile disk is damaged"
mount -t ext4 -o nosuid,nodev,noexec,noatime /dev/vdb $profile || end "no profile disk"
chown 1500:1500 $profile
chmod 700 $profile

# Without udev nobody tells Weston what the devices are. Only the guest's own keyboard, tablet and screen belong to the seat.
mkdir -p /run/udev/data /run/dbus /run/desk
install -d -m 700 -o 1500 -g 1500 /run/user/1500
for event in /sys/class/input/event*; do
  case $(cat "$event/device/name") in
    *[Kk]eyboard*) kind=$'E:ID_INPUT_KEY=1\nE:ID_INPUT_KEYBOARD=1' ;;
    *[Tt]ablet*) kind=E:ID_INPUT_MOUSE=1 ;;
    *) continue ;;
  esac
  printf 'I:1\nE:ID_INPUT=1\n%s\nG:seat\n' "$kind" > "/run/udev/data/c$(cat "$event/dev")"
done
for card in /sys/class/drm/card[0-9]; do printf 'I:1\nG:seat\nG:master-of-seat\n' > "/run/udev/data/c$(cat "$card/dev")"; done
for port in /sys/class/virtio-ports/*; do
  [ "$(cat "$port/name")" = desk.read ] || continue
  chown 1500 "/dev/$(basename "$port")"
  ln -s "/dev/$(basename "$port")" /run/desk/read
done
install -m 644 /config/policy.json /run/desk/policy.json  # /etc/opt/chrome/policies/managed/desk.json points there

LIBSEAT_BACKEND=builtin seatd -g desk > /tmp/seatd.log 2>&1 &
python3 -I /desk/power.py &
as_desk=(setpriv --reuid 1500 --regid 1500 --clear-groups --no-new-privs env -i PATH=$PATH HOME=/home/desk LANG=C.UTF-8 XDG_RUNTIME_DIR=/run/user/1500)
for _ in {1..50}; do [ -S /run/seatd.sock ] && break; sleep 0.1; done
"${as_desk[@]}" LIBSEAT_BACKEND=seatd weston --config=/desk/weston.ini --backend=drm --renderer=pixman --continue-without-input \
  --socket=wayland-desk --log=/tmp/weston.log > /dev/null 2>&1 &
for _ in {1..100}; do [ -S /run/user/1500/wayland-desk ] && break; sleep 0.1; done
[ -S /run/user/1500/wayland-desk ] || { cat /tmp/weston.log; end "Weston did not start"; }
"${as_desk[@]}" WAYLAND_DISPLAY=wayland-desk dbus-run-session -- /desk/session.sh
sync
umount $profile && echo "desk: profile closed"
end "stopped"
