#!/usr/bin/env bash
# gatetrial.sh --work DIR [OPTION]... OLD DEBT NEW [PACKAGE...]: what would another version of the gate say about our code?
# OLD builds and tests today, DEBT judges the structure today, NEW would replace both: three commits of the gate. PACKAGE is a folder like
# lib/ds/due (default: lib apps systems). The same call again goes on where it stopped; delete DIR/out/SIDE/STEP.code to repeat one step.
#   --work DIR        everything goes there: gates/, trees/, out/, table.tsv, new-keys.tsv, tests.tsv, versions.tsv, seconds.tsv
#   --product COMMIT  the commit of this repository that is looked at (default HEAD)
#   --base COMMIT     `suppressions` judges what came between it and the product (default: 100 commits before the product)
#   --gate PLACE      where the gate is fetched from
#   --modes LIST      build modes of the tests (default "release san")
#   --without-tests   only the checks that build nothing of the product
# Environment: RIGOR_CLANG, RIGOR_SYSROOT, RIGOR_MBEDTLS for tools/debt.sh; BUCK2_OLD and BUCK2_NEW, the two Buck2 programs that the gates pin.
# Exit 0: every check ran or did not exist; that a target does not build stands in tests.tsv only.
# 1: the tables are there, and a check did not run or a test target gave no answer. 2: usage, or nothing can be compared.
set -euo pipefail
export LC_ALL=C
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
stop() { echo "gatetrial: $1" >&2; exit 2; }

work='' product=HEAD base='' place=https://github.com/SimpleSoftwareOrg/c-rigor-gate modes='release san' tests=1 words=()
while [ $# -gt 0 ]; do
  case $1 in
    --work | --product | --base | --gate | --modes) [ $# -gt 1 ] && [ -n "$2" ] || stop "$1 needs a value" ;;&
    --work) work=$(realpath -m -- "$2"); shift 2 ;;
    --product) product=$2; shift 2 ;;
    --base) base=$2; shift 2 ;;
    --gate) place=$2; shift 2 ;;
    --modes) modes=$2; shift 2 ;;
    --without-tests) tests=0; shift ;;
    -*) stop "unknown option $1" ;;
    *) words+=("${1%/}"); shift ;;
  esac
done
[ -n "$work" ] && [ ${#words[@]} -ge 3 ] || stop "usage: gatetrial.sh --work DIR [OPTION]... OLD DEBT NEW [PACKAGE...]"
for commit in "${words[@]:0:3}"; do [[ $commit =~ ^[0-9a-f]{40}$ ]] || stop "$commit is no commit of the gate, 40 digits"; done
packages=("${words[@]:3}")
[ ${#packages[@]} -gt 0 ] || packages=(lib apps systems)
root=$(git rev-parse --show-toplevel) || stop "not inside of a repository"
product=$(git -C "$root" rev-parse --verify --quiet "$product^{commit}") || stop "no such product commit"
base=$(git -C "$root" rev-parse --verify --quiet "${base:-$product~100}^{commit}") || stop "no such base commit; name one with --base"
for package in "${packages[@]}"; do git -C "$root" cat-file -e "$product:$package" 2> /dev/null || stop "no folder $package in the product"; done
question="$product $base ${words[*]:0:3} ${packages[*]} $modes $tests"
mkdir -p "$work"
if [ -f "$work/question" ]; then [ "$(cat "$work/question")" = "$question" ] || stop "$work holds another question"; fi
[ -f "$work/question" ] || [ -z "$(ls -A "$work")" ] || stop "$work is not empty, and nothing of ours"
echo "$question" > "$work/question"
mkdir -p "$work/out/before" "$work/out/after" "$work/gates" "$work/trees"

fetch() { # fetch NAME COMMIT: this commit of the gate in gates/NAME, whole or not at all
  local into="$work/gates/$1"
  [ ! -d "$into" ] || return 0
  rm -rf "$into.part"
  git init -q "$into.part"
  git -C "$into.part" fetch -q --depth 1 "$place" "$2" || stop "commit $2 cannot be fetched"
  git -C "$into.part" checkout -q FETCH_HEAD
  mv "$into.part" "$into"
}
tree() { # tree SIDE GATE: the product in trees/SIDE, with this gate in its folder gate
  local into="$work/trees/$1"
  [ ! -d "$into" ] || return 0
  rm -rf "$into.part"
  git clone -q --shared --no-checkout "$root" "$into.part"
  git -C "$into.part" checkout -q --detach "$product"
  rm -rf "$into.part/gate"
  git clone -q "$work/gates/$2" "$into.part/gate"
  mv "$into.part" "$into"
}
step() { # step SIDE NAME FOLDER COMMAND...: runs it once. The code is written last, so a step that was stopped has none
  local at="$work/out/$1/$2" folder=$3 start=$SECONDS code=0
  shift 3
  [ ! -f "$at.code" ] || return 0
  (cd "$folder" && "$@") > "$at.log" 2> "$at.err" || code=$?
  echo $((SECONDS - start)) > "$at.seconds"
  echo "$code" > "$at.code"
}
rigor_of() { # rigor_of GATE: its command program, the built one where it has a build of its own
  if [ -f "$work/gates/$1/native/tools/cc_build.sh" ]; then echo "$work/gates/$1/out/release/rigor"; else echo "$work/gates/$1/gate/rigor"; fi
}
build() { # build SIDE GATE: the programs of a gate that has some
  [ ! -f "$work/gates/$2/native/tools/cc_build.sh" ] ||
    step "$1" "build-$2" "$work/gates/$2" env CC=cc JOBS="$(nproc)" native/tools/cc_build.sh release out/release
}
structure() { # structure SIDE GATE
  local at="$work/out/$1"
  [ -f "$work/gates/$2/tools/debt.sh" ] || { echo "did not exist" > "$at/structure.word"; return 0; }
  mkdir -p "$at/structure.scans"
  step "$1" structure "$work/trees/$1" env RIGOR_GATE_DIR="$work/gates/$2" bash "$work/gates/$2/tools/debt.sh" --cell simple \
    --baseline tools/debt/baseline.tsv --work "$at/structure.scans" "${packages[@]}"
}
commands() { # commands SIDE GATE: the two checks that read the tree, with the gate's own program
  local at="$work/out/$1" rigor name
  rigor=$(rigor_of "$2")
  for name in buckfiles suppressions; do
    grep -qx "$name" "$work/gates/$2/gate/order.txt" || { echo "did not exist" > "$at/$name.word"; continue; }
    if [ "$name" = buckfiles ]; then step "$1" "$name" "$work/trees/$1" "$rigor" buckfiles --root . --out "$at/$name.json"; continue; fi
    step "$1" "$name" "$work/trees/$1" "$rigor" suppressions --repo . --base "$base" --head "$product" --out "$at/$name.json"
  done
}
run_tests() { # run_tests SIDE BUCK2: the product's own scripts, with whatever gate its configuration finds
  local at="$work/out/$1" folder="$work/trees/$1" mode patterns=() fuzz=()
  export BUCK2_BIN="$2" TEST_JOBS="${TEST_JOBS:-2}" FUZZ_RUNS="${FUZZ_RUNS:-20000}"
  patterns=("${packages[@]/#/simple//}")
  patterns=("${patterns[@]/%//...}")
  for mode in $modes; do step "$1" "tests-$mode" "$folder" .github/ci/test.sh "$mode" "$at/tests-$mode" "${patterns[@]}"; done
  step "$1" fuzz-names "$folder" gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig "kind(fuzz_run, set(${patterns[*]}))"
  mapfile -t fuzz < <(grep '//' "$at/fuzz-names.log" || true)
  if [ "$(cat "$at/fuzz-names.code")" = 0 ] && [ ${#fuzz[@]} -eq 0 ]; then echo "did not exist" > "$at/random.word"; return 0; fi
  [ ${#fuzz[@]} -eq 0 ] || step "$1" random "$folder" .github/ci/fuzz.sh "$at/random" "${fuzz[@]}"
}

fetch old "${words[0]}"
fetch debt "${words[1]}"
fetch new "${words[2]}"
tree before old
tree after new
for side in "before old" "before debt" "after new"; do build ${side% *} ${side#* }; done
structure before debt
structure after new
commands before old
commands after new
if [ "$tests" = 1 ]; then
  run_tests before "${BUCK2_OLD:-/usr/local/bin/buck2}"
  run_tests after "${BUCK2_NEW:-/usr/local/bin/buck2}"
fi
exec "$here/compare.sh" "$work" "$tests" "$modes"
