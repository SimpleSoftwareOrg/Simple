#!/bin/sh
# First program of the start disk: loads the drivers, opens the system disk read only and hands over to init.sh.
mount -t proc proc /proc
mount -t sysfs sys /sys
mount -t devtmpfs dev /dev
while read -r module; do insmod "/modules/$module" || echo "desk: driver $module failed"; done < /modules/order
tries=0
until [ -b /dev/vda ] || [ $tries -ge 50 ]; do sleep 0.1; tries=$((tries + 1)); done
mount -t ext4 -o ro /dev/vda /root || { echo "desk: no system disk"; poweroff -f; }
umount /proc /sys
mount --move /dev /root/dev
exec switch_root /root /desk/init.sh
