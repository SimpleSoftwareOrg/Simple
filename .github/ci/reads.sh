#!/usr/bin/env bash
# .github/ci/reads.sh BASE: who sees what in cases and knowhow, HEAD's answers against those at BASE. club_reads_test (apps/club/app) makes an
# invented log, asks every read as five people and holds the build to the files in apps/club/app/tests/reads, so a change of an answer shows
# as a change of a file; this step compares the files with the base commit's, which the pull request cannot change. Every difference is shown.
# An answer that became an error, or anything of the erased profile (a text of it shown, its question or its texts gone), fails and no label
# helps. Somebody seeing more in cases, an answer that became "Not found" or a refusal of access, a person or a call that is gone, or a
# change of the comparison itself (the files in compared below) needs the label access:ok, which the lead sets after reading, for the commits read only (approved.sh). The judge is apps/club/reads.
# Environment: that of approved.sh. Needs git, cc and gh; no Buck2. The real binary and the real log are not covered here.
set -euo pipefail
base="$1"
label=access:ok
answers=apps/club/app/tests/reads
tests=apps/club/app/tests/club_reads
compared=(.github/ci/reads.sh .github/ci/approved.sh apps/club/reads/club_reads.h apps/club/reads/club_reads_book.h
  apps/club/reads/club_reads_book.c apps/club/reads/club_reads_compare.c apps/club/reads/club_reads_diff.c
  "${tests}_log.c" "${tests}_log.h" "${tests}_answers.c" "${tests}_answers.h" "${tests}_test.c")
source="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

answers_at() { # answers_at COMMIT: all answer files there, joined in name order; fails if there is none
  local files file
  files="$(git ls-tree -r --name-only "$1" -- "$answers" | LC_ALL=C sort)"
  [ -n "$files" ] || return 1
  while read -r file; do git show "$1:$file" || return 1; done <<< "$files"
}

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
if ! answers_at "$base" > "$work/before"; then echo "reads: $base has no answers, so there is nothing to compare"; exit 0; fi
answers_at HEAD > "$work/after" || { echo "reads: $answers is gone; restore it (no label allows this)"; exit 1; }
changed="$(git diff --name-only --no-renames "$base" HEAD -- "${compared[@]}")"
code=0
if cmp -s "$work/before" "$work/after"; then
  echo "reads: no answer changed"
else
  cc -std=c17 -O1 -I"$source" -o "$work/judge" "$source"/apps/club/reads/club_reads_{book,compare,diff}.c "$source"/lib/base/core/src/{buf,str}.c
  "$work/judge" "$work/before" "$work/after" || code=$?
fi
case "$code" in
  0) ;;
  1) echo "reads: somebody sees more in cases or may no longer see something, or something is no longer compared" ;;
  3) echo "reads: refused, and no label allows this: an answer became an error, or it is about the erased profile"; exit 1 ;;
  *) echo "reads: the answers could not be compared (exit $code)"; exit 1 ;;
esac
if [ -n "$changed" ]; then
  echo "reads: comparison changed:"
  while read -r file; do echo "reads:   $file"; done <<< "$changed"
elif [ "$code" = 0 ]; then
  exit 0
fi
exec "$source/.github/ci/approved.sh" reads "$label"
