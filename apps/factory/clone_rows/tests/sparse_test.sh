#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/sparse-test.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
fail() {
  echo "sparse_test: $*" >&2
  exit 1
}
own_git() {
  env -i LC_ALL=C PATH=/usr/bin:/bin GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_TERMINAL_PROMPT=0 git "$@"
}
put() {
  mkdir -p "$(dirname "$work/mirror/$1")"
  echo text > "$work/mirror/$1"
}
mapfile -t words < "$here/data/sparse.txt"
names=()
for word in "${words[@]:4}"; do
  [ "${word:0:1}" = "!" ] || fail "\"$word\" does not hide a name"
  name="${word#!}"
  names+=("${name%/}")
done
[ "${#names[@]}" -ge 16 ] || fail "only ${#names[@]} names are hidden"

mkdir "$work/mirror" "$work/clone" "$work/hooks"
hidden=()
kept=(plain.txt .hidden .github/work.yml file/plain.txt folder/plain.txt)
for name in "${names[@]}"; do
  hidden+=("folder/$name/top.md" "folder/$name/skills/deep.md" "one/two/folder/$name/skills/deep.md" "file/$name" "one/two/file/$name" "link/$name")
  case "$name" in
    .*) hidden+=("$name/top.md" "$name/skills/deep.md") ;;
    *) hidden+=("$name") ;;
  esac
  kept+=("$name-notes/kept.md" "near/$name-notes/kept.md" "near/my$name" "near/$name.txt")
done
for path in "${hidden[@]}" "${kept[@]}"; do
  case "$path" in
    link/*) mkdir -p "$work/mirror/link" && ln -s ../near "$work/mirror/$path" ;;
    *) put "$path" ;;
  esac
done
cd "$work/mirror"
own_git init --quiet --template= .
own_git add --all
own_git -c user.name=agent -c user.email=agent@local commit --quiet --message=base

cd "$work/clone"
own_git clone --quiet --no-checkout --no-hardlinks --template= "--config=core.hooksPath=$work/hooks" -- "$work/mirror" .
own_git "${words[@]}"
own_git switch --quiet --detach HEAD
wrong=0
for path in "${hidden[@]}"; do
  if [ -e "$path" ] || [ -L "$path" ]; then echo "sparse_test: in the clone: $path" >&2; wrong=$((wrong + 1)); fi
done
for path in "${kept[@]}"; do
  if [ ! -f "$path" ]; then echo "sparse_test: missing in the clone: $path" >&2; wrong=$((wrong + 1)); fi
done
[ "$wrong" = 0 ] || fail "$wrong of $((${#hidden[@]} + ${#kept[@]})) names are wrong"
own_git diff --quiet HEAD || fail "the hidden files show up as a change"
own_git cat-file -e HEAD:AGENTS.md || fail "AGENTS.md is not in the commit any more"
echo "sparse_test: ${#hidden[@]} hidden and ${#kept[@]} kept, $(own_git version)"
