# shellcheck shell=bash disable=SC2154
listed() { # WORDS [LINES_BEFORE]
  mkdir -p "$source/tools/outside"
  { head -c "${2:-0}" /dev/zero | tr '\0' '\n'; printf '# what the rows mean\n%s\n' "$1"; } > "$source/tools/outside/programs.tsv"
  made "$source" add tools
  made "$source" commit -q -m "programs ${1:0:20}"
}
row() { printf '%s\t%s\thttps://example.org/one.tgz\tbin/one' "$1" "$(printf '#!/bin/sh\n' | sha256sum | cut -d ' ' -f 1)"; }
holds() { # PLACE WORDS: the folder of the setting holds a program there
  mkdir -p "$work/toolchains/jui-tools/$(dirname "$1")"
  printf '%s\n' "$2" > "$work/toolchains/jui-tools/$1"
  chmod 755 "$work/toolchains/jui-tools/$1"
}
lines() { grep -c -F "$1" "$work/out" || true; }
last_line() { tail -n 1 "$work/out" | cut -c 1-"$1"; }
compared() {
  run --no-window --refresh 1
  await grep -q '^agents: ' "$work/out"
}
leaves() {
  kill -TERM "$runner"
  ended
  check "$1" 0 "$code"
}
unknown="launch: programs could not be compared"
wanted="launch: warning: JUI's main wants programs that FACTORY_TOOLCHAINS does not hold:"
compared
await grep -q "$unknown" "$work/out"
check "a main without a list cannot be compared, said last" "$unknown" "$(last_line "${#unknown}")"
listed "$(row small-1.2.3/bin/small)"$'\n'"$(row wide-1/wide)"
await grep -q "$wanted small-1.2.3 wide-1;" "$work/out"
await tip_is "$mirror" "$(commit_file "$source" one-more)"
await tip_is "$mirror" "$(commit_file "$source" two-more)"
check "programs that are not in the folder are said once" 1 "$(lines "$wanted small-1.2.3 wide-1;")"
leaves "and the factory goes on"
compared
await grep -q "$wanted small-1.2.3 wide-1;" "$work/out"
check "at the start it is the last line" "$wanted small-1.2.3 wide-1;" "$(last_line "$((${#wanted} + 20))")"
leaves "and the factory starts"
holds small-1.2.3/bin/small '#!/bin/sh'
compared
await grep -q "$wanted wide-1;" "$work/out"
leaves "only the one that is missing is named"
holds wide-1/wide '#!/bin/bash'
compared
await grep -q "$wanted wide-1;" "$work/out"
leaves "a program with another sum counts as missing"
holds wide-1/wide '#!/bin/sh'
compared
await tip_is "$mirror" "$(commit_file "$source" checked-all)"
await tip_is "$mirror" "$(commit_file "$source" checked-all-done)"
check "a folder with every program is no line" "0 0" "$(lines "$wanted") $(lines "$unknown")"
listed "$(row small-1.2.4/bin/small)"$'\n'"$(row wide-1/wide)"
await grep -q "$wanted small-1.2.4;" "$work/out"
leaves "a new version while it runs is said"
rm "$work/out"
mv "$source" "$work/gone"
compared
await grep -q "$wanted small-1.2.4;" "$work/out"
leaves "without the source the local copy is compared"
mv "$work/gone" "$source"
many="$(for number in {1..33}; do row "many-$number/one"; echo; done)"
strange=("$(row ../small-1.2.3/bin/small)" "$(row small-1.2.3/../../one)" "$(row "$(head -c 60000 /dev/zero | tr '\0' a)/one")" "small-1.2.3/bin/small" "$many")
for words in "${strange[@]}"; do
  listed "$words"
  compared
  await grep -q "$unknown" "$work/out"
  check "what is no list is none (${words:0:12})" "0 yes" "$(lines "$wanted") $([ "$(wc -c < "$work/out")" -lt 4096 ] && echo yes)"
  leaves "and the factory starts with it"
done
listed "$(row small-1.2.4/bin/small)" 65536
compared
await grep -q "$unknown" "$work/out"
check "a list of more than 64 KiB is not read" 0 "$(lines "$wanted")"
leaves "and that is no refusal"
large="$work/large" sum="$(printf '%064d' 0)"
mkdir -p "$large/tree/tools/outside" "$large/toolchains" "$large/archives"
for case in "256:is not the program" "257:holds no large of at most 256 MiB"; do
  truncate -s "${case%%:*}M" "$large/large"
  tar -czf "$large/archives/large.tgz" -C "$large" large
  printf 'large-1/large\t%s\thttps://example.org/large.tgz\tsha256:%s\tlarge\n' "$sum" "$(sha256sum < "$large/archives/large.tgz" | cut -d ' ' -f 1)" \
    > "$large/tree/tools/outside/programs.tsv"
  code=0
  "$here/../tools-folder" "$large/tree" "$large/toolchains" "$large/archives" "$large/out" > "$large/said" 2>&1 || code=$?
  check "a program of ${case%%:*} MiB" "1 1 none" "$code $(grep -c -F "${case#*:}" "$large/said") $([ -e "$large/out" ] || echo none)"
done
rm -rf "$large"
