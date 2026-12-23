#!/bin/bash
# Runs as the user desk inside Weston: the page reader and Chrome. Chrome is started again if it ends by itself.
export GDK_BACKEND=wayland GNOME_ACCESSIBILITY=1 ACCESSIBILITY_ENABLED=1 GTK_A11Y=atspi
profile=/home/desk/profile
rm -f $profile/Singleton*
while :; do python3 -I /desk/reader.py /run/desk/read 2>> /tmp/reader.log; sleep 0.5; done &
until [ -e /run/desk/stop ]; do
  google-chrome-stable --ozone-platform=wayland --kiosk --no-first-run --password-store=basic --disable-gpu --force-renderer-accessibility \
    --hide-crash-restore-bubble --disable-features=BackForwardCache --proxy-server=http://10.0.2.100:3128 --lang=en-US --user-data-dir=$profile --disk-cache-dir=/home/desk/cache \
    file:///config/start.html > /tmp/chrome.log 2>&1 &
  echo $! > /run/user/1500/chrome.pid
  wait $!
  echo "desk: Chrome ended with code $?"
  sleep 1
done
