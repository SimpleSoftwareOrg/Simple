#!/bin/bash
# Proves the viewer: first against a made-up console, then with a guest on the local test page. Opens no real site. Cleans up after itself.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/../lib.sh"
work=$DESK_HOME/viewertest.tmp
run=$work/run
failure=$DESK_HOME/viewertest-failure
desk_running && desk_fail "a guest is running; the test needs the desk for itself"
exec 8> "$DESK_HOME/selftest.lock"
flock -n 8 || desk_fail "another self-test is running"
site=
finish() {
  local code=$?
  trap - EXIT INT TERM
  [ $code = 0 ] || tail -n 5 "$run/viewer.log" "$run/viewer-errors.log" 2> /dev/null || true
  for folder in "$run" "$work/made-up"; do [ ! -s "$folder/viewer.lock" ] || flock -n "$folder/viewer.lock" true || kill "$(cat "$folder/viewer.lock")" 2> /dev/null || true; done
  [ $code = 0 ] || [ ! -d "$run" ] || desk_keep_evidence "$here/.." "$run" "$failure" "$work/site.log"
  "$here/../stop.sh" --now --run "$run" > /dev/null 2>&1 || true
  [ -z "$site" ] || kill "$site" 2> /dev/null || true
  "$here/../filter/filter.sh" stop viewertest > /dev/null 2>&1 || true
  "$here/../filter/world.sh" stop desk-world-viewertest || true
  rm -rf "$work"
  exit $code
}
trap finish EXIT
trap 'exit 130' INT TERM
rm -rf "$work" "$failure"
umask 077
mkdir -p "$work"
printf 'form.test.example\n' > "$work/hosts"
printf 'Test-%s' "$(head -c 12 /dev/urandom | od -An -tx1 | tr -d ' \n')" > "$work/password"

judged=$(desk_judged "$here/..")
echo "== judged: $judged"
echo "== without a guest"
sum=$(awk '$2 == "novnc" {print $6}' "$here/../versions.txt")
desk_sum_ok "$DESK_HOME/debs/$sum.deb" "$sum" || desk_fail "the pinned noVNC package is missing; run pins.sh and build.sh"
dpkg-deb -x "$DESK_HOME/debs/$sum.deb" "$work/novnc"
desk_checks "$work/checks" "$here/test/check.py" rules "$work" "$work/novnc/usr/share/novnc" 8>&-

echo "== with a guest"
"$here/../profile.sh" new "$work/key" "$work/profile.qcow2" > /dev/null
mkdir "$work/site"
"$here/../test/site.py" "$work/site/sock" "$work/site.log" 8>&- &
site=$!
"$here/../filter/world.sh" start desk-world-viewertest desk-filter:current "$work/world" "$work/site/sock"
DESK_FILTER_NETWORK=container:desk-world-viewertest "$here/../filter/filter.sh" start viewertest "$work/hosts"
"$here/../start.sh" --key "$work/key" --page https://form.test.example/ --filter "$DESK_HOME/filter/viewertest" \
  --profile "$work/profile.qcow2" --run "$run" 8>&-
desk_checks "$work/checks" "$here/test/check.py" guest "$work" 8>&-
[ "$(desk_judged "$here/..")" = "$judged" ] || desk_fail "the image or the scripts changed during the run"
echo "== PASSED to the end: $(grep -c '^  ok ' "$work/checks") checks; $judged"
