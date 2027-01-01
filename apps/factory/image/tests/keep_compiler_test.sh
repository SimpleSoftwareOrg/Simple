#!/usr/bin/env bash
# Tests of simple/keep-compiler.sh with a gate and a main of its own, and a stand-in for docker.   bash apps/factory/image/tests/keep_compiler_test.sh
set -uo pipefail
keep=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/simple/keep-compiler.sh
work=$(mktemp -d)
trap 'chmod -R u+w "$work"; rm -r "$work"' EXIT
export LC_ALL=C GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=protocol.file.allow GIT_CONFIG_VALUE_0=always
export GIT_AUTHOR_NAME=a GIT_AUTHOR_EMAIL=a@example.org GIT_COMMITTER_NAME=a GIT_COMMITTER_EMAIL=a@example.org
name='' cases=0 passed=0 failed=0 code=0 state='' all=''
good() { passed=$((passed + 1)); }
bad() { echo "FAIL: $name: $1" >&2; failed=$((failed + 1)); }
same() { if [ "$1" = "$2" ]; then good; else bad "wanted '$2', got '$1'"; fi; }
fits() { if [[ "$1" =~ $2 ]]; then good; else bad "'$1' does not fit '$2'"; fi; }
rule=$'fetched_tree(\n    name = "llvm",\n    url = "https://example.org/llvm",\n)\n'
mkdir "$work/tools"
cat > "$work/tools/docker" << 'DOCKER'
#!/bin/sh
echo "$1" >> "$SAID"
case "$1" in
  ps) cat "$BOXES" ;;
  run)
    [ ! -e "$SAID.refuse" ] || exit 125
    for word in "$@"; do case "$word" in --volume=*:/cache) cache="${word#--volume=}"; cache="${cache%:/cache}" ;; esac; done
    mkdir "$cache/tree"; printf %s "$GIVES" > "$cache/tree/clang" ;;
esac
DOCKER
chmod 755 "$work/tools/docker"
export PATH="$work/tools:$PATH"

commit() { git -C "$1" add -A && git -C "$1" commit -q -m one "${@:2}"; }
fresh() { # fresh NAME: a gate, a main that holds it, an empty store and an empty working folder
  name=$1 cases=$((cases + 1)) base=$work/$cases
  store=$base/store folder=$base/work gate=$base/gate main=$base/main
  mkdir -p "$store" "$folder" "$gate/toolchains"
  : > "$base/boxes"
  : > "$base/said"
  export SAID=$base/said BOXES=$base/boxes GIVES=one KEEP_URL=$main KEEP_FREE_GB=0
  printf %s "$rule" > "$gate/toolchains/BUCK"
  printf rule > "$gate/toolchains/fetch.bzl"
  printf one > "$gate/toolchains/llvm.manifest"
  echo 'cmp -s "$1/clang" "$2"' > "$gate/toolchains/tree_manifest.sh"
  { git init -q -b main "$gate" && commit "$gate" && git init -q -b main "$main" &&
    git -C "$main" submodule --quiet add "$gate" gate && commit "$main"; } 2> "$base/git" || bad "$(cat "$base/git")"
}
pin() { # pin FILE TEXT: the gate gets another file, and main that gate
  mkdir -p "$(dirname "$gate/$1")" && printf %s "$2" > "$gate/$1" && commit "$gate"
  git -C "$main/gate" pull -q origin main && commit "$main"
}
another() { pin toolchains/fetch.bzl "another rule"; }
moves() { commit "$main" --allow-empty; } # a main with a new commit and the same gate
run() { # run [NAME=VALUE...]: its exit in $code, its state in $state, the kept compilers in $all
  code=0
  env "$@" timeout 60 "$keep" "$store" "$folder" image > "$base/out" 2>&1 || code=$?
  state=$(cat "$folder/state" 2> /dev/null)
  all=$(trees)
}
trees() { [ ! -d "$store/trees" ] || find "$store/trees" -mindepth 1 -maxdepth 1 -type d -printf '%f\n' | sort; }
many() { trees | grep -c .; }
runs() { grep -c '^run$' "$SAID"; }
old() { if [ -e "$store/trees/$1.main" ]; then touch -d '8 days ago' "$store/trees/$1.main"; else bad "$1 has no mark"; fi; }
there() { if [ -d "$store/trees/$1" ]; then echo yes; else echo no; fi; }

fresh "the compiler of main is laid once"
run; same "$code $(many)" "0 1"; same "$state" "is there: $all"
first=$state
run KEEP_FREE_GB=999999; same "$code $state" "0 $first"; same "$(runs)" 1

fresh "a new pin gets its own, and the old one stays"
run; first=$all; another
run; same "$code $(runs) $(many) $(there "$first")" "0 2 2 yes"
if [[ "$state" != *"$first"* ]]; then good; else bad "the state names the old one: $state"; fi

fresh "an old one goes after a week when no box works"
run; first=$all; another; run; old "$first"
echo 3f > "$BOXES"; run; same "a box works: $(there "$first")" "a box works: yes"
rm "$BOXES"; run; same "docker does not say: $(there "$first")" "docker does not say: yes"
: > "$BOXES"; run; same "$(there "$first") $(many)" "no 1"
old "$all"; run; same "the one of main stays: $(many)" "the one of main stays: 1"

fresh "an old one goes before the room is measured"
run; first=$all; another
run KEEP_FREE_GB=999999; fits "$state" "less than 999999 GB are free"; same "$all" "$first"
old "$first"; run KEEP_FREE_GB=999999; fits "$state" "less than 999999 GB are free"; same "$all" ""
run; same "$code $(many)" "0 1"

fresh "what it did not lay stays"
run; mark=$store/trees/$all.main; rm "$mark" || bad "no mark"; moves; mkdir "$store/trees/another"
run; another; run; same "$([ -e "$mark" ] && echo marked) $(many)" " 3"

fresh "a changed one is told when main moves"
run; held=$store/trees/$all
chmod 755 "$held" && chmod 644 "$held/clang" && printf two > "$held/clang"
moves; run; fits "$state" "not the one of the gate's list"
git -C "$main" reset -q --hard HEAD~1
run; fits "$state" "not the one of the gate's list"

fresh "a new download is fetched when the compiler stays"
run
pin third_party/BUCK "$(printf 'http_archive(\n    url = "https://example.invalid/more",\n    sha256 = "%s",\n)' "$(printf 'ab%.0s' {1..32})")"
run; fits "$state" "^MISSING since .*: a pinned download cannot be fetched, so builds"
run KEEP_FREE_GB=999999; fits "$state" "^MISSING since .*: less than 999999 GB are free, so builds"
another; run; fits "$state" "^MISSING since .*: runs of Simple end at their start, because a pinned download"

fresh "the week begins when main leaves"
run; first=$all; old "$first"; another; run; same "$(there "$first")" yes

fresh "what a killed one left goes"
run; left=("$folder/factory-compiler.abc" "$store/trees/abc.gone")
mkdir -m 500 "${left[@]}"; run
for one in "${left[@]}"; do if [ ! -e "$one" ]; then good; else bad "$one is still there"; fi; done

fresh "a gate that cannot be fetched is not called missing"
run; moves; mv "$gate" "$base/away"
rm -rf "$folder/simple/gate" "$folder/simple/.git/modules"
run; fits "$state" "^UNKNOWN since .*: the gate of main cannot be fetched"
mv "$base/away" "$gate"; pin toolchains/BUCK "${rule/fetched_tree/taken_tree}"
run; fits "$state" "^MISSING since "

fresh "a state that cannot be written is no old one"
run; mkdir "$folder/state.next"; run; same "$code $state" "1 "

fresh "a folder that is not there is an error"
mv "$folder" "$base/work-away"; run; same "$code $state" "64 "
mv "$base/work-away" "$folder"; run; mv "$store" "$base/away"
run; fits "$state" "^MISSING since .*: runs of Simple end at their start, because there is no folder"

fresh "a gate that moved is followed"
run; mv "$gate" "$base/moved"; gate=$base/moved
git -C "$main" submodule --quiet set-url gate "$gate" && git -C "$main" submodule --quiet sync gate
another; run; same "$code $(many)" "0 2"

fresh "what is wrong stands in the state until it is right"
touch "$SAID.refuse"; run; same "$code $all" "1 "
fits "$state" "^MISSING since .*: runs of Simple end at their start, because it was not unpacked"
run KEEP_FREE_GB=999999; fits "$state" "less than 999999 GB are free"
rm "$SAID.refuse"; run GIVES=another; fits "$state" "not the one of the gate's list"; same "$all" ""
run; same "$code $(ls "$folder/since" 2> /dev/null)" "0 "

fresh "a gate that names its compiler in another way is told"
pin toolchains/BUCK "${rule/fetched_tree/taken_tree}"; run; fits "$state" "names its compiler in a new way"

fresh "a main that cannot be read changes nothing"
run; first=$state; run KEEP_URL="$base/nothing"; same "$code $state" "1 $first"

fresh "two at once do not disturb each other"
exec 8> "$folder/lock"; flock 8; run 8>&-; exec 8>&-
same "$code $state $(runs)" "0  0"

echo "keep_compiler_test: $passed passed, $failed failed"
[ "$failed" = 0 ]
