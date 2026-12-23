#!/bin/sh
# Runs in the build container, which holds only busybox: makes the system in /system and writes it as a tar to standard output.
# /packages: base.list, rest.list, kernel.list and the packages. /guest: this folder. /out: kernel and start disk.
set -eu
exec 3>&1 1>&2
bb=/bin/busybox
$bb mkdir -p /system
for deb in $($bb cat /packages/base.list); do $bb ar p "/packages/$deb" data.tar.xz | $bb unxz | $bb tar -x -C /system; done
$bb mkdir -p /system/packages /system/etc/dpkg/dpkg.cfg.d /system/etc/default
for pair in "null 1 3" "zero 1 5" "random 1 8" "urandom 1 9"; do
  set -- $pair
  [ -e "/system/dev/$1" ] || $bb mknod -m 666 "/system/dev/$1" c "$2" "$3"
done
$bb ln -s /proc/self/fd /system/dev/fd
printf 'path-exclude=/usr/share/doc/*\npath-exclude=/usr/share/man/*\npath-exclude=/usr/share/info/*\npath-exclude=/usr/share/locale/*\npath-include=/usr/share/locale/locale.alias\nforce-unsafe-io\n' \
  > /system/etc/dpkg/dpkg.cfg.d/desk
printf 'repo_add_once="false"\nrepo_reenable_on_distupgrade="false"\n' > /system/etc/default/google-chrome
$bb printf 'root:x:0:0:root:/root:/bin/bash\n' > /system/etc/passwd
$bb printf 'root:x:0:\nmail:x:8:\nutmp:x:43:\n' > /system/etc/group
$bb touch /system/var/lib/dpkg/status
for list in base rest; do
  for deb in $($bb cat /packages/$list.list); do $bb cp "/packages/$deb" /system/packages/; done
  $bb chroot /system /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin LANG=C.UTF-8 DEBIAN_FRONTEND=noninteractive DEBCONF_NONINTERACTIVE_SEEN=true \
    /bin/sh -c 'dpkg --force-depends --unpack /packages/*.deb > /tmp/unpack.log 2>&1 && dpkg --configure -a > /tmp/configure.log 2>&1 && rm -rf /packages/* || { tail -40 /tmp/*.log; exit 1; }'
done
$bb chroot /system /usr/bin/dpkg --audit

echo "== kernel and start disk"
$bb mkdir -p /kernel /start/bin /start/modules /start/proc /start/sys /start/dev /start/root
for deb in $($bb cat /packages/kernel.list); do $bb ar p "/packages/$deb" data.tar.xz | $bb unxz | $bb tar -x -C /kernel; done
version=$($bb ls /kernel/usr/lib/modules)
$bb mkdir -p /system/lib/modules
$bb mv "/kernel/usr/lib/modules/$version" /system/usr/lib/modules/
$bb chroot /system depmod "$version"
for module in virtio_pci virtio_blk ext4 virtio_net virtio_gpu virtio_input evdev button virtio_console 9pnet_virtio 9p; do
  $bb chroot /system modprobe --set-version "$version" --show-depends $module
done | $bb awk '$1=="insmod" && !seen[$2]++ {print $2}' > /start/order
while read -r path; do
  name=$($bb basename "$path" .xz)
  case $path in *.xz) $bb unxz -c "/system$path" > "/start/modules/$name" ;; *) $bb cp "/system$path" "/start/modules/$name" ;; esac
  echo "$name" >> /start/modules/order
done < /start/order
$bb rm -rf /start/order /system/usr/lib/modules
$bb cp /system/usr/bin/busybox /start/bin/busybox
$bb cp /guest/boot.sh /start/init
$bb chmod 755 /start/init
for name in sh mount umount insmod sleep poweroff switch_root; do $bb ln -s busybox /start/bin/$name; done
(cd /start && $bb find . | $bb cpio -o -H newc 2> /dev/null | $bb gzip -9) > /out/initrd.img
$bb cp /kernel/boot/vmlinuz-* /out/vmlinuz

echo "== the desk's own files"
$bb mkdir -p /system/desk /system/etc/xkb/symbols /system/etc/opt/chrome/policies/managed /system/home/desk /system/config /system/media
$bb ln -s /run/desk/policy.json /system/etc/opt/chrome/policies/managed/desk.json
for name in init.sh session.sh reader.py power.py weston.ini; do $bb install -m 755 "/guest/$name" "/system/desk/$name"; done
$bb install -m 644 /guest/xkb-desk /system/etc/xkb/symbols/desk
echo 'desk:x:1500:1500::/home/desk:/bin/bash' >> /system/etc/passwd
echo 'desk:x:1500:' >> /system/etc/group
$bb find /system -xdev -type f -perm /6000 ! -name chrome-sandbox -exec $bb chmod ug-s {} +
$bb rm -rf /system/packages /system/tmp/* /system/var/cache/* /system/var/log/* /system/etc/cron.daily/google-chrome /system/dev/*
$bb chown "$OWNER" /out/vmlinuz /out/initrd.img
echo "== writing the system"
$bb chroot /system tar -c --one-file-system --numeric-owner --exclude=./proc/* --exclude=./sys/* --sort=name -C / . >&3
