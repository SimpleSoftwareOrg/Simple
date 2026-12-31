#!/usr/bin/env bash
# The borders between the parts of the tree (tools/borders/README.md):   bash tools/evborders.sh [ROOT]
# Which package may depend on which, from the BUCK files and tools/evscopes.toml; what stands in the glue files of a module; and that no macro
# changes what they say. Output: `RULE WHERE: DETAIL` for each finding, then lines that say what was checked. Exit 0: no finding; 1: some;
# 2: something could not be read. Needs bash, find, grep and awk.
if [ -z "${BASH_VERSION:-}" ]; then echo "evborders.sh: run it with bash" >&2; exit 2; fi
set -euo pipefail
export LC_ALL=C
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
stop() { echo "borders: error: $1" >&2; exit 2; }
cd "${1:-.}" || stop "no directory ${1:-.}"
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT

find . \( -path ./.git -o -path ./buck-out -o -path ./cache -o -path ./gate -o -path ./third_party -o -path ./tools/tests/fixtures \) -prune -o \
  \( -type d \( -path './lib*' -o -path './systems*' -o -path './apps*' \) -printf 'd %P\n' \) -o \( \( -name '*.[ch]' -o -name BUCK -o -name '*.lock' -o -path ./tools/evscopes.toml \) -printf 'f %P\n' \) > "$work/found" || stop "the tree cannot be read"
sort "$work/found" > "$work/listing"
! grep -qE '^[df] .*[][:space:]:*?\\[]' "$work/listing" || stop "a path with a space, a colon or a sign of the shell"

# search OUTPUT GREP-OPTION... < PATHS: what grep finds; "nothing found" is no error, a file that it cannot read is
search() {
  local output=$1; shift
  xargs -r sh -c 'grep "$@" /dev/null; [ $? -le 1 ]' grep "$@" > "$output" || stop "a file cannot be read"
}
sed -n 's/^f //p' "$work/listing" > "$work/files"
grep '\.[ch]$' "$work/files" > "$work/c_files" || true
grep -v '\.lock$' "$work/files" | search "$work/ascii" -laP '[^\x00-\x7F]'
search "$work/zero" -laP '\x00' < "$work/c_files"
LC_ALL=C.UTF-8 search "$work/utf8" -laxvE '.*' < "$work/ascii"
glue='_glue(_[A-Za-z0-9_]+)?\.c$'
{ grep -E "$glue" "$work/c_files" || true; } | search "$work/signs" -naP '[^\t -~]'
search "$work/entries" -lzE '(^|[^A-Za-z0-9_])ev_entry[[:space:]]+[A-Za-z0-9_]+[[:space:]]*=' < "$work/c_files"
search "$work/hash_lines" -naE '#|%:|\?\?[=/]|_Pragma|\\[^!-~]*$|'$'\r' < "$work/c_files"
# a file whose directives are only these needs no closer look
plain='^[^:]*:[0-9]*:[ \t]*#[ \t]*(include[ \t]+(<[A-Za-z0-9_/]+\.h>|"(lib|systems|apps)/[A-Za-z0-9_/]+\.h")|(ifdef|ifndef|if|elif)[ \t][A-Za-z0-9_ ()!<>=&|]*|else|endif([ \t]*//[^\\]*)?)[ \t]*$'
{ grep -vP "$plain" "$work/hash_lines" || true; } | cut -d: -f1 | sort -u > "$work/hashes"
while read -r path; do
  if [[ ! $path =~ $glue ]] && grep -qxF -- "$path" "$work/hashes" "$work/entries"; then stop "$path: it has a zero byte"; fi
done < "$work/zero"
{
  sed 's/^/ascii /' "$work/ascii"
  sed 's/^/utf8 /' "$work/utf8"
  sed -E 's/^([^:]*):([0-9]+):.*/sign \1 \2/' "$work/signs"
  sed 's/^/entry /' "$work/entries"
  sed 's/^/hash /' "$work/hashes"
} >> "$work/listing"
awk -v listing="$work/listing" -f "$here/borders/text.awk" -f "$here/borders/glue.awk" -f "$here/borders/macros.awk" -f "$here/borders/borders.awk"
