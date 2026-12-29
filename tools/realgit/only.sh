#!/usr/bin/env bash
# tools/realgit/only.sh TREE PATH...: makes the new folder TREE a repository with a copy of those files that git knows here at the PATHs, and
# no others. What runs in it cannot read a file that nobody named, so a list of what a check reads (run.sh, .github/ci/when.sh) that forgets
# one makes that check red, not stale. A PATH is a file, a folder or a pattern as git takes it; one that names nothing is an error. Of a
# submodule come the files that its own git knows. Run from the root of a repository.
set -euo pipefail
[ "$#" -ge 2 ] || { echo "usage: tools/realgit/only.sh TREE PATH..." >&2; exit 2; }
tree="$1"
shift
mkdir -- "$tree"
list="$(mktemp)"
trap 'rm -f -- "$list"' EXIT
for path in "$@"; do
  git ls-files -s -z -- "$path" > "$list.one"
  [ -s "$list.one" ] || { rm -f -- "$list.one"; echo "only: $path names no file" >&2; exit 1; }
  cat "$list.one" >> "$list"
  rm -f -- "$list.one"
done
sed -z '/^160000 /d; s/^[^\t]*\t//' "$list" | tar -c --no-recursion --null -T - | tar -x -C "$tree"
while IFS= read -r -d '' module; do
  mkdir -p -- "$tree/$module"
  git -C "$module" ls-files -z | tar -c -C "$module" --no-recursion --null -T - | tar -x -C "$tree/$module"
done < <(sed -nz 's/^160000 [^\t]*\t//p' "$list" | sort -zu)
git -C "$tree" init -q
git -C "$tree" add -A -f
