#!/usr/bin/env bash
# .github/ci/shape-test.sh: shape.sh on small locks in a throwaway repository, with a stand-in gh: what passes, what is refused, and that
# only the label oneway:ok of the right pull request lets a refused change through. Run by the `checks` job.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
lock=apps/club/app/tests/club_shape.lock
mkdir -p "$work/bin" "$work/repo/$(dirname "$lock")"
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
case "$2" in
  */commits/*/pulls) echo 7 ;;
  */issues/7/labels*) [ "$LABELS" != fail ] || exit 1; printf '%s\n' "$LABELS" ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
chmod +x "$work/bin/gh"
cd "$work/repo"
git init -q
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
export PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r GH_TOKEN=none SHA=0
cat > "$lock" << 'LOCK'
shape club
system 1 venue
catalog venue 1 venue.calendar 3
system 2 trade
catalog trade 1 trade.foreign 2
route venue venue.calendar 0 calendar.a trade trade.foreign 0 calendar.a
declare venue 1 1 tool 0 find
declare venue 1 1 action 0 home look
LOCK
git add . && git commit -qm base
base="$(git rev-parse HEAD)" bad=0 n=0
try() { # try NAME WANT TEXT EVENT LABELS SED: the exit code and a piece of the output
  local got=0 out
  git checkout -q "$base"
  if [ "$6" = gone ]; then git rm -q "$lock"; else sed -i -E "$6" "$lock"; fi
  git commit -qam change --allow-empty
  out="$(EVENT="$4" PR=7 REF=refs/heads/gh-readonly-queue/main/pr-7-abc LABELS="$5" "$here/shape.sh" "$base" 2>&1)" || got=$?
  n=$((n + 1))
  if [ "$got" != "$2" ] || ! grep -qF -- "$3" <<< "$out"; then echo "shape-test: $1: exit $got, want $2 and '$3':"; echo "$out"; bad=1; fi
}
unsafe='s/^(route venue) .*$/&\n\1 venue.calendar 1 calendar.b trade trade.foreign 1 calendar.b/'
try "no change" 0 "did not change" pull_request "" 's/x/x/'
try "a catalog grows" 0 "additions only" pull_request "" 's/calendar 3$/calendar 4/'
try "a row is appended" 0 "additions only" pull_request "" "\$a declare venue 1 1 tool 1 list"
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
try "a tool is renumbered" 1 "declare rows are append-only" pull_request "" 's/tool 0 find/tool 1 find/'
try "a row changes owner" 1 "declare rows are append-only" pull_request "" 's/venue 1 1 tool/venue 1 2 tool/'
try "the lock goes" 1 "restore it" pull_request oneway:ok gone
try "the label is named" 1 "sets the label oneway:ok on #7" pull_request "" "$unsafe"
try "another label" 1 "refused" pull_request "not-oneway:ok" "$unsafe"
try "the labels cannot be read" 1 "could not be read" pull_request fail "$unsafe"
try "the label on a pull request" 0 "let through by the label" pull_request $'bug\noneway:ok' "$unsafe"
try "the label in the merge queue" 0 "let through by the label oneway:ok on #7" merge_group oneway:ok "$unsafe"
try "no label in the merge queue" 1 "refused" merge_group "" "$unsafe"
try "the label after a direct merge" 0 "let through by the label oneway:ok on #7" push oneway:ok "$unsafe"
[ "$bad" = 0 ] || exit 1
echo "shape-test: $n of $n cases ok"
