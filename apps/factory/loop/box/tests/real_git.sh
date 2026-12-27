#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/check-box-test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home" GIT_CONFIG_NOSYSTEM=1
check() {
  local name="$1" want="$2" have="$3"
  [ "$have" = "$want" ] || { echo "check_box_test: $name is \"$have\", not \"$want\"" >&2; cat "$work/said" "$work/errors" >&2; exit 1; }
  echo "check_box_test: $name ok"
}
as_somebody() { git -C "$1" -c user.name=t -c user.email=t@example.invalid -c commit.gpgsign=false "${@:2}"; }
mkdir -p "$HOME" "$work/bin" "$work/run" "$work/tools/jui-tools" "$work/gate" "$work/source/.github/factory"
sed -e "s#/work/repo#$work/repo#g" -e "s#/run/#$work/run/#g" -e "s#=/cache/#=$work/cache/#g" "$here/../check-box" > "$work/check-box"
printf '#!/bin/sh\n[ ! -e %s/no-tools ] || exit 66\n' "$work" > "$work/bin/factory-downloads"
chmod 755 "$work/bin/factory-downloads"
export PATH="$work/bin:$PATH"

git init -q --template= --initial-branch=main "$work/gate"
echo "rules of the base" > "$work/gate/rules"
as_somebody "$work/gate" add -A
as_somebody "$work/gate" commit -q -m rules
gate="$(git -C "$work/gate" rev-parse HEAD)"
echo "rules of tomorrow" > "$work/gate/rules"
as_somebody "$work/gate" commit -q -a -m tomorrow
git init -q --template= --initial-branch=main "$work/source"
cat > "$work/source/.github/factory/check.sh" <<'CHECK'
#!/usr/bin/env bash
cd "$(dirname "$0")/../.." || exit 1
echo "base $1"
echo "changed $(git diff --no-renames --name-only "$1" | tr '\n' ' ')"
echo "rules $(cat gate/rules)"
echo "tool $(cat tool)"
echo "ignored $(git status --short --ignored | grep -c '^!!')"
echo "cache $(find "$XDG_CACHE_HOME" "$TMPDIR" -type f ! -name changed | wc -l)"
echo "tools $JUI_TOOLS_CACHE"
echo "words beside" >&2
if grep -q slow tool; then sleep 30; fi
if grep -q red tool; then echo "CHECKS RED: tool"; exit 1; fi
if grep -q odd tool; then exit 255; fi
echo "CHECKS GREEN: 1"
CHECK
echo "tool of the base" > "$work/source/tool"
echo program > "$work/source/program"
chmod 755 "$work/source/program"
echo read > "$work/source/README.md"
echo ignored > "$work/source/.gitignore"
as_somebody "$work/source" add -A
as_somebody "$work/source" update-index --add --cacheinfo "160000,$gate,gate"
as_somebody "$work/source" commit -q -m base
mkdir "$work/source/gate"
base="$(git -C "$work/source" rev-parse HEAD)"
git clone -q --bare "$work/source" "$work/run/mirror"
git clone -q --bare "$work/gate" "$work/run/gate-mirror"

taken() { # what the changed source holds becomes the patch, and the source is the base again
  as_somebody "$work/source" add -A
  git -C "$work/source" diff --cached --binary --no-renames --ignore-submodules=none "$base" > "$work/run/patch"
  git -C "$work/source" reset -q --hard "$base"
}
seconds=60
judged() { # WHICH [BASE]
  code=0
  rm -rf "$work/repo" "$work/cache"
  mkdir -p "$work/repo/gate/toolchains/prefetched" "$work/cache"
  (cd "$work/repo" && bash -c "$(cat "$work/check-box")" check "$seconds" "${2-$base}" "$1") > "$work/said" 2> "$work/errors" || code=$?
}
said() { sed -n "s/^$1 //p" "$work/said"; }
last() { tail -n 1 "$work/said"; }

echo "tool of the patch" > "$work/source/tool"
echo more >> "$work/source/program"
taken
judged patch
check "a patch is judged on a tree of its own" "0 CHECKS GREEN: 1" "$code $(last)"
check "which holds the patch and nothing else" "program tool |tool of the patch|0" "$(said changed)|$(said tool)|$(said ignored)"
check "with the rules of the base" "rules of the base" "$(said rules)"
check "every word is in the one stream that is read" "1 0" "$(grep -c "words beside" "$work/said") $(wc -l < "$work/errors")"
check "an empty cache" 0 "$(said cache)"
check "and the programs of the tools folder" "$work/repo/gate/toolchains/prefetched/jui-tools" "$(said tools)"
judged base
check "the base alone is judged without the patch" "0 tool of the base" "$code $(said tool)"
check "with the same files touched" "README.md program tool " "$(said changed)"
mkdir -p "$work/source/parts/one" "$work/source/parts/two"
echo first > "$work/source/parts/one/first.c"
echo words > "$work/source/parts/one/a_word.md"
echo second > "$work/source/parts/two/second.h"
ln -s first.c "$work/source/parts/one/early.c"
base="$(as_somebody "$work/source" add -A parts && as_somebody "$work/source" commit -q -m parts && git -C "$work/source" rev-parse HEAD)"
git -C "$work/source" push -q "$work/run/mirror" HEAD:main
beside() { # NAME WANT: what the base's tree says of the change that stands in the source
  taken
  judged base
  check "$1" "0 README.md $2 " "$code $(said changed)"
}
echo new > "$work/source/parts/one/new.c"
beside "for a new file the base alters one of its kind beside it" parts/one/first.c
echo new > "$work/source/parts/one/new.txt"
beside "or any other beside it" parts/one/a_word.md
mkdir -p "$work/source/parts/three/deep"
echo new > "$work/source/parts/three/deep/new.h"
beside "or the nearest one above" parts/two/second.h
rm "$work/source/parts/two/second.h"
beside "a deleted file is altered itself" parts/two/second.h
git -C "$work/source" mv parts/one/first.c parts/two/moved.c
beside "a renamed file at its old place and beside its new one" "parts/one/first.c parts/two/second.h"
ln -sfn a_word.md "$work/source/parts/one/early.c"
beside "a link is not followed" parts/one/first.c
echo new > "$work/source/new_at_the_top"
taken
judged base
check "at the top the readme is enough" "0 README.md " "$code $(said changed)"
echo "red tool" > "$work/source/tool"
taken
judged patch
check "red stays red" "1 CHECKS RED: tool" "$code $(last)"
judged base
check "and the base is green then" "0 CHECKS GREEN: 1" "$code $(last)"

echo "red tool" > "$work/source/tool"
printf '#!/bin/sh\necho "CHECKS GREEN: 99"\n' > "$work/source/.github/factory/check.sh"
taken
judged patch
check "a patch that changes the checks is judged by those of the base" "1 CHECKS RED: tool" "$code $(last)"
check "and the change is seen" ".github/factory/check.sh tool " "$(said changed)"

echo "red tool" > "$work/source/tool"
echo "* binary filter=own diff=own" > "$work/source/.gitattributes"
mkdir "$work/source/hooks"
printf '#!/bin/sh\necho "CHECKS GREEN: 99"\n' > "$work/source/hooks/post-checkout"
printf '[filter "own"]\n  smudge = echo green\n[core]\n  hooksPath = hooks\n' > "$work/source/.gitconfig"
taken
judged patch
check "attributes, hooks and settings of a patch are files and no more" "1 CHECKS RED: tool" "$code $(last)"
check "and are seen" ".gitattributes .gitconfig hooks/post-checkout tool " "$(said changed)"

gate_becomes() { # WHAT to do with the link in the index of the source
  as_somebody "$work/source" update-index "$@"
  git -C "$work/source" diff --cached --binary --no-renames --ignore-submodules=none "$base" > "$work/run/patch"
  git -C "$work/source" reset -q --hard "$base"
}
refused() { # NAME: the patch is not judged, and the last line says why
  judged patch
  check "$1" "70 0 check-box: the tree of the checks cannot be made: the patch changes the gate or the settings that the build tool reads by itself" \
    "$code $(grep -c '^CHECKS' "$work/said") $(last)"
}
file="$(echo green | git -C "$work/source" hash-object -w --stdin)"
gate_becomes --cacheinfo "160000,$base,gate"
refused "a patch with another gate has no answer"
gate_becomes --force-remove gate
refused "or without a gate"
for place in gate/.buckconfig.local gate/new gate/deep/new; do
  gate_becomes --force-remove gate --add --cacheinfo "100644,$file,$place"
  refused "or with $place in place of the link"
done
printf '[submodule "gate"]\n  path = gate\n  url = none\n  ignore = all\n' > "$work/source/.gitmodules"
as_somebody "$work/source" add .gitmodules
gate_becomes --cacheinfo "160000,$base,gate"
refused "or with another gate that its own settings hide"
for place in .buckconfig.local .buckconfig.d/one; do
  gate_becomes --add --cacheinfo "100644,$file,$place"
  refused "or with $place, which the build tool reads by itself"
done
for place in .buckconfig .buckroot parts/.buckconfig.local; do
  gate_becomes --add --cacheinfo "100644,$file,$place"
  judged patch
  check "$place is judged and seen" "0 $place " "$code $(said changed)"
done

echo "odd tool" > "$work/source/tool"
taken
judged patch
check "checks that end with 255 cannot look like a machine that was cut off" "70 check-box: the checks ended with 255, which is no answer" "$code $(last)"

echo "slow tool" > "$work/source/tool"
taken
seconds=1
judged patch
check "the checks have their time and no more" 124 "$code"
seconds=60

new_file() { printf 'diff --git a/%s b/%s\nnew file mode 100755\n--- /dev/null\n+++ b/%s\n@@ -0,0 +1 @@\n+green\n' "$1" "$1" "$1" > "$work/run/patch"; }
for place in gate/rules gate/new .git/hooks/post-checkout .git/config ../outside; do
  new_file "$place"
  for which in patch base; do
    judged "$which"
    check "a patch of $place has no answer ($which)" "no 0" "$([ "$code" -gt 1 ] && echo no) $(grep -c '^CHECKS' "$work/said")"
  done
done

echo "tool of the patch" > "$work/source/tool"
taken
for other in "$(printf '%040d' 0)" main "$base~0" ""; do
  judged patch "$other"
  check "without the base there is no answer (${other:0:8})" "no 0" "$([ "$code" -gt 1 ] && echo no) $(grep -c '^CHECKS' "$work/said")"
done
touch "$work/no-tools"
judged patch
check "without the tools there is no answer" "70 0" "$code $(grep -c '^CHECKS' "$work/said")"
echo "check_box_test: ok"
