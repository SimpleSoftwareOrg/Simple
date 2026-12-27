#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
here="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
image="factory-run@sha256:$(printf '%064d' 7)"
code=0

fail() {
  echo "package_test: $*" >&2
  tail -n 5 "$work/err" >&2 || true
  exit 1
}
ok() { echo "package_test: $1 ok"; }
run() {
  code=0
  "$@" > "$work/out" 2> "$work/err" || code=$?
}
refused() {
  [ "$code" = 2 ] || fail "$1: ended with $code, not 2"
  grep -qF -- "$2" "$work/err" || fail "$1: does not say \"$2\""
}

stand_ins() {
  mkdir -p "$work/bin"
  printf '#!/bin/sh\necho "$*" >> %s/docker\n[ ! -e %s/no-image ]\n' "$work" "$work" > "$work/bin/docker"
  chmod 755 "$work/bin/docker"
  export PATH="$work/bin:$PATH"
}

make_tree() {
  local name kind from
  mkdir -p "$1/apps/factory"
  cp -r "$here" "$1/apps/factory/package"
  while read -r name kind from; do
    [ "$kind" = tree ] || continue
    mkdir -p "$(dirname "$1/$from")"
    echo "made up: $name" > "$1/$from"
  done < "$here/parts.txt"
  cat > "$1/apps/factory/keep/keep" <<'L'
#!/bin/sh
here="$(dirname "$0")"
{
  echo "pid $$"
  for word in "$@"; do echo "word $word"; done
  cat "$here/leaks/factory-scan"
} > "$LAUNCHED"
{ echo ready >&3; } 2> /dev/null
exit 0
L
  git -C "$1" init -q -b main
  commit "$1" one
}

commit() {
  git -C "$1" add -A
  git -C "$1" -c user.name=made-up -c user.email=made-up@example.invalid commit -q --allow-empty -m "$2"
}

make_programs() {
  local name kind from
  mkdir -p "$1"
  while read -r name kind from; do
    [ "$kind" != program ] || echo "built: $from" > "$1/$from"
  done < "$here/parts.txt"
  git -C "$2" rev-parse HEAD > "$1/sha"
}

pack() {
  local tree="$1" folder="$2"
  shift 2
  run "$tree/apps/factory/package/package" --tree "$tree" --programs "$work/programs" --gitleaks "$work/gitleaks" --image "$image" --folder "$folder" "$@"
}

packed() {
  pack "$@"
  [ "$code" = 0 ] || fail "a good package ended with $code"
  version="$(cat "$work/out")"
  start="$2/app/$version"
}

digest_in() { sed -n "s,^#: part \([0-9a-f]*\) $2\$,\1,p" "$1"; }

nothing_ran() { [ ! -e "$LAUNCHED" ] || fail "$1: keep ran"; }

test_same_digest() {
  local first
  packed "$tree" "$work/one" --window "$work/window"
  first="$version"
  [ "$(sha256sum < "$start" | cut -d ' ' -f 1)" = "$version" ] || fail "the name of the start file is not its digest"
  git clone -q "$tree" "$work/again"
  touch -d 2001-01-01 "$work"/programs/* "$work"/window/fonts/*
  packed "$work/again" "$work/two" --window "$work/window"
  [ "$version" = "$first" ] || fail "two packages of one commit have two digests"
  packed "$tree" "$work/one" --window "$work/window"
  [ "$version" = "$first" ] || fail "the same package made twice in one folder has two digests"
  [ "$(stat -c %a "$start")" = 700 ] || fail "the start file has a wrong mode"
  [ ! -s "$work/err" ] || fail "a good package says something"
  [ -n "$(digest_in "$start" window/fonts/a.ttf)" ] || fail "the window is no part"
  ! grep -qF "$work" "$start" || fail "a path of this machine is in the start file"
  echo more >> "$work/programs/factory-disk"
  packed "$tree" "$work/two" --window "$work/window"
  [ "$version" != "$first" ] || fail "another program has the same digest"
  echo "built: factory-disk" > "$work/programs/factory-disk"
  ok "the same digest for the same commit"
}

test_source() {
  echo x > "$tree/x"
  pack "$tree" "$work/bad"
  refused "a tree with a new file" "is not clean"
  rm "$tree/x"
  echo "$(printf '%040d' 1)" > "$work/programs/sha"
  pack "$tree" "$work/bad"
  refused "programs of another commit" "does not name the commit"
  git -C "$tree" rev-parse HEAD > "$work/programs/sha"
  mv "$work/programs/factory-said" "$work/said"
  pack "$tree" "$work/bad"
  refused "a program that was not built" "part leaks/factory-said-words is missing"
  mv "$work/said" "$work/programs/factory-said"
  git clone -q --depth 1 "file://$tree" "$work/shallow"
  pack "$work/shallow" "$work/bad"
  refused "a shallow checkout" "only a part of the history"
  run "$here/package" --tree "$tree" --programs "$work/programs" --gitleaks "$work/gitleaks" --image "$image" --folder "$work/bad"
  refused "the package program of another tree" "of $tree itself"
  image=factory-run:1 pack "$tree" "$work/bad"
  refused "an image without a digest" "--image takes"
  echo made-up > "$work/window/a b"
  pack "$tree" "$work/bad" --window "$work/window"
  refused "a name with a space" "a name takes letters"
  rm "$work/window/a b"
  ln -s fonts "$work/window/link"
  pack "$tree" "$work/bad" --window "$work/window"
  refused "a window with a link" "neither a file nor a folder: ./link"
  rm "$work/window/link"
  if [ "$(id -u)" != 0 ]; then
    chmod 000 "$work/window/fonts"
    pack "$tree" "$work/bad" --window "$work/window"
    chmod 755 "$work/window/fonts"
    refused "a window that cannot be read whole" "cannot be read whole"
  fi
  mkdir "$work/empty"
  pack "$tree" "$work/bad" --window "$work/empty"
  refused "an empty window" "holds no file"
  git clone -q "$tree" "$work/ignored"
  git -C "$work/ignored" rm -q --cached apps/factory/leaks/no.key
  echo no.key > "$work/ignored/.gitignore"
  commit "$work/ignored" "a file that is not in the commit"
  git -C "$work/ignored" rev-parse HEAD > "$work/programs/sha"
  pack "$work/ignored" "$work/bad"
  refused "a part outside of the commit" "apps/factory/leaks/no.key is not in the commit"
  git -C "$tree" rev-parse HEAD > "$work/programs/sha"
  [ -z "$(ls -A "$work/bad/app")" ] || fail "a refused package left a start file"
  ok "only a clean commit with its own programs"
}

test_start() {
  packed "$tree" "$work/live"
  printf 'FACTORY_ENGINE=agy\nFACTORY_SCAN_FILE=/old/scan\nFACTORY_AGENT_IMAGE=old' > "$work/settings"
  run "$start" --dir "$work/state dir" --settings "$work/settings" --no-window --factory /other 3> "$work/pipe"
  [ "$code" = 0 ] || fail "a good version ended with $code"
  grep -qx ready "$work/pipe" || fail "keep does not get the pipe of the starter"
  local place="$work/live/open/$version"
  printf 'word %s\n' --dir "$work/state dir" --no-window --factory /other --factory "$place/factory" --settings "$place.settings" > "$work/wanted"
  grep '^word' "$LAUNCHED" | cmp -s - "$work/wanted" || fail "keep got other words"
  printf 'FACTORY_ENGINE=agy\n\nFACTORY_AGENT_IMAGE=%s\nFACTORY_SCAN_FILE=%s\n' "$image" "$place/leaks/factory-scan" > "$work/wanted"
  cmp -s "$work/wanted" "$place.settings" || fail "keep got other settings"
  grep -qx "made up: leaks/factory-scan" "$LAUNCHED" || fail "the scan does not lie beside keep"
  [ "$(find "$place" -type f | wc -l)" = "$(grep -c . "$here/parts.txt")" ] || fail "the folder of the version holds other files than its list"
  [ "$(stat -c %a "$place/factory")" = 555 ] || fail "a program has a wrong mode"
  printf 'A=/x\351\nB=2\n' > "$work/latin"
  LC_ALL=C.UTF-8 run "$start" --settings "$work/latin"
  [ "$(LC_ALL=C grep -ac '^[AB]=' "$place.settings")" = 2 ] || fail "a line that is no UTF-8 is lost"
  echo old > "$place/left-over"
  "$start" --settings "$work/settings" &
  wait $! || fail "a second start of the same version failed"
  grep -qx "pid $!" "$LAUNCHED" || fail "keep is another process than the start file"
  [ ! -e "$place/left-over" ] || fail "an old file stays beside the parts"
  rm "$LAUNCHED"
  run "$start" --settings "$work/none"
  refused "no settings" "give --settings FILE"
  nothing_ran "no settings"
  ok "a whole version starts as keep"
}

test_parts() {
  local digest name kept="$work/kept"
  while read -r digest name; do
    mv "$work/live/parts/$digest" "$kept"
    run "$start" --settings "$work/settings"
    refused "$name is gone" "part $name is missing ($digest)"
    { cat "$kept"; echo; } > "$work/live/parts/$digest"
    run "$start" --settings "$work/settings"
    refused "$name is damaged" "part $name is damaged ($digest)"
    [ "$(wc -l < "$work/err")" = 1 ] || fail "$name is damaged: more than one part is named"
    nothing_ran "$name"
    mv -f "$kept" "$work/live/parts/$digest"
  done < <(sed -n 's/^#: part //p' "$start")
  digest="$(digest_in "$start" factory)"
  rm "$work/live/parts/$digest" "$work/live/parts/$(digest_in "$start" launch)"
  run "$start" --settings "$work/settings"
  refused "two parts are gone" "part factory is missing"
  refused "two parts are gone" "part launch is missing"
  : > "$work/live/parts/$digest"
  packed "$tree" "$work/live"
  run "$start" look
  [ "$code" = 0 ] || fail "a new package does not repair a damaged part"
  ok "every damaged or missing part is named"
}

test_look() {
  : > "$work/docker"
  run "$start" look
  grep -qx "image inspect $image" "$work/docker" || fail "look does not ask for the image"
  grep -qx "commit $(git -C "$tree" rev-parse HEAD)" "$work/out" || fail "look does not say the commit"
  grep -qx "number 1" "$work/out" || fail "look does not say the number"
  nothing_ran look
  mv "$work/live/parts/$(digest_in "$start" factory)" "$work/kept"
  run "$start" look
  refused "look at a version without its program" "part factory is missing"
  mv "$work/kept" "$work/live/parts/$(digest_in "$start" factory)"
  touch "$work/no-image"
  run "$start" look
  refused "the image is gone" "the image $image is not here"
  rm "$work/no-image"
  sed 's/^#: number 1$/#: number 9/' "$start" > "$work/changed"
  cat "$work/changed" > "$start"
  run "$start" --settings "$work/settings"
  refused "a changed start file" "this start file is damaged"
  packed "$tree" "$work/live"
  ok "look, and a damaged start file"
}

test_lowest() {
  local old="$start"
  git -C "$tree" checkout -q -b side
  commit "$tree" beside
  commit "$tree" "beside again"
  git -C "$tree" checkout -q main
  git -C "$tree" -c user.name=made-up -c user.email=made-up@example.invalid merge -q --no-ff --no-commit side
  echo 2 > "$tree/apps/factory/package/lowest.txt"
  commit "$tree" two
  git -C "$tree" rev-parse HEAD > "$work/programs/sha"
  packed "$tree" "$work/live"
  run "$start" look
  grep -qx "number 2" "$work/out" || fail "the number does not count the commits"
  "$old" look > "$work/out" 2>&1 || fail "the old version is refused before the new one has settled"
  "$start" settle
  run "$old" --settings "$work/settings"
  refused "a version below the lowest" "version number 1 is below 2"
  nothing_ran "a version below the lowest"
  "$old" settle
  [ "$(cat "$work/live/lowest")" = 2 ] || fail "an old version lowers the limit"
  echo "" > "$work/live/lowest"
  run "$start" look
  refused "a damaged limit" "holds no number"
  echo 3 > "$tree/apps/factory/package/lowest.txt"
  commit "$tree" three
  echo 4 > "$tree/apps/factory/package/lowest.txt"
  commit "$tree" four
  git -C "$tree" rev-parse HEAD > "$work/programs/sha"
  packed "$tree" "$work/live"
  echo 9 > "$tree/apps/factory/package/lowest.txt"
  commit "$tree" five
  git -C "$tree" rev-parse HEAD > "$work/programs/sha"
  pack "$tree" "$work/live"
  refused "a limit above the version itself" "at most 5"
  ok "no version below the lowest"
}

stand_ins
export LAUNCHED="$work/launched"
tree="$work/tree"
make_tree "$tree"
make_programs "$work/programs" "$tree"
echo "made-up gitleaks" > "$work/gitleaks"
mkdir -p "$work/window/fonts"
echo "made-up window" > "$work/window/jui-linux"
echo "made-up font" > "$work/window/fonts/a.ttf"
echo "made-up letters" > "$work/window/fonts/b.ttf"
version="" start=""
test_same_digest
test_source
test_start
test_parts
test_look
test_lowest
echo "package_test: ok"
