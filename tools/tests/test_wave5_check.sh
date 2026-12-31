#!/usr/bin/env bash
# Tests of tools/wave5-check.sh: its five checks and their two halves, and the files that no tree may hold.
# Without the tools of the gate only what the half `rest` does is tested, and the other cases are skipped.   bash tools/tests/test_wave5_check.sh
set -uo pipefail
export LC_ALL=C.UTF-8 GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@localhost
export GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@localhost
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
script=$here/../wave5-check.sh root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
failed=0 passed=0 skipped=0 trees=0 name=''
bad() { echo "FAIL: $name: $1" >&2; failed=$((failed + 1)); }
counter=systems/demo_tally/counts/counter

mkdir "$work/demo"
cp -r "$here/fixtures/demo/." "$work/demo/"
find "$work/demo" -name BUCK.fixture -execdir mv {} BUCK \;
fresh() { # fresh NAME: a new copy of the sample tree, without its commit
  name=$1 trees=$((trees + 1)); cd "$work" && cp -r demo "tree$trees" && cd "tree$trees" && git init -q -b base .
}
keep() { git add -A && git commit -q -m base; }
run() { code=0; said=$("$script" "$@" 2>&1 | tr -d '\0'; exit "${PIPESTATUS[0]}") || code=$?; }
ends() { # ends EXIT TEXT...
  local text want=$1
  shift
  if [ "$code" != "$want" ]; then bad "exit $code, not $want: $(tail -n 3 <<< "$said")"; return; fi
  for text in "$@"; do [[ $said == *"$text"* ]] || { bad "no '$text' in: $(tail -n 5 <<< "$said")"; return; }; done
  passed=$((passed + 1))
}
folder() { local to=./$1; mkdir -p "${to%/*}"; }
put() { folder "$1" && printf '%s' "$2" > "./$1"; }

fresh "the sample tree"; keep; run base rest; ends 0 "wave5-check: 3 of 3 checks passed against base" " 0 findings"
fresh "a border"; keep; put systems/stray/part/BUCK 'c_library(name = "stray", srcs = ["stray.c"], deps = [])'; run base rest
ends 1 "target-without-scope systems/stray/part/BUCK" "1 of 3 checks failed against base"
fresh "no scope file"; keep; rm tools/evscopes.toml; run base rest; ends 1 "borders: error: " "checks failed against base"
fresh "a file in no list"; keep; put tools/thing/thing.c 'int thing_one(void);'; run base rest; ends 1 "file-without-limits-scope tools/thing/thing.c"
fresh "a typedef without a tag"; sed -i 's/typedef struct counter_totals {/typedef struct {/' $counter/counter.h; keep; run base rest
ends 1 "untagged $counter/counter.h:" "1 of 3 checks failed against base"

for path in .buckconfig.local .buckconfig.d/more lib/.buckconfig lib/BUCK.v2 $'lib/\u00e9/BUCK.v2' lib/PACKAGE TARGETS lib/BUCK_TREE .buckconfig.d/BUCK.fixture \
  tools/tests/fixtures/.buckconfig.d/BUCK.fixture .buckversion $'.buckconfig.d/\xff' $'lib/\xff/BUCK.v2'; do
  fresh "Buck2 reads $path"; keep; put "$path" '[rigor]'; git add -f "$path"; run base rest; ends 1 "put its lines into BUCK or .buckconfig: $path"
done
for path in .gitattributes lib/.gitattributes $'lib/\u00e9/.gitattributes'; do
  fresh "git reads $path"; keep; put "$path" '*.c text eol=crlf'; git add -f "$path"; run base rest
  ends 1 "git reads this file and writes other bytes into the tree; take it away: $path"
done
fresh "a file that git does not know"; keep; put lib/PACKAGE '[rigor]'; run base rest; ends 0 "3 of 3"
fresh "files that may be there"; keep
for path in .buckconfig .buckroot tools/tests/fixtures/demo/BUCK.fixture tools/desk/packages.txt .github/ci/local.buckconfig; do put "$path" $'\n'; git add -f "$path"; done
run base rest; ends 0 "3 of 3"

while IFS='>' read -r path target; do
  path=$(printf '%b' "$path")
  fresh "the link $path"; keep; folder "$path"; ln -s "$target" "./$path"; run base rest; ends 0 "3 of 3"
  git add -f "./$path"; run base rest; ends 1 "a link shows one file under two names; put the file itself here: \"${path//$'\n'/ }\""
done <<'EOF'
lib/other.txt>../tools/evborders.sh
lib/nowhere>/nowhere
lib/\u00e9>.
link>.
\nlink>.
\n/link>.
lib/a b>.
EOF

plain=$'[submodule "gate"]\n\tpath = gate\n\turl = https://example.invalid/gate\n'
modules() { fresh "$1"; put .gitmodules "$2"; keep; run base rest; }
modules "a plain submodule" "$plain"; ends 0 "3 of 3"
modules "a submodule that is ignored" "$plain"$'\tignore = all\n'; ends 1 "take this setting away: submodule.gate.ignore"
modules "another way to write it" "$plain"$'\tIgnore = none\n'; ends 1 "take this setting away: submodule.gate.ignore"
modules "without a value" "$plain"$'\tignore\n'; ends 1 "take this setting away"
modules "a file that git cannot read" "${plain}[submodule"; ends 2 "git cannot read .gitmodules"

while IFS='>' read -r tool words text; do # the first command that asks for these words prints what it has, then fails
  fresh "$tool fails at $words"; keep; mkdir "$work/bin$trees"
  printf '#!/bin/bash\n%s "$@"\ncode=$?\ncase "$*" in *"%s"*) exit 2 ;; esac\nexit "$code"\n' "$(command -v "$tool")" "$words" > "$work/bin$trees/$tool"
  chmod 755 "$work/bin$trees/$tool"
  PATH=$work/bin$trees:$PATH run base rest; ends 2 "$text"
done <<'EOF'
git>ls-files -s>git cannot list the links
git>ls-files -z>git cannot list the files
sed>120000>git cannot list the links
grep>BUCK_TREE>the names of the files cannot be looked through
grep>gitattributes>the names of the files cannot be looked through
EOF

fresh "many names, and no room for a file"; keep; blob=$(printf x | git hash-object -w --stdin); long=$(printf 'x%.0s' $(seq 100))
{ printf '100644 %s\tlib/.gitattributes\n' "$blob"; for number in $(seq 1000 2999); do printf '100644 %s\tlib/%s%s\n' "$blob" "$number" "$long"; done; } | git update-index --index-info
code=0; said=$(bash -c 'ulimit -f 0; exec "$0" base rest' "$script" 2>&1) || code=$?; ends 1 "take it away: lib/.gitattributes"

fresh "calls"; keep
wrong() { name="the call '$*'"; run "$@"; ends 2 "usage: tools/wave5-check.sh"; }
wrong; wrong ""; wrong base ""; wrong base all; wrong base deb; wrong base debt rest; wrong "" rest
name="a commit that is not there"; run no-such-revision rest; [ "$code" != 0 ] && passed=$((passed + 1)) || bad "exit 0"
name="this repository"; cd "$root" && run HEAD rest; ends 0 "wave5-check: 3 of 3 checks passed against HEAD" "; 0 legacy packages under no legacy root not checked; "

if [ -f "${RIGOR_GATE_DIR:-/data/simple-cache/gate-debt}/tools/catalogs.sh" ] && [ -x "${RIGOR_CLANG:-/data/simple-cache/gate-tc/llvm/bin/clang-19}" ]; then
  fresh "all five"; keep; run base; ends 0 "wave5-check: 5 of 5 checks passed against base" "6 locks of the base, 0 findings"
  fresh "a lock"; keep; sed -i 's/^head 4 097f/head 4 197f/' systems/demo_kiosk/desk/catalog/desk.lock; run base; ends 1 "lock-stale" "/evlock.sh lint check grows base' exited 1"
  fresh "the two halves are the whole"; sed -i 's/typedef struct counter_totals {/typedef struct {/' $counter/counter.h; keep
  put systems/stray/part/BUCK 'c_library(name = "stray", srcs = ["stray.c"], deps = [])'
  lines() { grep -E "^wave5-check: '|^[a-z-]+ [^ ]+: " <<< "$said" | grep -v "^borders: " | sort; }
  export RIGOR_GATE_DIR=/nonexistent-gate
  run base; whole=$(lines); ends 1 "4 of 5 checks failed against base"
  run base debt; half=$(lines); ends 1 "2 of 2 checks failed against base" "no gate directory"
  run base rest; ends 1 "2 of 3 checks failed against base"
  if [ "$whole" = "$(printf '%s\n%s\n' "$half" "$(lines)" | sort)" ]; then passed=$((passed + 1)); else bad "not the same findings"; fi
else skipped=6; fi
[ "$failed" = 0 ] || exit 1
echo "test_wave5_check: $passed passed$([ "$skipped" = 0 ] || echo ", $skipped skipped"), 0 failed"
