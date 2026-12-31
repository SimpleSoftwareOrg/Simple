#!/usr/bin/env bash
# .github/ci/tool-tests.sh BASE: the Python tests of the repository's own tools, against the commit BASE; with the word `all` in its place every
# one of them, whatever changed (the nightly, a push that was not tested, a run by hand). Two groups:
# - tools/tests, the tests of evlock, evborders, evshape, house, debtcheck and wave5-check, when something they read differs from
#   BASE: a file directly in tools/ or under tools/borders/ or tools/tests/, lib/mod/http/catalog/, the gate pin, .gitmodules, or this script. (tools/wave5-check.sh judges
#   the repository itself on every change.)
# - every tests/test_*.py or tests/test_*.sh that git knows below the folders named in "folders": all when something below these
#   folders or one of this script's files differs; else each one whose own line "# reads: WORD..." (first 40 lines, words as git takes them
#   behind "--") names a file that differs. Those in tool-tests-not-run.txt cannot run here and are printed with the reason, each time.
# Each file runs in a process of its own, all at once. A file that fails, or in which no test ran or all were skipped, fails the step with
# its whole output; one of the folders without any test fails it too. When a file of this script differs, its own test
# tool-tests-test.sh runs first. Needs git, python3 and the gate (setup.sh).
set -euo pipefail
base="$1"
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
list=.github/ci/tool-tests-not-run.txt folders=(tools/checks tools/findticket tools/graphask tools/lake tools/nightfind tools/pair)
start=$SECONDS failed=0
[ "$base" = all ] || changed="$(git diff --ignore-submodules=none --name-only --no-renames "$base" HEAD)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
declare -A running=() known=() reason=()
wrong() { echo "tool tests: $1"; failed=1; }
differs() { [ "$base" = all ] || grep -qE "$1" <<< "$changed"; }

begin() { # begin NAME FOLDER COMMAND...: one test file in a process of its own
  local name="$1" folder="$2"
  shift 2
  mkdir -p "$(dirname "$work/$name")"
  (cd "$folder" && exec timeout -k 10 900 "$@") > "$work/$name" 2>&1 < /dev/null &
  running[$name]=$!
}

judge() { # judge NAME: waits for it; red unless it ended with 0 and at least one test ran to its end and was not skipped
  local name="$1" status=0
  wait "${running[$name]}" || status=$?
  if [ "${name%.sh}" != "$name" ]; then
    local last=""
    last="$(awk 'NF { line = $0 } END { print line }' "$work/$name")"
    if [ "$status" -ne 0 ] || ! [[ "$last" =~ ^test_[A-Za-z0-9_]+:\ [1-9][0-9]*\ passed(,\ [0-9]+\ skipped)?,\ 0\ failed$ ]]; then
      wrong "$name failed (exit $status)"
      cat "$work/$name"
    else
      echo "tool tests: $name: $last"
    fi
  elif [ "$status" -ne 0 ] || ! grep -qE '^Ran [1-9]' "$work/$name" || ! grep -qE '(^|[.]{3} )ok$' "$work/$name"; then
    wrong "$name failed (exit $status)"
    cat "$work/$name"
  else
    echo "tool tests: $name: $(grep -E '^Ran ' "$work/$name" | tail -n 1), $(grep -E '^OK' "$work/$name" | tail -n 1)"
  fi
}

read_list() { # fills reason: file -> why it cannot run here
  local file why
  while read -r file why || [ -n "$file" ]; do
    case "$file" in '' | '#'*) continue ;; esac
    if [ -z "${known[$file]:-}" ]; then
      wrong "$list: $file is no test below ${folders[*]}"
    elif [ -z "$why" ] || [ -n "${reason[$file]:-}" ]; then
      wrong "$list: $file has no reason or stands twice"
    else
      reason[$file]="$why"
      echo "tool tests: not run: $file: $why"
    fi
  done < "$list"
}

starts() { # starts FILE: does a file differ that its "# reads:" line names; a word that names no file is red
  local words word
  read -r -a words <<< "$(sed -nE '1,40s/^# reads: +(.+)$/\1/p' "$1" | tr '\n' ' ')"
  [ "${#words[@]}" -gt 0 ] || return 1
  for word in "${words[@]}"; do
    [ -n "$(git ls-files -- "$word")" ] || wrong "$1: '# reads: $word' names no file"
  done
  [ "$base" = all ] || [ -n "$(git diff --ignore-submodules=none --name-only --no-renames "$base" HEAD -- "${words[@]}")" ]
}

if differs '^\.github/ci/tool-tests[^/]*$'; then
  .github/ci/tool-tests-test.sh || wrong "tool-tests-test.sh failed"
fi
if differs '^(gate|\.gitmodules|tools/[^/]+|tools/(borders|tests)/.+|lib/mod/http/catalog/.+|\.github/ci/tool-tests\.sh)$'; then
  for file in tools/tests/test_*.py; do
    begin "$file" tools/tests python3 -B -m unittest -v "$(basename "$file" .py)"
  done
  for file in tools/tests/test_*.sh; do
    [ -f "$file" ] || continue
    begin "$file" tools/tests bash "$(basename "$file")"
  done
else
  echo "tool tests: no checker and no test of one changed"
fi
mapfile -d '' -t found < <(git ls-files -z -- "${folders[@]}" | grep -zE '/tests/test_[^/]*\.(py|sh)$')
for file in "${found[@]}"; do known[$file]=1; done
for folder in "${folders[@]}"; do
  [[ " ${found[*]}" == *" $folder/"* ]] || wrong "git knows no tests/test_*.py or tests/test_*.sh below $folder"
done
read_list
whole=0
[ "$base" != all ] && git diff --ignore-submodules=none --quiet "$base" HEAD -- "${folders[@]}" '.github/ci/tool-tests*' || whole=1
for file in "${found[@]}"; do
  wanted=$whole
  ! starts "$file" || wanted=1
  if [ "$wanted" = 1 ] && [ -z "${reason[$file]:-}" ]; then
    if [ "${file%.sh}" != "$file" ]; then
      begin "$file" . bash "$file"
    else
      begin "$file" . python3 -I -B "$file" -v
    fi
  fi
done
for name in "${!running[@]}"; do judge "$name"; done
echo "tool tests: ${#running[@]} files in $((SECONDS - start)) s"
exit "$failed"
