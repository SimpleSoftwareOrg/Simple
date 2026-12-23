#!/bin/bash
# Builds the guest image from the packages in versions.txt. No root: the packages are installed in a container without network.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/lib.sh"
umask 022
[ "${1:-}" = "" ] || desk_fail "build.sh takes no arguments"
[ -f "$here/versions.txt" ] || desk_fail "versions.txt is missing; run pins.sh first"
mkdir -p "$DESK_HOME/debs"
space_for() { desk_space_ok "$DESK_HOME" "$1" || desk_fail "$DESK_HOME has $(desk_free_gb "$DESK_HOME") GB free; this step needs $((DESK_MIN_FREE_GB + $1))"; }
space_for 1  # packages
desk_running && desk_fail "a guest is running; stop it before the build"
exec 7> "$DESK_BUILD_LOCK"
flock -n 7 || desk_fail "another build or pins.sh is running"
stage=$DESK_HOME/build.tmp
base=desk-build:$$
trap 'docker image rm -f "$base" > /dev/null 2>&1; rm -rf "$stage"' EXIT
rm -rf "$stage"
mkdir -p "$stage"/{packages,out,seed/bin,seed/debs}

echo "== packages: download what is missing, check every SHA-256"
: > "$stage/packages/base.list"; : > "$stage/packages/rest.list"; : > "$stage/packages/kernel.list"
while read -r source name _ _ _ sum address; do
  file=$DESK_HOME/debs/$sum.deb
  [ -f "$file" ] || desk_fetch "$address" "$sum" "$file" || desk_fail "$name is not at its address, or not the pinned file; run pins.sh"
  echo "$sum  $file" >> "$stage/sums"
  [ "$name" = busybox-static ] && busybox=$file
  case $source in base | kernel) list=$source ;; debian | google) list=rest ;; *) continue ;; esac
  ln "$file" "$stage/packages/$sum.deb"
  echo "$sum.deb" >> "$stage/packages/$list.list"
done < <(grep -v '^#' "$here/versions.txt")
sha256sum --quiet -c "$stage/sums" || desk_fail "a package does not match versions.txt; delete it from $DESK_HOME/debs"

echo "== install"
space_for 5
dpkg-deb -x "$busybox" "$stage/seed/debs"
cp "$stage/seed/debs/usr/bin/busybox" "$stage/seed/bin/busybox"
ln -s busybox "$stage/seed/bin/sh"
tar -c -C "$stage/seed" --owner=0 --group=0 bin | docker import - "$base" > /dev/null
docker run --rm --network none --memory 5g --pids-limit 512 --security-opt no-new-privileges -e OWNER="$(id -u):$(id -g)" \
  -v "$stage/packages:/packages:ro" -v "$here/guest:/guest:ro" -v "$stage/out:/out" "$base" /bin/sh /guest/install.sh |
  mke2fs -q -t ext4 -m 0 -L desk-system -d - "$stage/out/system.raw" 4G
echo "== compress"
qemu-img convert -O qcow2 -o compression_type=zstd -c "$stage/out/system.raw" "$stage/out/system.qcow2"
rm "$stage/out/system.raw"
cp "$here/versions.txt" "$stage/out/versions.txt"
(cd "$stage/out" && sha256sum system.qcow2 vmlinuz initrd.img > SHA256SUMS)
mkdir -p "$DESK_IMAGE"
exec 9> "$DESK_LOCK"
flock -w 60 9 && ! desk_guest_left || desk_fail "a guest was started during the build; the old image stays"
mv "$stage"/out/* "$DESK_IMAGE/"
echo "== done: $DESK_IMAGE"
(cd "$DESK_IMAGE" && stat -c '%s bytes  %n' system.qcow2 vmlinuz initrd.img && cat SHA256SUMS)
