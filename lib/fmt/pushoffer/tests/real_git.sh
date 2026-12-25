#!/usr/bin/env bash
# needs: //lib/fmt/pushoffer:pushoffer_hook
set -euo pipefail
fail() {
  echo "pushoffer: $*" >&2
  cat "$TMPDIR/said" >&2 || true
  exit 1
}
home="$TMPDIR/home.git" work="$TMPDIR/work"
git init -q --bare --initial-branch=latest "$home"
git -C "$home" config receive.procReceiveRefs refs
git -C "$home" config receive.advertisePushOptions true
mkdir -p "$home/hooks"
cp "$1" "$home/hooks/proc-receive"
chmod 755 "$home/hooks/proc-receive"
git init -q --initial-branch=main "$work"
git -C "$work" -c user.name=example -c user.email=example@example.invalid commit -q --allow-empty -m first

push() { timeout 20 git -C "$work" push "$home" "$@" > "$TMPDIR/said" 2>&1; }
refused() { # refused REASON PUSH...
  local reason="$1"
  shift
  if push "$@"; then fail "taken: $*"; fi
  grep -qF -- "($reason)" "$TMPDIR/said" || fail "another reason for: $*"
}

push -o item=500 -o class=repair-latest HEAD:refs/for/latest/item-500 || fail "the offer was refused"
grep -qF -- "HEAD -> refs/change/57/2" "$TMPDIR/said" || fail "the real name did not arrive"
push HEAD:refs/for/latest/pr-7 || fail "an offer without options was refused"
refused "offer a change under refs/for/latest/, no other name can be pushed" HEAD:refs/heads/latest
refused "nothing can be deleted by a push" :refs/for/latest/item-500
refused "one push offers one change" HEAD:refs/for/latest/item-1 HEAD:refs/for/latest/item-2
refused "the word must be item-N, pr-N or push-N" HEAD:refs/for/latest/my-fix
refused "only the options item= and class= are known" -o agree=yes HEAD:refs/for/latest/item-500
[ -z "$(git --git-dir="$home" for-each-ref)" ] || fail "a push made a name by itself"
echo "pushoffer: two offers taken, five pushes refused with their reasons"
