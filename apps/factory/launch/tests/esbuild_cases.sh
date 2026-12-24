# shellcheck shell=bash disable=SC2154
pinned() {
  mkdir -p "$source/tools/web"
  printf '#!/bin/sh\nversion="%s"\n' "$1" > "$source/tools/web/minify.sh"
  made "$source" add tools
  made "$source" commit -q -m "esbuild $1"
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
unknown="launch: esbuild could not be compared"
wanted="launch: warning: JUI's main wants esbuild"
compared
await grep -q "$unknown" "$work/out"
check "a main without a version cannot be compared, said last" "$unknown" "$(last_line "${#unknown}")"
pinned 1.2.3
await grep -q "$wanted 1.2.3" "$work/out"
await tip_is "$mirror" "$(commit_file "$source" one-more)"
sleep 2
check "a version that is not in the folder is said once" 1 "$(lines "$wanted 1.2.3")"
leaves "and the factory goes on"
compared
await grep -q "$wanted 1.2.3" "$work/out"
check "at the start it is the last line" "$wanted 1.2.3" "$(last_line "$((${#wanted} + 6))")"
leaves "and the factory starts"
mkdir -p "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin"
printf '#!/bin/sh\n' > "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin/esbuild"
chmod 755 "$work/toolchains/jui-tools/esbuild-1.2.3/package/bin/esbuild"
compared
sleep 2
check "the version that is in the folder is no line" 0 "$(lines esbuild)"
pinned 1.2.4
await grep -q "$wanted 1.2.4" "$work/out"
leaves "a new version while it runs is said"
pinned "../../1.2.3"
rm "$work/out"
mv "$source" "$work/gone"
compared
await grep -q "$wanted 1.2.4" "$work/out"
leaves "without the source the local copy is compared"
mv "$work/gone" "$source"
compared
await grep -q "$unknown" "$work/out"
check "a version that is a path is none" 0 "$(lines "$wanted")"
leaves "and it is no refusal"
