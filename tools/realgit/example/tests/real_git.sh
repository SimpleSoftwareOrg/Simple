#!/usr/bin/env bash
set -euo pipefail
fail() {
  echo "example: $*" >&2
  exit 1
}
home="$TMPDIR/home.git" work="$TMPDIR/work"
git init -q --bare --initial-branch=main "$home"
git init -q --initial-branch=main "$work"
git -C "$work" -c user.name=example -c user.email=example@example.invalid commit -q --allow-empty -m first

mkdir -p "$home/hooks"
printf '#!/bin/sh\necho "not today" >&2\nexit 1\n' > "$home/hooks/pre-receive"
chmod 755 "$home/hooks/pre-receive"
if git -C "$work" push "$home" main > "$TMPDIR/said" 2>&1; then fail "the hook let a push through"; fi
grep -q '^remote: not today' "$TMPDIR/said" || fail "the words of the hook did not arrive"
[ -z "$(git --git-dir="$home" for-each-ref)" ] || fail "a refused push left a branch"

rm "$home/hooks/pre-receive"
git -C "$work" push -q "$home" main
[ "$(git --git-dir="$home" rev-parse main)" = "$(git -C "$work" rev-parse HEAD)" ] || fail "the push did not arrive"
echo "example: one push refused with its reason, one taken"
