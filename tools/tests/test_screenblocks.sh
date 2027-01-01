#!/usr/bin/env bash
# Tests of tools/screenblocks.sh on an invented library with one page `home`, and on this repository.   bash tools/tests/test_screenblocks.sh
set -uo pipefail
export LC_ALL=C GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@localhost
export GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@localhost
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
script=$here/../screenblocks.sh repository=$(cd "$here/../.." && pwd)
face=apps/club/face
lock=$face/screens.list held=$face/tests/screens.list.held texts=$face/screens.texts places=apps/club/screens/clubd_screens_places.h
families=$'family shelf 1 3\nfamily screens 101 103\n'
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
export GIT_CEILING_DIRECTORIES=$work
name='' trees=0 passed=0 failed=0
bad() { echo "FAIL: $name: $1" >&2; failed=$((failed + 1)); }
good() { passed=$((passed + 1)); }
same() { if [ "$1" = "$2" ]; then good; else bad "wanted '$2', got '$1'"; fi; }

locks() { printf '%s' "$1" > "$lock"; printf '%s' "$1" > "$held"; }
block() { # block NAME [JQ]: a source file, changed by the words of jq
  jq -cn --arg name "$1" '{name: $name, title: "The \($name)", family: "shelf", need: ["basic"], settings: [],
    sources: [{name: "rows", read: "library.books"}], document: [{id: "root", component: "Text", text: "Книга \"one\"?"}]} | '"${2:-.}" > "$face/blocks/$1.json"
}
page() { jq -cn '{name: "home", title: "Home", address: "/", family: "shelf", need: ["basic"], blocks: [$ARGS.positional[] | {block: .}]}' --args "$@" > "$face/standard/home.json"; }
fresh() { # fresh NAME: the library in a new folder
  name=$1 trees=$((trees + 1)); mkdir -p "$work/$trees" && cd "$work/$trees" && mkdir -p "$face/blocks" "$face/standard" "$face/tests" apps/club/screens
  locks "$families"; block books; page books
}
run() { code=0; said=$(bash "$script" "$@" 2>&1) || code=$?; }
written() { run write; [ "$code" = 0 ] && good || bad "write: exit $code: $said"; }
clean() { run check; same "$code$said" 0; }
sums() { find . -type f -not -path './.git/*' -exec md5sum {} + | sort; }
refused() { # refused TEXT: one sentence with TEXT, and no file is changed
  local before
  before=$(sums)
  run write
  [ "$code" = 2 ] && [[ $said == *"$1"* ]] && [[ $said != *$'\n'* ]] && [ "$(sums)" = "$before" ] && good || bad "wanted exit 2, one line and '$1', got exit $code: $said"
}

fresh "written twice gives the same bytes"
block days '.settings = [{key: "rows", title: "How many", counts: "days", first: "5", least: 3, most: 40}]'
written; before=$(sums); written; same "$said" ""; same "$(sums)" "$before"; clean

fresh "a number is taken from the lock or added at its end"; written; block atlas; written
same "$(cat "$lock")" "${families}block shelf 1 books"$'\nsource shelf 1 library.books\npage shelf 1 home\nblock shelf 2 atlas'
same "$(cat "$held")" "$(cat "$lock")"
same "$(cut -d' ' -f1-3 "$texts")" $'block 1 books\nblock 2 atlas\npage 1 home'
name="the places hold the lengths of every line in bytes"
while IFS= read -r line; do
  read -r kind number title text <<< "$line"
  echo "    {.name = \"$title\", .line_bytes = $(wc -c <<< "$line"), .text_bytes = $(printf '%s' "$text" | wc -c), .number = $number, .kind = SCREENBOOK_${kind^^}},"
done < "$texts" > "$work/rows"
same "$(grep '^    {.name' "$places")" "$(cat "$work/rows")"

fresh "a text is one line of JSON without the words of the tool"
block books '.weight = [1, 64, 1] | .pages = ["home"] | .needs_place = "" | .join = {name: "both", read: "library.both", header: "a/b.h", fill: "fill_it", table: "a_table"}'
written
same "$(head -n 1 "$texts")" 'block 1 books {"name":"books","title":"The books","need":["basic"],"settings":[],"sources":[{"name":"rows","read":"library.books"}],"document":[{"id":"root","component":"Text","text":"Книга \"one\"?"}],"join":{"name":"both","read":"library.both"}}'
fresh "a document that no store would take"; block books '.document[0].text = "x" * 32768'; refused "at most 32768"

fresh "a file changed by hand is seen"; written
for path in "$texts" "$places" "$held"; do
  cp "$path" "$work/kept"
  if [ "$path" = "$held" ]; then sed -i '$d' "$path"; else echo >> "$path"; fi
  run check; same "$code $said" "1 differs, run tools/screenblocks.sh write: $path"
  written; if cmp -s "$path" "$work/kept"; then good; else bad "$path is not as before"; fi
done
name="a source changed without writing is seen"; block books '.title = "Every book"'; run check; same "$code" 1

commit() { git add -A && git commit -q -m step; }
two_branches() { # `maps` is on main with the number 2, `atlas` on the branch checked out here, with the same number
  { written; git init -q -b main; commit
    git checkout -q -b own; block atlas; written; commit
    git checkout -q main; block maps; written; commit
    git update-ref refs/remotes/origin/main main; git checkout -q own; } 2>&1
}
for way in merge rebase; do
  fresh "after a $way the number on main stays"; two_branches
  if git "$way" main > /dev/null 2>&1; then bad "the $way does not stop"; fi
  same "$(grep -c '<<<<<<<' "$lock")" 1
  run check; same "$code" 2
  refused "git checkout origin/main -- $lock $held"
  git checkout -q origin/main -- "$lock" "$held"; written
  same "$(tail -n 2 "$lock")" $'block shelf 2 maps\nblock shelf 3 atlas'; clean
done
fresh "a number on main is never given to another name"; two_branches; refused "the block 2 is 'maps' on main"; run check; same "$code" 2
git checkout -q -b late own~1; clean
block poems; written; same "$(tail -n 1 "$lock")" "block shelf 3 poems"
fresh "a lock solved by hand that moves a number of main"; two_branches; block maps; locks "$(cat "$lock")"$'\nblock shelf 3 maps\n'
refused "the block 'maps' has the number 2 on main"
fresh "a line of main deleted by hand"; two_branches; git checkout -q -b cut main; rm "$face/blocks/maps.json"; sed -i '/^block shelf 2 maps$/d' "$lock" "$held"
refused "the block 'maps' has the number 2 on main and no line here"; commit; run check; same "$code" 2

fresh "marks of a merge are refused without git too"; written; cp "$lock" "$work/kept"
for marks in "<<<<<<< HEAD" "=======" ">>>>>>> main" "||||||| base"; do { cat "$work/kept"; echo "$marks"; } > "$lock"; refused "take the lock of main, then run write again"; done
fresh "a lock without its last line end"; written; locks "$(cat "$lock")"; refused "the last line has no end"

wrong() { name="the block with $1"; block books "$1"; refused "${2:-screenblocks: }"; }
fresh ""
for key in '"how far"' '"x\nblock day 9 evil"' '""' '"Far"' '"a2345678901234567890123456"'; do wrong ".settings = [{key: $key}]" "a 'key' has small letters"; done
wrong '.settings = [{key: 7}]' "'key' must be of the kind string"
for read in '"library books"' '"x\nblock day 9 evil"' '""' '"Library.books"'; do wrong ".sources = [{name: \"rows\", read: $read}]" "a source has a 'name' and a 'read'"; done
wrong '.sources = [{name: "rows", read: null}]' "'read' must be of the kind string"
wrong '.family = "no such"' "has no free number"
wrong '.family = 1' "'family' must be of the kind string"
wrong '.sources = {}' "'sources' must be of the kind array"
wrong '.sources = [1]' "must be an object"
wrong '.settings = ["days"]' "must be an object"
wrong 'del(.sources)' "'sources' is missing"
wrong '.name = "other"' "the file must be named after its 'name'"
raw() { name="the file $1"; printf '%b' "$1" > "$face/blocks/books.json"; refused "$2"; }
raw '[' "books.json: parse error"
raw '' "holds no value or more than one"
raw '{} {}' "holds no value or more than one"
raw '{"name":"books","name":"books"}' 'the name "name" stands twice'
raw '{"a":{"b":1},"a":{"c":2}}' 'the name "a" stands twice'
raw '{"a":[1,NaN]}' "NaN is no number"
raw '{"a":"\0377"}' "is not UTF-8"
raw '{"a":"\0000"}' "holds a byte 0"
name="a file nested too deep"; printf '[%.0s' $(seq 100000) > "$face/blocks/books.json"; refused "parse error"
name="a folder among the sources"; block books; mkdir "$face/blocks/more"; refused "is no file"

for line in "block shelf 1 atlas" "block shelf 2 books"; do
  fresh "$line stands beside block shelf 1 books"; locks "${families}block shelf 1 books"$'\n'"$line"$'\n'; refused "a number or name that stands twice"
done
for line in "block shelf 1" "block shelf x books" "family shelf 1 x" "shelf shelf 1 books" ""; do
  fresh "the line '$line' in the lock"; locks "$families$line"$'\n'; refused "$lock: "
done
fresh "a full family"; for more in atlas maps poems; do block "$more"; done; refused "the family 'shelf' has no free number for the block 'poems'"

fresh "a block that went needs its last title"; block atlas; written; rm "$face/blocks/atlas.json"; refused "the block 'atlas' has a number, but no file"
echo '{"renames":[],"gone":[{"name":"atlas","title":"The atlas"}]}' > "$face/gone.json"; written; clean; same "$(grep -c atlas "$texts")" 0
echo '{"renames":[{"old":"atlas","new":"maps"}],"gone":[]}' > "$face/gone.json"; refused "not in agreement with"
echo '{"renames":[],"gone":[],"more":1}' > "$face/gone.json"; refused "'more' is not known here"
fresh "a page names only blocks that have a file"; page books atlas; refused "'atlas' has no file"
fresh "a removed line of the lock"; written; sed -i '/^source /d' "$lock"; refused "lines are only added"
fresh "calls"; for words in "" "look" "write check"; do run $words; same "$code $said" "2 usage: screenblocks.sh write | check"; done

name="the numbers of this repository that were approved never change"; cd "$repository" || exit 1
for row in "block 1 tonight" "block 2 night_plan" "block 3 my_shifts" "block 4 coming" "block 5 links" "page 1 tonight" "page 2 night" "page 3 shifts" "page 4 nights" \
  "page 101 menu" "setting 101 days" "setting 102 rows" "source 1 calendar.night" "source 2 calendar.upcoming" "source 3 shifts.mine"; do
  read -r kind number title <<< "$row"
  same "$(grep -cE "^$kind [a-z]+ $number $title\$" "$lock")" 1
done
name="the written files of this repository are those of its sources"; clean
[ "$failed" = 0 ] || exit 1
echo "test_screenblocks: $passed passed, 0 failed"
