#!/usr/bin/env bash
# Writes the built-in documents of the club's pages into one file, from one source file for each block and page.
#
#   bash tools/screenblocks.sh write      writes the files that differ and names them
#   bash tools/screenblocks.sh check      names the files that `write` would change
#
# It works on the git work tree (or the folder) it is called in. Read, written by hand: apps/club/face/blocks/NAME.json,
# apps/club/face/standard/PAGE.json, and apps/club/face/gone.json when a block was renamed or removed. Written: the lock with its held copy, the texts
# and the table of their places (apps/club/face/README.md, "One source file"). What may stand in the files is in tools/screenblocks.jq.
# Whether a document fits the program is not decided here: lib/view/screenfile reads it, the same reader for a built-in, a stored and a tried one, and
# the test clubd_screens_test reads every line of the texts. A number that stands in the lock of origin/main never moves, whatever a merge or a rebase
# made of the file here.
# Exit 0: done, or nothing differs. 1: `check` found files that `write` would change, one line each. 2: a source file or the lock cannot be used;
# nothing is written.
set -euo pipefail
export LC_ALL=C
stop() { echo "screenblocks: $1" >&2; exit 2; }
[ "$#" = 1 ] && [[ $1 =~ ^(write|check)$ ]] || { echo "usage: screenblocks.sh write | check" >&2; exit 2; }
program=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/screenblocks.jq
if root=$(git rev-parse --show-toplevel 2>/dev/null); then cd "$root"; fi
face=apps/club/face
lock=$face/screens.list held=$face/tests/screens.list.held texts=$face/screens.texts places=apps/club/screens/clubd_screens_places.h
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT

shopt -s nullglob dotglob
sources=("$face"/blocks/* "$face"/standard/*)
[ ! -e "$face/gone.json" ] || sources+=("$face/gone.json")
for file in "${sources[@]}" "$lock" "$held"; do
  [ -f "$file" ] && [ -r "$file" ] || stop "$file: is no file that can be read"
  iconv -f UTF-8 -t UTF-8 "$file" > "$work/read" 2>/dev/null && cmp -s "$file" "$work/read" || stop "$file: is not UTF-8"
  [ "$(tr -d '\0' < "$file" | wc -c)" = "$(wc -c < "$file")" ] || stop "$file: holds a byte 0"
done
: > "$work/main"; : > "$work/taken"; has_main=false has_taken=false
if git show "origin/main:./$lock" > "$work/main" 2>/dev/null; then has_main=true; fi
if taken=$(git merge-base HEAD origin/main 2>/dev/null) && git show "$taken:./$lock" > "$work/taken" 2>/dev/null; then has_taken=true; fi

[ "${#sources[@]}" -gt 0 ] || stop "$face/blocks, $face/standard: no block or no page"
if ! jq -c '[input_filename, .]' "${sources[@]}" > "$work/values" 2> "$work/said"; then
  for file in "${sources[@]}"; do jq . "$file" > "$work/read" 2> "$work/said" || stop "$file: $(sed 's/^jq: //; q' "$work/said")"; done
  stop "$(head -n 1 "$work/said")"
fi
[ "$(wc -l < "$work/values")" = "${#sources[@]}" ] || stop "a source file holds no value or more than one"
fault=$(jq -nr --stream '
  reduce inputs as $part ({}; # a part names a value ([way, value]) or the end of an object or a list ([way of its last value])
    if .file != input_filename then {file: input_filename, ended: {}, fault} else . end
    | if ($part | length) == 1 then .ended[$part[0][:-1] | tojson] = true
      else
        reduce range(1; ($part[0] | length) + 1) as $long (.;
          if .ended[$part[0][:$long] | tojson] then .fault //= "\(.file): the name \($part[0][$long - 1] | tojson) stands twice" else . end)
        | .ended[$part[0] | tojson] = true
        | if ($part[1] | type) == "number" and ($part[1] | isnan) then .fault //= "\(.file): NaN is no number" else . end
      end)
  | .fault // empty' "${sources[@]}")
[ -z "$fault" ] || stop "$fault"

jq -n -f "$program" --argjson has_main "$has_main" --argjson has_taken "$has_taken" --rawfile lock "$lock" --rawfile held "$held" \
  --rawfile main "$work/main" --rawfile taken "$work/taken" "$work/values" > "$work/files" || exit 2
differs=0
while read -r key path; do
  jq -j ".$key" "$work/files" > "$work/new"
  ! cmp -s "$work/new" "$path" || continue
  differs=1
  if [ "$1" = check ]; then echo "differs, run tools/screenblocks.sh write: $path"; continue; fi
  mkdir -p "$(dirname "$path")"
  cp "$work/new" "$path.new"
  mv "$path.new" "$path"
  echo "wrote $path"
done <<< "lock $lock
lock $held
texts $texts
places $places"
[ "$1" = write ] || exit "$differs"
