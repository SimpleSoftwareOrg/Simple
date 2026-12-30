#!/usr/bin/env bash
# needs: //lib/io/gitrun:gitrun_try
set -euo pipefail
try="$1" git="$(command -v git)" home="$TMPDIR/home.git" made="$TMPDIR/made" zero=0000000000000000000000000000000000000000
fail() {
  echo "gitrun: $*" >&2
  exit 1
}
is() { # is NAME EXPECTED COMMAND...: the whole output of gitrun_try, lines joined with a blank
  local name="$1" expected="$2" said
  shift 2
  said="$("$try" "$git" "$home" "$@" | tr '\n' ' ')"
  [ "$said" = "$expected " ] || fail "$name: said '$said', expected '$expected'"
}
commit() { # commit PARENT FILE=TEXT|-FILE...: a commit with the files of the parent and these, without each -FILE
  local parent="$1" row
  shift
  export GIT_INDEX_FILE="$TMPDIR/index"
  rm -f "$GIT_INDEX_FILE"
  [ -z "$parent" ] || git --git-dir="$home" read-tree "$parent"
  for row in "$@"; do
    if [ "${row#-}" != "$row" ]; then
      printf '0 %s\t%s\n' "$zero" "${row#-}" | git --git-dir="$home" update-index --index-info
      continue
    fi
    git --git-dir="$home" update-index --add --cacheinfo "100644,$(printf '%b' "${row#*=}" | git --git-dir="$home" hash-object -w --stdin),${row%%=*}"
  done
  git -c user.name=example -c user.email=example@example.invalid --git-dir="$home" commit-tree "$(git --git-dir="$home" write-tree)" ${parent:+-p "$parent"} -m made
  unset GIT_INDEX_FILE
}
tree() { git --git-dir="$home" rev-parse "$1^{tree}"; }

git init -q --bare --initial-branch=latest "$home"
first="$(commit "" 'one=a\nb\nc\n' 'odd.x=base\n' '.gitattributes=*.x merge=evil filter=evil\n')"
left="$(commit "$first" 'one=L\nb\nc\n' 'odd.x=left\n')"
right="$(commit "$first" 'one=a\nb\nR\n')"
clash="$(commit "$first" 'one=X\nb\nc\n' 'odd.x=right\n')"
both="$(commit "$first" 'one=L\nb\nR\n' 'odd.x=left\n')"
next="$(commit "$left" 'two=2\n')"
undone="$(commit "$first" 'two=2\n')"
git --git-dir="$home" update-ref refs/heads/latest "$left"

is tree_of "ok $(tree "$left")" tree "$left"
is tree_of_a_missing_commit "said-no 1" tree 1111111111111111111111111111111111111111
is tree_of_a_tree "said-no 1" tree "$(tree "$left")"
is name "ok $left" name refs/heads/latest
is a_missing_name "said-no 128" name refs/heads/none
is before "ok yes" before "$first" "$left"
is not_before "ok no" before "$left" "$first"
is before_itself "ok yes" before "$left" "$left"
is before_a_missing_commit "said-no 128" before 1111111111111111111111111111111111111111 "$left"
is join "ok $(tree "$both")" join "$left" "$right"
is a_landing_is_taken_back "ok $(tree "$undone")" join "$next" "$first" "$left"
is join_with_a_missing_commit "said-no 1" join "$left" 1111111111111111111111111111111111111111

mkdir -p "$home/hooks"
printf '#!/bin/sh\necho hook >> "%s"\nexit 1\n' "$made" > "$home/hooks/reference-transaction"
chmod 755 "$home/hooks/reference-transaction"
git --git-dir="$home" config merge.evil.driver "echo driver >> '$made'; cp %B %A"
git --git-dir="$home" config filter.evil.smudge "echo filter >> '$made'; cat"
git --git-dir="$home" config core.fsmonitor "echo monitor >> '$made'"
git --git-dir="$home" config i18n.commitEncoding latin1
git --git-dir="$home" config core.autocrlf true

said="$("$try" "$git" "$home" join "$left" "$clash" | tr '\n' ' ')"
[[ "$said" =~ ^conflict\ [0-9a-f]{40}\ odd\.x\ one\ $ ]] || fail "a_conflict_names_its_paths: said '$said'"
whole="$(commit "$first" 'd/f1=one\n' 'd/f2=two\n' 'd/f3=three\n' 'd/f4=four\n')"
split="$(commit "$whole" -d/f1 -d/f2 -d/f3 -d/f4 'e/f1=one\n' 'e/f2=two\n' 'g/f3=three\n' 'g/f4=four\n')"
added="$(commit "$whole" 'd/new=new\n')"
said="$("$try" "$git" "$home" join "$split" "$added" | tr '\n' ' ')"
[[ "$said" =~ ^conflict\ [0-9a-f]{40}\ $ ]] || fail "a_folder_split_is_a_conflict_without_paths: said '$said'"
is a_moved_name_is_not_overwritten "said-no 128" move refs/heads/latest "$first" "$right"
is the_name_stays "ok $left" name refs/heads/latest
is a_hook_in_the_repository_does_not_run "ok" move refs/heads/latest "$left" "$next"
is the_name_moved "ok $next" name refs/heads/latest
is a_new_name "ok" move refs/change/57/2 "$zero" "$right"
is a_new_name_that_is_there "said-no 128" move refs/change/57/2 "$zero" "$left"

mkdir "$TMPDIR/laid" "$TMPDIR/used"
echo x > "$TMPDIR/used/x"
is lay "ok" lay "$(tree "$left")" "$TMPDIR/laid"
[ "$(cat "$TMPDIR/laid/odd.x" | od -An -c | tr -d ' ')" = 'left\n' ] || fail "lay changed the bytes"
[ "$(ls -A "$TMPDIR/laid" | wc -l)" = 3 ] || fail "lay left other files"
[ ! -e "$TMPDIR/laid.index" ] || fail "lay left its index"
mkdir "$TMPDIR/plain"
marked="$(commit "$first" 'mark=$Id$\nx\n' 'wide=w\n' '.gitattributes=mark ident text eol=crlf\nwide text working-tree-encoding=UTF-16\n')"
is lay_with_attributes "ok" lay "$(tree "$marked")" "$TMPDIR/plain"
[ "$(od -An -c "$TMPDIR/plain/mark" "$TMPDIR/plain/wide" | tr -d ' \n')" = '$Id$\nx\nw\n' ] || fail "attributes of the tree changed the bytes that lay gives"
is lay_into_a_used_folder "refused 0" lay "$(tree "$left")" "$TMPDIR/used"

made_commit="$(printf 'first line\n\nbody' | "$try" "$git" "$home" commit "$(tree "$left")" "$first" 'Ann Example' ann@example.invalid 1700000000 | tail -n 1)"
git --git-dir="$home" cat-file commit "$made_commit" > "$TMPDIR/commit"
printf 'tree %s\nparent %s\nauthor Ann Example <ann@example.invalid> 1700000000 +0000\ncommitter Ann Example <ann@example.invalid> 1700000000 +0000\n\nfirst line\n\nbody' \
  "$(tree "$left")" "$first" | cmp - "$TMPDIR/commit" || fail "commit has other bytes"
[ ! -e "$made" ] || fail "a program of the repository ran: $(sort -u "$made" | tr '\n' ' ')"

mkdir "$TMPDIR/empty"
home="$TMPDIR/empty"
is no_repository "not-a-repository 128" name refs/heads/latest
echo "gitrun: all functions with the real git"
