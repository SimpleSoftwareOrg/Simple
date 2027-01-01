#!/usr/bin/env bash
# .github/ci/checks-only-test.sh: holds every line of checks-only.txt to what it claims, for every file it stands for in this tree. The line
# names at least one file of the repository; no target of the build graph owns such a file (Buck2's owner()); no BUCK file or source outside
# tools/tests names one (checks-only-named.sh) or, for a pattern, the folder of one; and no job of ci.yml but the `checks` jobs reads one, by the job's
# steps or by any script of .github/ci they run, followed through the scripts those run. The test and fuzz legs take the files away before
# they build (checks-only-away.sh), so a reader that no search finds fails there. First the two scripts themselves, on a small repository.
# Run from Simple's root after setup.sh. Needs bash, git and jq.
set -euo pipefail
list=.github/ci/checks-only.txt bad=0 here="$PWD/.github/ci"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail() { echo "checks-only: $1" >&2; bad=1; }

small() { # small NAME WANT COMMAND...: what COMMAND says or leaves in a small repository whose list has one file and two patterns
  local name="$1" want="$2" have
  shift 2
  rm -rf "$work/small" && mkdir -p "$work/small/.github/ci" "$work/small/a/deep/tests" "$work/small/tools/tests"
  have="$(cd "$work/small" && git init -q . && printf '# list\n\na/one.txt\na/*.json\n**/tests/real.sh\n' > "$list" &&
    touch a/one.txt a/x.json a/deep/y.json a/deep/tests/real.sh a/two.txt .github/ci/fuzz-seconds.tsv && echo '"a/x.json"' > tools/tests/t.c &&
    git add . && "$@" 2>&1)" || have="$have (exit $?)"
  [ "$have" = "$want" ] || fail "$name: '$have', want '$want'"
}
# shellcheck disable=SC2329 # called by small
left() { "$here/checks-only-away.sh" > /dev/null && find . -type f -not -path './.git/*' | LC_ALL=C sort | tr '\n' ' '; }
# shellcheck disable=SC2329 # called by small
none() { echo '# nothing' > "$list" && "$here/checks-only-away.sh"; }
# shellcheck disable=SC2329 # called by small
names() { echo "$1" > a/code.c && git add . && printf 'a/one.txt\na/x.json\n' | "$here/checks-only-named.sh"; }
small "a leg keeps the files that are not listed" "./.github/ci/checks-only.txt ./a/deep/y.json ./a/two.txt ./tools/tests/t.c " left
small "an empty list takes nothing away" "checks-only-away: checks-only.txt names no file (exit 1)" none
small "a file that nobody names" "" names 'a/deep/y.json'
small "a file that a source names by its path" 'a/code.c:1:open("a/x.json")' names 'open("a/x.json")'
small "a file that a source names by its label" 'a/code.c:1:"//a:one.txt"' names '"//a:one.txt"'

mapfile -t lines < <(grep -vE '^(#|$)' "$list")
[ "${#lines[@]}" -gt 0 ] || { fail "$list names no file"; exit 1; }
: > "$work/files"
: > "$work/folders"
: > "$work/names"
for line in "${lines[@]}"; do
  git ls-files -s -- ":(glob)$line" | awk -F'\t' '$1 ~ /^100/ { print $2 }' > "$work/these"
  [ -s "$work/these" ] || fail "'$line' names no file of the repository"
  cat "$work/these" >> "$work/files"
  if [[ "${line##*/}" == *'*'* ]]; then sed -n 's#/[^/]*$##p' "$work/these" >> "$work/folders"
  elif [[ "$line" == *'*'* ]]; then echo "${line##*/}" >> "$work/names"; fi
done
sort -u -o "$work/files" "$work/files"
[ "$(wc -l < "$work/files")" -le 2000 ] || { fail "$(wc -l < "$work/files") files: a pattern stands for far too many"; exit 1; }
sort -u -o "$work/folders" "$work/folders"
mapfile -t files < "$work/files"
.github/ci/checks-only-named.sh < "$work/files" > "$work/named" || fail "cannot look for the names of the files"
[ ! -s "$work/named" ] || fail "a file is named by $(head -n 3 "$work/named" | cut -c 1-300)"
# A pattern that ends in a whole name ("**/callbacks.toml"): who reads such a file, by a path put together while it runs too, says that name.
if [ -s "$work/names" ]; then
  git grep -nFw -f "$work/names" -- '*BUCK' '*.bzl' '*.c' '*.h' ':!tools/tests' > "$work/said" || [ $? = 1 ] || fail "cannot look for the names of a pattern"
  [ ! -s "$work/said" ] || fail "the name of a pattern is said by $(head -n 3 "$work/said" | cut -c 1-300)"
fi
# Any other pattern stands for what a folder holds. A folder by itself ("a/b", "a/b/%s.json"), not as a part of a longer path ("a/b/c.h") or of a label ("//a/b:c").
git grep -nF -f "$work/folders" -- '*BUCK' '*.bzl' '*.c' '*.h' ':!tools/tests' > "$work/lines" || [ $? = 1 ] || fail "cannot look for the names of the folders"
sed -E 's/[.]/[.]/g; s#.*#(^|[^/]|[^/]/)&(/?([^A-Za-z0-9_./:-]|$)|/[A-Za-z0-9_.-]*[%*])#' "$work/folders" > "$work/whole"
if named="$(cut -d: -f3- "$work/lines" | grep -E -f "$work/whole")"; then fail "the folder of a pattern is named: $(head -n 3 <<< "$named" | cut -c 1-300)"; fi
GIT_DIR=/nonexistent-for-buck2-identity gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig --json 'owner(%s)' "@$work/files" \
  2> /dev/null > "$work/owners" || { fail "Buck2 cannot name the owners"; exit 1; }
[ "$(jq length "$work/owners")" = "${#files[@]}" ] || fail "Buck2 answered for $(jq length "$work/owners") of ${#files[@]} files"
owned="$(jq -r 'to_entries[] | select(.value | length > 0) | "\(.key) (\(.value[0]))"' "$work/owners")"
[ -z "$owned" ] || fail "a target reads $(tr '\n' ' ' <<< "$owned")"
# Who else reads one: the steps of the other jobs, and the scripts of .github/ci they run. A file is named by its path, or as a script in its own folder
# would call it: by its name, or with its folder when the name is a plain word.
awk -f .github/ci/yaml.awk .github/workflows/ci.yml > "$work/ci.json" || fail "ci.yml cannot be read"
awk -F/ '{ word = $NF; if (word !~ /[.]/ && NF > 1) word = $(NF - 1) "/" word; print word "\t" $0 }' "$work/files" > "$work/short"
whole_word() { sed -E 's/[][().*+?{}|^$\\]/\\&/g; s/.*/(^|[^A-Za-z0-9_.-])&([^A-Za-z0-9_-]|$)/' "$@"; } # one that stands by itself
cut -f1 "$work/short" | whole_word > "$work/short.whole"
whole_word "$work/folders" > "$work/folders.whole"
readers() { # readers TEXT WHERE JOB: finds what this text names
  local file folder short
  if grep -qF -f "$work/files" "$1" || grep -qE -f "$work/short.whole" "$1"; then
    while IFS=$'\t' read -r short file; do
      if grep -qF -- "$file" "$1" || grep -qE -- "$(whole_word <<< "$short")" "$1"; then fail "$file is read by $2, which job $3 runs"; fi
    done < "$work/short"
  fi
  if [ -s "$work/folders" ] && grep -qE -f "$work/folders.whole" "$1"; then
    while IFS= read -r folder; do ! grep -qE -- "$(whole_word <<< "$folder")" "$1" || fail "the folder $folder is named by $2, which job $3 runs"; done < "$work/folders"
  fi
}
while IFS= read -r job; do
  jq -r --arg job "$job" '.jobs[$job] | .. | if type == "object" then keys[] elif type == "array" then empty else tostring end' "$work/ci.json" > "$work/text"
  readers "$work/text" "job $job" "$job"
  todo=("$work/text") seen=" "
  while [ "${#todo[@]}" -gt 0 ]; do
    text="${todo[0]}" todo=("${todo[@]:1}")
    while IFS= read -r script; do
      [ -f ".github/ci/$script" ] && [[ "$seen" != *" $script "* ]] || continue
      seen+="$script "
      grep -vE '^[[:space:]]*#' ".github/ci/$script" | sed "s#':!tools/tests'##g" > "$work/text.$script" || true # git leaves this folder out: no reader
      readers "$work/text.$script" ".github/ci/$script" "$job"
      todo+=("$work/text.$script")
    done < <(grep -oE '([.]github/ci|[$]here|[$][{]here[}])/[A-Za-z0-9_.-]+[.]sh' "$text" | sed 's#.*/##' | sort -u)
  done
done < <(jq -r '.jobs | keys[] | select(split("-")[0] != "checks")' "$work/ci.json")
for name in test fuzz; do
  jq -e --arg name "$name" '.jobs[$name].steps
    | [to_entries[] | select(.value.run == ".github/ci/checks-only-away.sh" and (.value | has("if") | not)) | .key] as $away
    | [to_entries[] | select(.value.run // "" | contains(".github/ci/in-image.sh")) | .key] as $builds
    | ($away | length) == 1 and ($builds | length) > 0 and $away[0] < $builds[0]' "$work/ci.json" > /dev/null ||
    fail "job $name must take the files away (.github/ci/checks-only-away.sh, on every run) before it builds"
done
[ "$bad" = 0 ] && echo "checks-only: ${#lines[@]} lines, ${#files[@]} files, read by no target and by no CI job but checks"
exit "$bad"
