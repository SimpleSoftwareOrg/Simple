#!/usr/bin/env bash
# .github/ci/timings-test.sh: timings-fetch.sh, timings-join.sh and plan.sh on small tables, with a stand-in gh: which table the shards are
# cut by when an artifact is missing or broken, how a run's times join the last ones, what a package without a time weighs, and that
# whatever table there is, the committed one too, every package is in one shard of each mode. Run by the `checks` job.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/zip" "$work/repo/.github/ci" && cd "$work/repo"
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
case "$2" in
  *artifacts\?name=timings*) [ -f "$LIST" ] && jq -r "$4" "$LIST" ;;
  https://zip/*) cat "$ZIPS/${2##*/}" 2> /dev/null ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
chmod +x "$work/bin/gh"
export PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r LIST="$work/list" ZIPS="$work/zip"
n=0 bad=0
is() { # is NAME EXPECTED ACTUAL
  n=$((n + 1))
  [ "$2" = "$3" ] || { bad=1; printf 'timings-test: %s: expected\n%s\ngot\n%s\n' "$1" "$2" "$3"; }
}
row() { printf '%s\t%s\t%s\n' "$@"; }
queue=gh-readonly-queue/main/pr-1-abc
listed() { # listed NAME BRANCH...: the artifacts, newest first
  local all=()
  while [ $# -gt 0 ]; do all+=("{\"expired\": false, \"archive_download_url\": \"https://zip/$1\", \"workflow_run\": {\"head_branch\": \"$2\"}}"); shift 2; done
  (IFS=,; echo "{\"artifacts\": [${all[*]}]}") > "$LIST"
}
zipped() { python3 -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1], "w").writestr("timings.tsv", sys.stdin.read())' "$ZIPS/$1"; }
fetched() { "$here/timings-fetch.sh" "$work/out" > "$work/said"; cat "$work/out"; }

row san seed 1 > .github/ci/timings.tsv
row san main 2 | zipped main
row san queue 3 | zipped queue
row san other 4 | zipped other
row san broken many | zipped broken
echo "no zip" > "$ZIPS/torn"
: | zipped empty
listed queue "$queue" main main
is "the newest of the queue and main" "$(row san queue 3)" "$(fetched)"
listed main main queue "$queue"
is "the newest, when it is main's" "$(row san main 2)" "$(fetched)"
listed other task/other other gh-readonly-queue/wave5/pr-1-abc main main
is "no other branch's" "$(row san main 2)" "$(fetched)"
listed torn "$queue" broken "$queue" empty "$queue" gone "$queue" main main
is "a torn, broken, empty or lost one falls back to the last good one" "$(row san main 2)" "$(fetched)"
listed torn "$queue" broken main
is "no good one falls back to the committed table" "$(row san seed 1)" "$(fetched)"
rm "$LIST"
is "no answer falls back to the committed table" "$(row san seed 1)" "$(fetched)"
echo broken > .github/ci/timings.tsv
is "a broken committed table gives none" "" "$(fetched)"

joined() { # joined FILE...: what timings-join.sh makes of them and the last timings
  rm -f "$work/new"
  "$here/timings-join.sh" "$work/old" "$work/new" "$@" > "$work/said" || echo "exit $?"
  cat "$work/new" 2> /dev/null || true
}
{ row release a 10; row san a 20; row san gone 7; } > "$work/old"
{ row san a 40; row san fresh 5; } > "$work/one"
{ row san a 30; row release a 10; } > "$work/two"
{ row san a 90; echo torn; } > "$work/bad"
want="$(row release a 10.0; row san a 30.0; row san fresh 5.0; row san gone 7)"
is "half old, half the longest new" "$want" "$(joined "$work/one" "$work/two")"
is "a missing and a broken file are left out" "$want" "$(joined "$work/one" "$work/lost" "$work/bad" "$work/two")"
is "nothing measured makes no table" "exit 1" "$(joined "$work/bad" "$work/lost")"
echo broken > "$work/old"
is "a broken last table counts for nothing" "$(row san a 40.0; row san fresh 5.0)" "$(joined "$work/one")"

git init -q .
for package in timed/one timed/two new/one; do mkdir -p "$package" && touch "$package/BUCK" "$package/a.c"; done
touch timed/two/b.c new/one/b.c
git add .
weight() { # weight PACKAGE: the seconds plan.sh gives its san shard, which holds nothing else
  "$here/plan.sh" 3 "$1" 2> /dev/null | jq -r --arg package "simple//$2:" '.include[] | select(.mode == "san" and .packages == $package) | .seconds'
}
{ row san timed/one 20; row san timed/two 80; } > "$work/times"
is "a package without a time weighs its C files at the others' rate" 60 "$(weight "$work/times" new/one)"
is "a package with a time weighs that time" 80 "$(weight "$work/times" timed/two)"
packages="$(git ls-files '*BUCK' | sed 's#/BUCK$##' | sort)"
places() { # places TIMINGS MODE: every package plan.sh puts into a shard of MODE, once for each time
  "$here/plan.sh" 3,7 "$1" 2> /dev/null | jq -r --arg mode "$2" '.include[] | select(.mode == $mode) | .packages | split(" ")[]' | sed -E 's#^simple//(.*):$#\1#' | sort
}
{ row san gone 5; row san timed/two 0; row release timed/one 9000; } > "$work/odd"
for mode in release san; do is "a table of some packages and of lost ones plans each package once ($mode)" "$packages" "$(places "$work/odd" "$mode")"; done
cd "$here/../.."
packages="$(git ls-files '*BUCK' | grep -v '^gate/' | sed 's#/BUCK$##' | sort)"
is "the committed table is one" 0 "$("$here/timings-ok.sh" "$here/timings.tsv" > /dev/null 2>&1; echo $?)"
for mode in release san; do is "the committed table plans every package of the repository once ($mode)" "$packages" "$(places "$here/timings.tsv" "$mode")"; done
[ "$bad" = 0 ] || exit 1
echo "timings-test: $n of $n cases ok"
