#!/usr/bin/env bash
# .github/ci/yaml-test.sh: yaml.awk on small texts: what it reads, as JSON, and what it refuses, for a check that asks a workflow file must never
# get half of it. Then every workflow file of this repository. Run by the `checks` job. Needs awk and jq.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
n=0 bad=0
wrong() { bad=1; printf 'yaml-test: %s\n' "$1"; }
reads() { # reads NAME JSON < YAML
  local have
  n=$((n + 1))
  have="$(awk -f "$here/yaml.awk" 2>&1 | jq -c . 2>&1)" || true
  [ "$have" = "$2" ] || wrong "$1: got $have, want $2"
}
refuses() { # refuses NAME WORDS < YAML: exit 2, these words, and nothing that could be taken for an answer
  local code=0
  n=$((n + 1))
  awk -f "$here/yaml.awk" > "$work/out" 2> "$work/said" || code=$?
  [ "$code" = 2 ] && [ ! -s "$work/out" ] && grep -qF -- "$2" "$work/said" || wrong "$1: exit $code, $(head -c 200 "$work/out" "$work/said")"
}
reads "words, numbers and nothing" '{"on":"push","a":1,"b":-2.5,"c":true,"d":null,"e":null,"f":"1.2.3","g":"no"}' <<< $'on: push\na: 1\nb: -2.5\nc: true\nd: null\ne:\nf: 1.2.3\ng: no'
reads "maps and lists by indent" '{"a":{"b":[1,{"c":2,"d":3}],"e":["x"]}}' <<< $'a:\n  b:\n    - 1\n    - c: 2\n      d: 3\n  e:\n  - x'
reads "lists and maps on one line or more" '{"a":[1,"b c",{"d":"e","f":null}],"g":{},"h":[]}' <<< $'a: [1, b c, {d: e,\n  f: }]\ng: {}\nh: [\n  ]'
reads "texts in quotes" '{"a":"it'"'"'s # no: remark","b":"x\"\\\n\ty"}' <<< $'a: \'it\'\'s # no: remark\'\nb: "x\\"\\\\\\n\\ty" # a remark'
reads "a remark needs a space before it" '{"a":"b#c","d":"e"}' <<< $'# first\na: b#c\n\n  # between\nd: e # last'
reads "the lines after |" '{"a":"x\n  y\n\n# z\n","b":"q"}' <<< $'a: |\n  x\n    y\n\n  # z\n\nb: |-\n  q\n'
reads "the lines after >" '{"a":"x y\nz\n","b":"q r"}' <<< $'a: >\n  x\n  y\n\n  z\nb: >-\n  q\n  r'
reads "a marked map stands in two places" '{"a":{"b":1},"c":{"b":1}}' <<< $'a: &one\n  b: 1\nc: *one'
# shellcheck disable=SC2016 # GitHub's own words
reads "GitHub's own words stay a text" '{"if":"${{ a == '"'b'"' && c }}"}' <<< $'if: ${{ a == \'b\' && c }}'
refuses "a name twice" "a name twice" <<< $'a: 1\na: 2'
refuses "a name twice on one line" "a name twice" <<< 'a: {b: 1, b: 2}'
refuses "a tab before the first name" "a tab" <<< $'\ta: 1'
refuses "a tab before a name" "expected a name" <<< $'a:\n\tb: 1'
refuses "a text over two lines" "a text over some lines" <<< $'a: b\n  c'
refuses "a text in quotes over two lines" "ends on another line" <<< $'a: "b\n  c"'
refuses "a line too far right" "too far right" <<< $'a:\n  b: 1\n    c: 2'
refuses "a list that is not closed" "not closed" <<< 'a: [1, 2'
refuses "a tag" "not read" <<< 'a: !x b'
refuses "a mark that nobody made" "nothing is marked" <<< 'a: *one'
refuses "a mark made twice" "marked twice" <<< $'a: &one\n  b: 1\nc: &one\n  d: 1'
refuses "a second document" "expected a name" <<< $'a: 1\n---\nb: 2'
refuses "a number in another form" "write this number" <<< 'a: 0x10'
refuses "a : inside of a plain text" "not read" <<< 'a: b: c'
refuses "words after a text in quotes" "not read" <<< 'a: "b" c'
refuses "no word at all" "nothing in it" <<< '# only this'
for file in "$here"/../workflows/*.yml; do
  n=$((n + 1))
  { awk -f "$here/yaml.awk" "$file" | jq -e '(.on | length > 0) and (.jobs | length > 0) and ([.jobs[] | (.steps // [.uses])[]] | length > 0)'; } > "$work/out" 2> "$work/said" ||
    wrong "$(basename "$file") is not read: $(head -c 300 "$work/said")"
done
[ "$bad" = 0 ] || exit 1
echo "yaml-test: $n cases ok"
