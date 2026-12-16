#!/usr/bin/env bash
# .github/ci/shape-test.sh: shape.sh on small locks in a throwaway repository, with a stand-in gh: what passes, what is refused, and that
# only the label oneway:ok of the right pull request, newer than its last push, lets a refused change through, except a used-up declare row,
# which nothing lets through. Run by the `checks` job.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
parts=apps/club/app/tests/shape
whole=apps/club/app/tests/club_shape.lock
mkdir -p "$work/bin" "$work/repo/$parts"
# LABELS: the labels of #7. PUSHES: the created_at of its head's pull_request runs. LABELED: when oneway:ok was set, each time.
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
sha=0123456789012345678901234567890123456789
case "$*" in
  *commits/*/pulls*) echo 7 ;;
  *issues/7/labels*) [ "$LABELS" != fail ] || exit 1; printf '%s\n' "$LABELS" ;;
  *pulls/7*) echo "$sha" ;;
  *"actions/runs?head_sha=$sha&event=pull_request"*) [ "$PUSHES" != fail ] || exit 1; printf '%s' "$PUSHES" | tr ' ' '\n' ;;
  *issues/7/events*) [ "$LABELED" != fail ] || exit 1; printf '%s' "$LABELED" | tr ' ' '\n' ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
chmod +x "$work/bin/gh"
cd "$work/repo"
git init -q
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
export PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r GH_TOKEN=none SHA=0
echo "shape club" > "$parts/00-club.lock"
cat > "$parts/01-venue.lock" << 'LOCK'
system 1 venue
catalog venue 1 venue.calendar 3
route venue venue.calendar 0 calendar.a trade trade.foreign 0 calendar.a
declare venue 1 1 tool 0 find
declare venue 1 1 action 0 home look
declare venue 1 1 action 1 retired
LOCK
cat > "$parts/02-trade.lock" << 'LOCK'
system 2 trade
catalog trade 1 trade.foreign 2
LOCK
git add . && git commit -qm base
base="$(git rev-parse HEAD)" bad=0 n=0
git rm -qr "$parts" && mkdir -p "$(dirname "$whole")"
cat << 'LOCK' > "$whole"
shape club
system 1 venue
catalog venue 1 venue.calendar 3
system 2 trade
catalog trade 1 trade.foreign 2
route venue venue.calendar 0 calendar.a trade trade.foreign 0 calendar.a
declare venue 1 1 tool 0 find
declare venue 1 1 action 0 home look
declare venue 1 1 action 1 retired
LOCK
git add . && git commit -qm "the one file of before"
old="$(git rev-parse HEAD)"
early=2026-12-15T09:00:00Z push=2026-12-15T10:00:00Z late=2026-12-15T11:00:00Z later=2026-12-15T12:00:00Z
export PUSHES="$push" LABELED="$late"
try() { # try NAME WANT TEXT EVENT LABELS SED: the exit code and a piece of the output; FROM: the commit judged against
  local got=0 out from="${FROM:-$base}"
  git checkout -q "$base"
  if [ "$6" = gone ]; then git rm -qr "$parts"; else sed -i -E "$6" "$parts"/*.lock; fi
  git commit -qam change --allow-empty
  out="$(EVENT="$4" PR=7 REF=refs/heads/gh-readonly-queue/main/pr-7-abc LABELS="$5" "$here/shape.sh" "$from" 2>&1)" || got=$?
  n=$((n + 1))
  if [ "$got" != "$2" ] || ! grep -qF -- "$3" <<< "$out"; then echo "shape-test: $1: exit $got, want $2 and '$3':"; echo "$out"; bad=1; fi
}
unsafe='s/^(route venue) .*$/&\n\1 venue.calendar 1 calendar.b trade trade.foreign 1 calendar.b/'
try "no change" 0 "did not change" pull_request "" 's/x/x/'
try "a catalog grows" 0 "additions only" pull_request "" 's/calendar 3$/calendar 4/'
try "a row is appended" 0 "additions only" pull_request "" 's/^declare venue 1 1 tool 0 find$/&\ndeclare venue 1 1 tool 1 list/'
try "a new kind into a known system" 0 "additions only" pull_request "" \
  's/calendar 3$/calendar 4/; s/^(route venue) .*$/&\n\1 venue.calendar 3 calendar.d trade trade.foreign 1 calendar.d/'
try "an action is retired in place" 0 "additions only" pull_request "" 's/action 0 home look/action 0 retired/'
try "a catalog shrinks" 1 "catalog venue 1 venue.calendar 3" pull_request "" 's/calendar 3$/calendar 2/'
try "a catalog is renamed" 1 "catalogs are append-only" pull_request "" 's/^catalog trade 1 trade.foreign/catalog trade 1 trade.other/'
try "a catalog is renumbered" 1 "catalogs are append-only" pull_request "" 's/^catalog trade 1/catalog trade 2/'
try "a system goes" 1 "systems are append-only" pull_request "" '/trade/d'
try "a known kind into a known system" 1 "route venue venue.calendar 1 calendar.b trade" pull_request "" "$unsafe"
try "the step to take is named" 1 "docs/architecture.md 6.4: not rollback-safe" pull_request "" "$unsafe"
try "a route goes" 1 "move the route to retired" pull_request "" '/^route/d'
try "a tool is renamed" 1 "declare rows are append-only" pull_request "" 's/tool 0 find/tool 0 seek/'
try "a tool is renamed with the label" 0 "let through by the label" pull_request oneway:ok 's/tool 0 find/tool 0 seek/'
used="the label oneway:ok does not let this through: keep the row with an empty name"
try "a live row goes" 1 "$used" pull_request "" '/action 0 home look/d'
try "a live row goes with the label" 1 "$used" pull_request oneway:ok '/action 0 home look/d'
try "a live row goes in the merge queue" 1 "$used" merge_group oneway:ok '/action 0 home look/d'
try "a live row goes beside an unsafe route" 1 "$used" pull_request oneway:ok "/action 0 home look/d; $unsafe"
try "the gone row is named" 1 "offending row: declare venue 1 1 action 0 home look" pull_request "" '/action 0 home look/d'
try "an emptied row goes" 1 "$used" pull_request oneway:ok '/action 1 retired/d'
try "a new tool on an emptied row" 1 "$used" pull_request oneway:ok 's/action 1 retired/action 1 home keep/'
try "a new tool after an emptied row" 0 "additions only" pull_request "" 's/^(.*) action 1 retired$/&\n\1 action 2 home keep/'
try "a tool is renumbered" 1 "$used" pull_request oneway:ok 's/tool 0 find/tool 1 find/'
try "a row changes owner" 1 "$used" pull_request oneway:ok 's/venue 1 1 tool/venue 1 2 tool/'
FROM="$old" try "one file becomes one per system" 0 "additions only" pull_request "" 's/x/x/'
FROM="$old" try "a row lost on the way" 1 "$used" pull_request "" '/tool 0 find/d'
FROM="$old" try "an unsafe route added on the way" 1 "route venue venue.calendar 1 calendar.b trade" pull_request "" "$unsafe"
try "the lock goes" 1 "restore it" pull_request oneway:ok gone
try "the label is named" 1 "sets the label oneway:ok on #7" pull_request "" "$unsafe"
try "another label" 1 "refused" pull_request "not-oneway:ok" "$unsafe"
try "the labels cannot be read" 1 "could not be read" pull_request fail "$unsafe"
try "the label on a pull request" 0 "let through by the label" pull_request $'bug\noneway:ok' "$unsafe"
try "the label in the merge queue" 0 "let through by the label oneway:ok on #7" merge_group oneway:ok "$unsafe"
try "no label in the merge queue" 1 "refused" merge_group "" "$unsafe"
try "the label after a direct merge" 0 "let through by the label oneway:ok on #7" push oneway:ok "$unsafe"
PUSHES="$push $later" try "a push after the label" 1 "the lead reads it again" pull_request oneway:ok "$unsafe"
PUSHES="$push $later" try "a push after the label, in the merge queue" 1 "the lead reads it again" merge_group oneway:ok "$unsafe"
PUSHES="$late" try "a push in the same second" 1 "the lead reads it again" pull_request oneway:ok "$unsafe"
PUSHES="$push $late" LABELED="$early $later" try "the label set anew after a push" 0 "let through" pull_request oneway:ok "$unsafe"
PUSHES='' try "a head with no run" 1 "could not tell" pull_request oneway:ok "$unsafe"
PUSHES=fail try "the runs cannot be read" 1 "could not tell" pull_request oneway:ok "$unsafe"
LABELED='' try "a label with no event" 1 "could not tell" pull_request oneway:ok "$unsafe"
LABELED=fail try "the events cannot be read" 1 "could not tell" pull_request oneway:ok "$unsafe"
[ "$bad" = 0 ] || exit 1
echo "shape-test: $n of $n cases ok"
