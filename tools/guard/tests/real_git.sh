#!/usr/bin/env bash
# needs: //tools/guard:guard
# reads-list: tools/guard/files.tsv
set -euo pipefail
guard="$(realpath "$1")"
root="$(pwd)"
list=tools/guard/files.tsv
old="$TMPDIR/old" new="$TMPDIR/new" paths="$TMPDIR/paths"

fail() {
  echo "guard: $*" >&2
  exit 1
}

wants() {
  local wanted="$1" about="$2" got=0
  "$guard" "$old" "$new" --changed "$paths" > "$TMPDIR/said" 2>&1 || got=$?
  [ "$got" = "$wanted" ] || fail "$about: $got instead of $wanted: $(cat "$TMPDIR/said")"
}

begin() {
  rm -rf -- "$old" "$new"
  mkdir -p "$old/tools/guard" "$new"
  cp "$root/$list" "$old/$list"
}

lay() {
  mkdir -p "$1/$(dirname "$2")"
  if [ -d "$root/$2" ]; then mkdir -p "$1/$2"; else cp "$root/$2" "$1/$2"; fi
}

each_line_of_the_list_exists() {
  local path way options wanted count=0
  while IFS=$'\t' read -r path way; do
    options="${way#* }" way="${way%% *}" count=$((count + 1))
    [ -e "$root/$path" ] || fail "$list names $path, which is not there"
    begin
    printf '%s\t%s %s\n' "$path" "$way" "$([ "$options" = "$way" ] || echo "$options")" > "$old/$list"
    lay "$old" "$path"
    lay "$new" "$path"
    echo "$path" > "$paths"
    case "$way" in sealed) wanted=11 ;; judge) wanted=12 ;; *) wanted=10 ;; esac
    wants "$wanted" "the line of $path"
  done < <(grep -v '^#' "$root/$list")
  [ "$count" -ge 20 ] || fail "only $count lines read"
  echo "guard: each of $count lines names something and can judge it"
}

a_new_tool_in_checked_asks_nobody_but_readers() {
  local file=tools/evscopes.toml key wanted
  echo "$file" > "$paths"
  for key in checked:10 exempt:11; do
    wanted="${key#*:}" key="${key%:*}"
    begin
    lay "$old" "$file"
    lay "$new" "$file"
    sed -i "s|^$key = \[|&\"tools/quite_new\", |" "$new/$file"
    ! cmp -s "$old/$file" "$new/$file" || fail "$file has no list $key"
    wants "$wanted" "an entry more in $key"
  done
}

a_full_disk_is_no_answer() {
  local got=0
  begin
  echo a > "$new/a"
  echo a > "$paths"
  "$guard" "$old" "$new" --changed "$paths" > /dev/full 2> "$TMPDIR/said" || got=$?
  [ "$got" = 2 ] || fail "output that cannot be written: $got instead of 2"
  grep -q 'the output cannot be written' "$TMPDIR/said" || fail "nothing says that the output cannot be written"
}

commit() {
  git -C "$repo" add -A
  git -C "$repo" -c user.name=guard -c user.email=guard@example.invalid commit -q -m "$1"
}

the_paths_of_git_are_understood() {
  local repo="$TMPDIR/repo" side
  begin
  git init -q --initial-branch=main "$repo"
  mkdir -p "$repo/tools/guard" "$repo/tools/debt"
  cp "$root/$list" "$repo/$list"
  cp "$root/tools/debt/baseline.tsv" "$repo/tools/debt/baseline.tsv"
  commit first
  mv "$repo/tools/debt/baseline.tsv" "$repo/tools/debt/other.tsv"
  commit second
  for side in old:HEAD^ new:HEAD; do git -C "$repo" archive "${side#*:}" | tar -x -C "$TMPDIR/${side%:*}"; done
  git -C "$repo" diff --name-only --no-renames HEAD^ HEAD > "$paths"
  wants 11 "a protected file with another name"
  grep -q $'^the owner\ttools/debt/baseline.tsv\tlooser: the file is gone$' "$TMPDIR/said" || fail "the old name is not named"
  git -C "$repo" diff --name-only HEAD HEAD > "$paths"
  wants 2 "no changed path"
}

each_line_of_the_list_exists
a_new_tool_in_checked_asks_nobody_but_readers
a_full_disk_is_no_answer
the_paths_of_git_are_understood
