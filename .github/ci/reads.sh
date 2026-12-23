#!/usr/bin/env bash
# .github/ci/reads.sh BASE: who sees what in cases and knowhow, HEAD's answers against those at BASE. club_reads_test (apps/club/app) makes an
# invented log, asks every read as each of six people and holds the build to the files in apps/club/app/tests/reads, so a change of an answer shows
# as a change of a file; this step compares the files with the base commit's, which the pull request cannot change. Every difference is shown.
# An answer that became an error, or anything of the erased profile (a text of it shown, its question or its texts gone), fails and no label
# helps. Somebody seeing more in cases, an answer that became "Not found" or a refusal of access, a person or a call that is gone, or any
# change of club_reads_test, what it is built from, the judge (apps/club/reads) or this script needs the label access:ok, which the lead
# sets after reading, for the commits read only (approved.sh). Any other changed answer is only shown.
# While the test is quarantined a pass here does not mean "compared": the answers may go stale unnoticed, until the pull request that ends
# the quarantine brings them up to date, shows the difference and needs the label.
# The limit: a pull request runs its own copy of this script and of ci.yml, as with shape.sh, so a change that disarms the script itself is
# caught only by whoever reads it.
# Environment: that of approved.sh. Needs git, cc and gh; no Buck2. The real binary and the real log are not covered here.
set -euo pipefail
base="$1"
label=access:ok
answers=apps/club/app/tests/reads
test_name=club_reads_test
buck=apps/club/app/BUCK
quarantine=.github/ci/quarantine.txt
compared=(':(glob)apps/club/app/tests/club_reads_*' ':(glob)apps/club/reads/*.[ch]' .github/ci/reads.sh .github/ci/approved.sh)
source="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

answers_at() { # answers_at COMMIT: all answer files there, joined in name order; fails if there is none
  local files file
  files="$(git ls-tree -r --name-only "$1" -- "$answers" | LC_ALL=C sort)"
  [ -n "$files" ] || return 1
  while read -r file; do git show "$1:$file" || return 1; done <<< "$files"
}

unheld_at() { # unheld_at COMMIT: why a failure of the test there would not stop a merge, one reason a line; nothing if it would
  # git writes to a file: a reader that stops at its first hit would end git with SIGPIPE and, under pipefail, turn the hit into a miss
  if ! git show "$1:$buck" > "$work/shown" 2> /dev/null || ! grep -qxE "    name = \"$test_name\"," "$work/shown"; then
    echo "$buck has no $test_name"
  fi
  git cat-file -e "$1:$quarantine" 2> /dev/null || return 0
  git show "$1:$quarantine" > "$work/shown" || { echo "$quarantine cannot be read"; return 0; }
  if awk -v name="$test_name" '!/^#/ && index($0, name) { hit = 1 } END { exit !hit }' "$work/shown"; then echo "$quarantine names $test_name"; fi
}

built_from() { # built_from COMMIT: the rules of BUCK there, blank line to blank line, that name the test, its sources or the answers
  git show "$1:$buck" 2> /dev/null | awk -v RS= '/club_reads|tests\/reads/'
}

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
if ! answers_at "$base" > "$work/before"; then
  if git cat-file -e "$base:.github/ci/reads.sh" 2> /dev/null; then
    echo "reads: refused; $base has no $answers, so nothing can be compared; keep the folder where it was (no label allows this)"
    exit 1
  fi
  echo "reads: $base has no answers, so there is nothing to compare"
  exit 0
fi
answers_at HEAD > "$work/after" || { echo "reads: $answers is gone; restore it (no label allows this)"; exit 1; }
changed="$(git diff --name-only --no-renames "$base" HEAD -- "${compared[@]}")"
unheld_at "$base" > "$work/unheld"
unheld="$(unheld_at HEAD)"
if [ -n "$unheld" ]; then
  echo "reads: nothing holds the build to these answers: $unheld"
  since="$(grep -vxFf "$work/unheld" <<< "$unheld" || true)"
  changed+="${changed:+${since:+$'\n'}}$since"
fi
if [ "$(built_from "$base")" != "$(built_from HEAD)" ]; then changed+="${changed:+$'\n'}$buck: what $test_name is built from"; fi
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
