# shellcheck shell=bash disable=SC2154
pinned() { # VERSION [LINES_BEFORE]
  mkdir -p "$source/tools/web"
  { head -c "${2:-0}" /dev/zero | tr '\0' '\n'; printf 'version="%s"\n' "$1"; } > "$source/tools/web/minify.sh"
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
strange=("1.2.$(printf '\xC2\xB2')" "$(head -c 60000 /dev/zero | tr '\0' 1).2.3" 123456.2.3)
for version in "${strange[@]}"; do
  pinned "$version"
  LC_ALL=en_US.UTF-8 compared
  await grep -q "$unknown" "$work/out"
  check "no other digits and no long numbers (${version:0:8})" "0 yes" "$(lines "$wanted") $([ "$(wc -c < "$work/out")" -lt 4096 ] && echo yes)"
  leaves "and the factory starts with it"
done
pinned 1.2.4 65536
compared
await grep -q "$unknown" "$work/out"
check "a script of more than 64 KiB is not read" 0 "$(lines "$wanted")"
leaves "and that is no refusal"
