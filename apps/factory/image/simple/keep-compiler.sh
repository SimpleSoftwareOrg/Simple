#!/usr/bin/env bash
set -euo pipefail
usage="usage: keep-compiler.sh STORE WORK TAG"
store="${1:?$usage}" tag="${3:?$usage}"
work="$(readlink -e "${2:?$usage}")" || { echo "keep-compiler: no folder $2" >&2; exit 64; }
url="${KEEP_URL:-https://github.com/SimpleSoftwareOrg/Simple.git}"
here="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
downloads="$here/../factory-downloads"
tree="$work/simple"
exec 9> "$work/lock"
flock -n 9 || exit 0
say() {
  { printf '%s\n' "$*" > "$work/state.next" && mv "$work/state.next" "$work/state"; } || { rm -f "$work/state"; exit 1; }
}
wrong() {
  grep -qs "^$1 since " "$work/since" || date "+$1 since %d %b %H:%M" > "$work/since" || true
  say "$(cat "$work/since"): $2"
  exit 1
}
missing() { wrong MISSING "runs of Simple end at their start, because $*"; }
short() {
  [ -z "$new" ] || missing "$*"
  wrong MISSING "$*, so builds of Simple that need a new download fail"
}
plain() { HOME="$work" GIT_TERMINAL_PROMPT=0 git -c credential.helper= -C "$tree" "$@" 9>&-; }
bring() {
  plain fetch --quiet --depth 1 "$url" "$tip" && plain checkout --quiet --force --detach "$tip" \
    && plain submodule --quiet sync gate && plain submodule --quiet update --init --force --depth 1 gate
}
name_place() { place="$("$downloads" name "$tree/gate")" || missing "the gate of main names its compiler in a new way"; }
room() {
  local folder
  for folder in "$store" "$work"; do
    [ "$(df --output=avail -BG "$folder" | tail -n 1 | tr -dc 0-9)" -ge "${KEEP_FREE_GB:-10}" ] || short "less than ${KEEP_FREE_GB:-10} GB are free"
  done
}
take_away() { [ ! -d "$1" ] || { chmod -R u+w "$1" && rm -rf -- "$1"; }; }
boxes() { docker ps --quiet --filter 'name=^factory-' 9>&- || echo unknown; }
clear_old() {
  local mark old
  for mark in "$store/$place.main" "$store/$(cat "$work/place" 2> /dev/null).main"; do [ ! -e "$mark" ] || touch "$mark"; done
  echo "$place" > "$work/place"
  for mark in "$store"/trees/*.main; do
    old="${mark%.main}"
    [ -n "$(find "$mark" -mtime +7 2> /dev/null)" ] && [ -z "$(boxes)" ] || continue
    [ ! -d "$old" ] || mv -T "$old" "$old.gone"
    rm -f -- "$mark"
  done
  for old in "$store"/trees/*.gone; do take_away "$old"; done
}
store="$(readlink -e "$store")" || missing "there is no folder $1"
for left in "$work"/factory-compiler.* "$store"/trees/*.gone; do take_away "$left"; done
[ -d "$tree/.git" ] || git init --quiet "$tree"
tip="$(plain ls-remote "$url" refs/heads/main | cut -f 1)" || tip=""
[ -n "$tip" ] || { echo "keep-compiler: main cannot be read" >&2; exit 1; }
if [ "$(cat "$work/tip" 2> /dev/null)" = "$tip" ]; then name_place; else place=""; fi
behind=""
if [ -z "$place" ] || [ ! -d "$store/$place" ]; then
  behind=yes
  rm -f "$work/tip"
  bring || wrong UNKNOWN "the gate of main cannot be fetched"
  name_place
fi
clear_old
if [ -n "$behind" ]; then
  new=""
  [ -d "$store/$place" ] || new=yes
  room
  if [ -n "$new" ]; then
    say "is being laid since $(date '+%d %b %H:%M'): runs of Simple that start now end at once"
  fi
  "$downloads" fetch "$tree/gate" "$store" >&2 9>&- || short "a pinned download cannot be fetched"
  TMPDIR="$work" "$here/unpack-compiler.sh" "$tag" "$tree" "$store" >&2 9>&- || missing "it was not unpacked, or it is not the one of the gate's list"
  [ -z "$new" ] || touch "$store/$place.main"
  echo "$tip" > "$work/tip"
fi
rm -f "$work/since"
say "is there: ${place#trees/}"
