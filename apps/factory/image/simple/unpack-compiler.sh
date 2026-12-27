#!/usr/bin/env bash
set -euo pipefail
usage="usage: unpack-compiler.sh TAG TREE STORE"
tag="${1:?$usage}" tree="${2:?$usage}" store="$(readlink -e "${3:?$usage}")"
tools="$tree/gate/toolchains"
manifest="$tools/llvm.manifest"
totals="$(sha256sum "$manifest" "$tools/BUCK" "$tools/fetch.bzl" | cut -d ' ' -f 1)"
place="$store/trees/$(sha256sum <<< "$totals" | cut -d ' ' -f 1)"
right() { python3 -I "$tools/verify_tree.py" verify "$1" "$manifest" /dev/null; }
if [ -d "$place" ]; then
  right "$place" || { echo "unpack-compiler: $place is not the compiler of this gate: take that folder away and call again" >&2; exit 1; }
  echo "$place"
  exit 0
fi
work="$(mktemp -d "${TMPDIR:-/tmp}/factory-compiler.XXXXXX")"
part="$place.part.$$"
name="factory-compiler-$$"
clean() {
  docker rm -f "$name" > /dev/null 2>&1 || true
  for left in "$work" "$part"; do
    [ ! -e "$left" ] || { chmod -R u+w "$left" && rm -rf -- "$left"; }
  done
}
trap clean EXIT
mkdir -p "$store/trees" "$work/cache" "$work/repo"
cp -R "$tree/." "$work/repo"
mkdir -p "$work/repo/gate/toolchains/prefetched"
docker run --rm --init --name "$name" --user="$(id -u):$(id -g)" --cap-drop=ALL --security-opt=no-new-privileges --read-only \
  --tmpfs=/tmp:rw,nosuid,nodev,size=1073741824 --network=none --env=HOME=/tmp/home --env=TMPDIR=/cache --memory=8589934592 \
  --memory-swap=8589934592 --volume="$work/repo:/work/repo" --volume="$work/cache:/cache" \
  --volume="$store:/work/repo/gate/toolchains/prefetched:ro" --workdir=/work/repo "$tag" bash -euc '
    factory-downloads archives gate gate/toolchains/prefetched
    gate/tools/buck2 build --config-file .github/ci/local.buckconfig --out /cache/tree toolchains//:llvm
    gate/tools/buck2 kill' >&2
mv "$work/cache/tree" "$part"
right "$part"
chmod -R a-w,a+rX "$part"
mv -T "$part" "$place"
echo "$place"
