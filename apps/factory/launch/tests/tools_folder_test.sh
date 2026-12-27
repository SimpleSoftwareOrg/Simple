#!/usr/bin/env bash
# tools_folder_test.sh [lists|archives|links|folder]: one part, or all of them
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
mkdir -p "$work/tree/tools/outside" "$work/toolchains/deep" "$work/toolchains/jui-tools/old" "$work/archives" "$work/out"
printf 'compiler\n' > "$work/toolchains/llvm.tar"
printf 'inner\n' > "$work/toolchains/deep/file"
printf 'old\n' > "$work/toolchains/jui-tools/old/program"
packed() { # ARCHIVE MEMBER WORDS
  mkdir -p "$work/pack/$(dirname "$2")"
  printf '#!/bin/sh\necho %s\n' "$3" > "$work/pack/$2"
  tar -czf "$work/archives/$1" -C "$work/pack" "$2"
}
packed small-9.8.7.tgz package/bin/small 9.8.7
packed wide-1.tar.gz wide-1/bin/wide first
sum_of() { sha256sum < "$work/pack/$1" | cut -d ' ' -f 1; }
row() { printf '%s\t%s\thttps://example.org/%s\t%s\t%s\n' "$@"; }
small_packed="sha512:$(printf '%b' "$(sha512sum < "$work/archives/small-9.8.7.tgz" | cut -d ' ' -f 1 | sed 's/../\\x&/g')" | base64 -w0)"
wide_packed="sha256:$(sha256sum < "$work/archives/wide-1.tar.gz" | cut -d ' ' -f 1)"
small="$(row small-9.8.7/package/bin/small "$(sum_of package/bin/small)" @scope/small/-/small-9.8.7.tgz "$small_packed" package/bin/small)"
wide="$(row wide-1/bin/wide "$(sum_of wide-1/bin/wide)" v1/wide-1.tar.gz "$wide_packed" wide-1/bin/wide)"
listed() { printf '# what the rows mean\n' > "$work/tree/tools/outside/programs.tsv"; printf '%s\n' "$@" >> "$work/tree/tools/outside/programs.tsv"; }
made() { # NAME: the exit code, and what stands in the output folder
  local code=0
  "$tool" "$work/tree" "$work/toolchains" "$work/archives" "$work/out/$1" > "$work/said" 2>&1 || code=$?
  echo "$code $(cd "$work/out" && find . -mindepth 1 -maxdepth 1 | sort | tr '\n' ' ')"
}
nothing() { # NAME WORDS: no folder is made, and the reason is said
  check "$1" "1 " "$(made box)"
  check "$1, and it says so" 1 "$(grep -c -F -- "$2" "$work/said")"
}
lists() {
  nothing "no list makes nothing" "programs.tsv"
  listed
  nothing "an empty line is no row" "is not PLACE"
  printf '# only words\n' > "$work/tree/tools/outside/programs.tsv"
  nothing "a list without a row makes nothing" "names no program"
  listed "$small" "${wide/wide-1.tar.gz/wide-2.tar.gz}" "${small//small-/other-}"
  nothing "every missing archive is named at once" "has no archive for: wide-1/bin/wide other-9.8.7/package/bin/small"
  for packed in "" "$(printf '%064d' 0)" sha256:12; do
    listed "$(row wide-1/bin/wide "$(sum_of wide-1/bin/wide)" wide-1.tar.gz "$packed" wide-1/bin/wide)"
    nothing "the sum '${packed:0:12}' of an archive is none" "is not PLACE"
  done
  mapfile -t many < <(for number in {1..33}; do printf '%s\n' "${small/small-/small$number-}"; done)
  listed "${many[@]}"
  nothing "a list of 33 programs makes nothing" "more than 32 programs"
  listed "$small" "$small"
  nothing "a place that stands twice makes nothing" "stands twice"
  for place in ../small small /small/one small/../../one 'small one/two'; do
    listed "$(row "$place" "$(sum_of package/bin/small)" small-9.8.7.tgz "$small_packed" package/bin/small)"
    nothing "the place $place makes nothing" "is not PLACE"
  done
  listed "$small" "$(head -c 66000 /dev/zero | tr '\0' '#')"
  nothing "a list of more than 64 KiB makes nothing" "longer than 64 KiB"
}
archives() {
  listed "$small" "$(row wide-1/bin/wide "$(printf '%064d' 0)" wide-1.tar.gz "$wide_packed" wide-1/bin/wide)"
  nothing "a second program with another sum makes nothing" "is not the program"
  listed "$small" "$(row wide-1/bin/wide "$(sum_of wide-1/bin/wide)" wide-1.tar.gz "$wide_packed" wide-1/bin/none)"
  nothing "an archive without the member makes nothing" "holds no wide-1/bin/none"
  for packed in "sha256:$(printf '%064d' 0)" "sha512:$(head -c 64 /dev/zero | base64 -w0)"; do
    listed "$small" "$(row wide-1/bin/wide "$(sum_of wide-1/bin/wide)" wide-1.tar.gz "$packed" wide-1/bin/wide)"
    nothing "an archive with another ${packed%%:*} makes nothing" "is not the archive"
  done
}
links() {
  listed "$small" "$wide"
  for target in /etc/hostname ../../../archives/wide-1.tar.gz nowhere; do
    ln -s "$target" "$work/toolchains/deep/link"
    nothing "a link to $target makes nothing" "deep/link is a link"
    rm "$work/toolchains/deep/link"
  done
}
folder() {
  listed "$small" "$wide"
  ln -s ../llvm.tar "$work/toolchains/deep/link"
  check "the folder is made" "0 ./box " "$(umask 077; made box)"
  check "for every user of the machine to read" "755 755 644" \
    "$(cd "$work/out/box" && stat -c %a . jui-tools/wide-1/bin/wide llvm.tar | tr '\n' ' ' | sed 's/ $//')"
  check "with the toolchains and every program of the list, and nothing older" \
    "deep/file jui-tools/small-9.8.7/package/bin/small jui-tools/wide-1/bin/wide llvm.tar " \
    "$(cd "$work/out/box" && find . -type f -printf '%P\n' | sort | tr '\n' ' ')"
  check "a link inside the toolchains stays one" ../llvm.tar "$(readlink "$work/out/box/deep/link")"
  check "both programs start" "9.8.7 first" "$("$work/out/box/jui-tools/small-9.8.7/package/bin/small") $("$work/out/box/jui-tools/wide-1/bin/wide")"
  check "no file is a link to the source" 1 "$(stat -c %h "$work/out/box/llvm.tar")"
  printf 'kept\n' > "$work/out/box/mine"
  check "an existing folder is not touched" "1 ./box " "$(made box)"
  check "and that is said" 1 "$(grep -c "exists already" "$work/said")"
  check "and keeps what it holds" kept "$(cat "$work/out/box/mine")"
}
for part in "${@:-lists archives links folder}"; do
  for step in $part; do "$step"; done
done
echo "tools_folder_test: ok"
