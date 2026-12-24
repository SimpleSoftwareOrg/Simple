#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tool="$here/../tools-folder"
work="$(mktemp -d "${TMPDIR:-/tmp}/tools-folder-test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
check() {
  local name="$1" want="$2" have="$3"
  [ "$have" = "$want" ] || { echo "tools_folder_test: $name is \"$have\", not \"$want\"" >&2; exit 1; }
  echo "tools_folder_test: $name ok"
}
mkdir -p "$work/tree/tools/web" "$work/toolchains/deep" "$work/package/bin" "$work/other/package/bin" "$work/out"
printf 'compiler\n' > "$work/toolchains/llvm.tar"
printf 'inner\n' > "$work/toolchains/deep/file"
printf '#!/bin/sh\necho 9.8.7\n' > "$work/package/bin/esbuild"
printf 'changed\n' > "$work/other/package/bin/esbuild"
tar -czf "$work/right.tgz" -C "$work" package/bin/esbuild
tar -czf "$work/wrong.tgz" -C "$work/other" package/bin/esbuild
sum="$(openssl dgst -sha512 -binary "$work/right.tgz" | base64 -w0)"
pins() { printf '#!/usr/bin/env bash\n%s\n%s\n' "$1" "$2" > "$work/tree/tools/web/minify.sh"; }
made() { # NAME PACKAGE: the exit code, and what stands in the output folder
  local code=0
  "$tool" "$work/tree" "$work/toolchains" "$2" "$work/out/$1" > /dev/null 2>&1 || code=$?
  echo "$code $(cd "$work/out" && find . -mindepth 1 -maxdepth 1 | sort | tr '\n' ' ')"
}
good_version='version="9.8.7"' good_sum="integrity=\"$sum\""

pins "$good_version" "$good_sum"
check "another package makes nothing" "1 " "$(made box "$work/wrong.tgz")"
pins "url=x" "$good_sum"
check "no version makes nothing" "1 " "$(made box "$work/right.tgz")"
pins 'version="9.8.7/../../.."' "$good_sum"
check "a version that is not digits and dots makes nothing" "1 " "$(made box "$work/right.tgz")"
pins "$(printf 'version="9.8.\xC2\xB2"')" "$good_sum"
check "other digits than 0 to 9 make nothing" "1 " "$(LC_ALL=en_US.UTF-8 made box "$work/right.tgz")"
pins 'version="123456.8.7"' "$good_sum"
check "a long number makes nothing" "1 " "$(made box "$work/right.tgz")"
pins "$good_version" 'integrity="$(cat sum)"'
check "a sum that is no sum makes nothing" "1 " "$(made box "$work/right.tgz")"
pins "$good_version" "$good_sum
$good_sum"
check "a sum named twice makes nothing" "1 " "$(made box "$work/right.tgz")"
pins "$good_version" "$good_sum"
ln -s /etc/hostname "$work/toolchains/deep/link"
check "a link among the toolchains makes nothing" "1 " "$(made box "$work/right.tgz")"
rm "$work/toolchains/deep/link"
check "the folder is made" "0 ./box " "$(made box "$work/right.tgz")"
check "with the toolchains and the program alone" \
  "deep/file jui-tools/esbuild-9.8.7/package/bin/esbuild llvm.tar " "$(cd "$work/out/box" && find . -type f -printf '%P\n' | sort | tr '\n' ' ')"
check "the program starts" 9.8.7 "$("$work/out/box/jui-tools/esbuild-9.8.7/package/bin/esbuild")"
check "no file is a link to the source" 1 "$(stat -c %h "$work/out/box/llvm.tar")"
printf 'kept\n' > "$work/out/box/mine"
check "an existing folder is not touched" "1 ./box " "$(made box "$work/right.tgz")"
check "and keeps what it holds" kept "$(cat "$work/out/box/mine")"
pins "$good_version" "integrity=\"sha512-$sum\""
check "the sum may carry its name" "0 ./box ./second " "$(made second "$work/right.tgz")"
echo "tools_folder_test: ok"
