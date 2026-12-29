#!/usr/bin/env bash
# .github/ci/when-test.sh: when.sh in a throwaway repository, then every check that ci.yml starts with it: a change of each thing it reads starts
# it, a change of something else does not, and a commit that git does not know starts it. The PATHs are those of ci.yml, so a new conditional check is
# tested here by itself. Then the same of the condition of the gate-debt ratchet, which has a job's step of its own. Needs bash, git, python3 (yaml).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
export RUNNER_TEMP="$work" EVENT BASE
n=0 bad=0
is() { # is NAME WANT HAVE
  n=$((n + 1))
  [ "$2" = "$3" ] || { bad=1; printf 'when-test: %s: "%s", wanted "%s"\n' "$1" "$3" "$2"; }
}
when() { # when ARG...: "ran", "left out" or "red", by the mark that the command leaves
  local code=0
  rm -f "$work/ran"
  .github/ci/when.sh "$@" > "$work/said" 2>&1 || code=$?
  if [ -e "$work/ran" ]; then echo "ran$([ "$code" = 0 ] || echo ", $code")"; elif [ "$code" = 0 ]; then echo "left out"; else echo "red"; fi
}
change() { # change FILE: a commit on the base with a line more in FILE
  git reset -q --hard "$start" && mkdir -p "$(dirname "$1")" && echo '# more' >> "$1" && git add -A && git commit -qm change
}

mkdir -p "$work/repo/.github/workflows" "$work/repo/.github/ci" "$work/repo/tools/realgit" "$work/repo/a/deep" && cd "$work/repo" && git init -q
cp "$root/.github/ci/when.sh" .github/ci/ && cp "$root/tools/realgit/only.sh" tools/realgit/ && cp "$root/.github/workflows/ci.yml" .github/workflows/
echo a > a/one && echo a > a/deep/two && echo b > b && git add -A && git commit -qm base
start="$(git rev-parse HEAD)" BASE="$start" EVENT=pull_request
mark=(bash -c "find . -path ./.git -prune -o -type f -print | LC_ALL=C sort | tr '\n' ' ' > $work/ran")
change b
is "a change elsewhere" "left out" "$(when x a -- "${mark[@]}")"
change a/deep/two
is "a change of a folder that is read" ran "$(when x a -- "${mark[@]}")"
is "it sees what it reads and nothing else" "./a/deep/two ./a/one " "$(cat "$work/ran")"
is "a file beside the one that changed" "left out" "$(when x a/one -- "${mark[@]}")"
EVENT=merge_group
is "a merge group chooses too" "left out" "$(when x b -- "${mark[@]}")"
is "in the checkout itself" ran "$(when --here x a -- "${mark[@]}")"
is "there it sees everything" yes "$(grep -q ' ./b ' "$work/ran" && echo yes)"
is "a red check is red" "ran, 3" "$(when x a -- bash -c "touch $work/ran; exit 3")"
is "a red check in the checkout is red" "ran, 3" "$(when --here x a -- bash -c "touch $work/ran; exit 3")"
is "a path that names no file" red "$(when x a gone -- "${mark[@]}")"
is "no command" red "$(when x a --)"
for EVENT in push schedule workflow_dispatch ''; do is "a run of '$EVENT' leaves nothing out" ran "$(when x b -- "${mark[@]}")"; done
EVENT=pull_request
BASE=0123456789012345678901234567890123456789
is "a base that git does not know" ran "$(when x b -- "${mark[@]}")"
BASE=""
is "no base" ran "$(when x b -- "${mark[@]}")"
BASE="$start"
for own in .github/workflows/ci.yml .github/ci/when.sh tools/realgit/only.sh; do change "$own" && is "a change of $own" ran "$(when x b -- "${mark[@]}")"; done
git reset -q --hard "$start" && git rm -q a/deep/two && git commit -qm change
is "a file that is gone" ran "$(when x a -- "${mark[@]}")"

# Each check of ci.yml, by its own words, in a repository with one file for each PATH.
python3 - "$root/.github/workflows/ci.yml" > "$work/checks" << 'PY'
import shlex, sys, yaml
for name, job in yaml.safe_load(open(sys.argv[1]))["jobs"].items():
    for step in job["steps"]:
        for line in step.get("run", "").replace("\\\n", " ").splitlines():
            words = shlex.split(line) if ".github/ci/when.sh" in line else []
            if words:
                words = words[words.index(".github/ci/when.sh") + 1:]
                print("\t".join(words[: words.index("--")]))
PY
checks=0
while IFS=$'\t' read -r -a words; do
  checks=$((checks + 1)) flag=()
  if [ "${words[0]}" = --here ]; then flag=(--here); words=("${words[@]:1}"); fi
  name="${words[0]}" paths=("${words[@]:1}") files=()
  git reset -q --hard "$start"
  for path in "${paths[@]}"; do
    file="${path//\*/some}"
    [[ "$(basename "$file")" == *.* ]] || [ "$file" != "$path" ] || [ ! -d "$root/$path" ] || file="$file/one"
    files+=("$file")
    mkdir -p "$(dirname "$file")" && echo x >> "$file"
  done
  mkdir -p elsewhere && echo x > elsewhere/words && git add -A && git commit -qm "what $name reads"
  kept="$start" start="$(git rev-parse HEAD)" BASE="$(git rev-parse HEAD)"
  change elsewhere/words && is "$name: a change elsewhere" "left out" "$(when "${flag[@]}" "$name" "${paths[@]}" -- "${mark[@]}")"
  for file in "${files[@]}"; do change "$file" && is "$name: a change of $file" ran "$(when "${flag[@]}" "$name" "${paths[@]}" -- "${mark[@]}")"; done
  change elsewhere/words && BASE=0123456789012345678901234567890123456789
  is "$name: git cannot tell" ran "$(when "${flag[@]}" "$name" "${paths[@]}" -- "${mark[@]}")"
  start="$kept" BASE="$kept"
done < "$work/checks"
is "ci.yml has conditional checks" yes "$([ "$checks" -ge 3 ] && echo yes)"
echo "when-test: $n cases, $checks checks of ci.yml, $([ "$bad" = 0 ] && echo all right || echo "something is wrong")"
exit "$bad"
