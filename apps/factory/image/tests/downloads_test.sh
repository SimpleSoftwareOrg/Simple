#!/usr/bin/env bash
# Tests of factory-downloads, fetch-claude, the settings of Claude Code and the log of its runs, on made-up gates, stores and events; no network.
#   bash apps/factory/image/tests/downloads_test.sh        needs git, node, curl and jq
set -uo pipefail
export LC_ALL=C GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
image=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
work=$(mktemp -d)
offering=()
trap 'for one in "${offering[@]}"; do kill "$one"; done 2> /dev/null; rm -r "$work"' EXIT
name='' cases=0 passed=0 failed=0 code=0 said=''
good() { passed=$((passed + 1)); }
bad() { echo "FAIL: $name: $1" >&2; failed=$((failed + 1)); }
same() { if [ "$1" = "$2" ]; then good; else bad "wanted '$2', got '$1'"; fi; }
has() { if [[ "$1" == *"$2"* ]]; then good; else bad "'$2' is not in '$1'"; fi; }
sum() { printf %s "$1" | sha256sum | cut -d ' ' -f 1; }
right=$(sum right) other=$(sum other)
rule() { printf 'fetched_tree(\n    name = "one",\n    %surl = "%s",\n    %ssha256 = "%s",\n)\n' "${3:-}" "$1" "${3:-}" "$2"; }
compiler=$(for one in llvm sysroot; do printf 'fetched_tree(\n    name = "%s",\n    url = "https://example.org/%s",\n)\n' "$one" "$one"; done; echo x)
compiler=${compiler%x}
tree=trees/$(sum "$right"$'\n'"$(sum "$compiler")"$'\n'"$(sum rule)"$'\n')
fresh() { # fresh NAME: a repository with a gate, and a store beside it
  name=$1 cases=$((cases + 1)) base=$work/$cases
  gate=$base/gate store=$base/store build=$base/gate/toolchains/BUCK
  mkdir -p "$gate/toolchains" "$store" "$base/tools"
  git init -q "$base"
}
keep() { mkdir -p "$store/$1"; printf %s "$3" > "$store/$1/$2"; } # keep SUM NAME TEXT
run() { code=0; said=$(PATH="$base/tools:$PATH" timeout 60 "${program:-$image/factory-downloads}" "$@" 2>&1) || code=$?; }
ignored() { git -C "$base" config --get submodule.gate.ignore; }
address() { echo "http://127.0.0.1:$port/$1"; }
port=8792
offered() { # offered WORD: the program itself, but on a free port of this machine, so that two tests never meet
  for _ in {1..20}; do
    port=$((20000 + RANDOM % 12000))
    (exec 3<> "/dev/tcp/127.0.0.1/$port") 2> /dev/null || break
  done
  program=$base/factory-downloads
  sed "s/^port=8792\$/port=$port/" "$image/factory-downloads" > "$program" && chmod 755 "$program"
  run "$1" "$gate" "$store"
  program=''
  mapfile -t -O "${#offering[@]}" offering < <(pgrep -f -- " $port $store\$")
}

fresh "a stored download is named, and its sum stays"
{ rule https://example.org/a/tree.tar.xz "$right"; rule https://example.org/b/more.deb "$other" overlay_; } > "$build"
keep "$right" tree.tar.xz right; keep "$other" more.deb other
offered archives
same "$code: $said" "0: factory-downloads: 1 files of the gate name the downloads of this box"
same "$(cat "$build")" "$(rule "$(address "$right/tree.tar.xz")" "$right"; rule "$(address "$other/more.deb")" "$other" overlay_)"
same "$(ignored)" dirty
same "$(curl -q -s "$(address "$right/tree.tar.xz")")" right
same "$(curl -q -s -o /dev/null -w '%{http_code}' -I "$(address "$other/more.deb")")" 200
for one in "$right/none" "$right/" "$right" "" "$right/../../gate/toolchains/BUCK" "$right/..%2f..%2fgate%2ftoolchains%2fBUCK" "$right/%zz"; do
  same "$one $(curl -q -s --path-as-is -o /dev/null -w '%{http_code}' "$(address "$one")")" "$one 404"
done
same "$(curl -q -s "$(address "$right/tree.tar.xz")")" right

fresh "a download that is not there keeps its address"
rule https://example.org/a/tree.tar.xz "$right" > "$build"; cp "$build" "$base/before"
keep "$other" tree.tar.xz other
offered archives
same "$code: $said" "0: factory-downloads: 0 files of the gate name the downloads of this box"
same "$(cat "$build")" "$(cat "$base/before")"

fresh "a file without a line end at its end stays so"
{ rule https://example.org/a/tree "$right"; printf '# end'; } > "$build"
keep "$right" tree right
offered archives
same "$(tail -c 5 "$build")" "# end"

fresh "a folder of another kind changes and starts nothing"
rule https://example.org/a/tree.tar.xz "$right" > "$build"; cp "$build" "$base/before"
echo tree > "$store/llvm.tar"
run serve "$gate" "$store"
same "$code: $said" "0: "
same "$(cat "$build")" "$(cat "$base/before")"
same "$(ignored)" ""

fresh "the mounted store is not searched for build files"
mkdir "$gate/toolchains/prefetched"
rule https://example.org/a/tree "$right" > "$gate/toolchains/prefetched/BUCK"
keep "$right" tree right
offered archives
same "$said" "factory-downloads: 0 files of the gate name the downloads of this box"

fresh "a download is kept only with its sum"
rule https://example.org/a/tree "$right" > "$build"
fetched() { # fetched BODY: what is kept when the network gives BODY
  printf '#!/bin/sh\nwhile [ "$1" != -o ]; do shift; done\nprintf %%s "%s" > "$2"\n' "$1" > "$base/tools/curl"; chmod 755 "$base/tools/curl"
  run fetch "$gate" "$store"
  echo "$code $(cd "$store" && find . -type f)"
}
same "$(fetched wrong)" "1 "
same "$(ls "$store")" ""
same "$(fetched right)" "0 ./$right/tree"
same "$(fetched wrong)" "0 ./$right/tree"
echo changed > "$store/$right/tree"
same "$(fetched wrong)" "1 ./$right/tree"
same "$(fetched right)" "0 ./$right/tree"
same "$(cat "$store/$right/tree")" right
rule https://example.org/a/ "$right" > "$build"
fetched right > /dev/null; run fetch "$gate" "$store"
same "$code: $said" "1: factory-downloads: https://example.org/a/ names no file"

fresh "a build file that cannot be read stops both"
for one in a b c d e; do mkdir "$gate/$one"; rule "https://example.org/$one/tree" "$right" > "$gate/$one/BUCK"; done
rm "$gate/c/BUCK"; ln -s nothing "$gate/c/BUCK"
same "$(fetched right)" "1 "
run fetch "$gate" "$store"; has "$said" "c/BUCK"
if [[ "$said" != *"are in the store"* ]]; then good; else bad "it says that all is there"; fi
keep "$right" tree right
offered archives
same "$code" 1
has "$said" "c/BUCK"
same "$(ignored)" ""

with_compiler() { # with_compiler [TEXT]: a gate that names its compiler, whose unpacked tree says TEXT
  printf %s "$compiler" > "$build"
  printf right > "$gate/toolchains/llvm.manifest"
  printf rule > "$gate/toolchains/fetch.bzl"
  echo 'cmp -s "$1/clang" "$2"' > "$gate/toolchains/tree_manifest.sh"
  keep "$other" sysroot other
  [ $# = 0 ] || lay "$gate/toolchains/prefetched" "$1"
}
lay() { mkdir -p "$1/$tree"; printf %s "$2" > "$1/$tree/clang"; }
refused() { # refused WORDS: the run ends, with these words, and the gate is as it was
  cp "$build" "$base/before"
  run serve "$gate" "$store"
  same "$code" 66; has "$said" "$1"
  same "$(cat "$build")" "$(cat "$base/before")"
  same "$(ignored)$(find "$gate" -name stored.bzl)" ""
}
fresh "the unpacked compiler is used as it lies"
with_compiler right
offered serve
same "$code" 0
has "$(cat "$build")" 'load(":stored.bzl", "stored_tree")'
has "$(cat "$build")" $'stored_tree(\n    name = "llvm",\n    tree = "prefetched/'"$tree"$'",\n    url'
has "$(cat "$build")" $'fetched_tree(\n    name = "sysroot"'
has "$(cat "$gate/toolchains/stored.bzl")" TreeLibs
cp "$build" "$base/before"
offered serve
same "$code $(cat "$build")" "0 $(cat "$base/before")"

fresh "a run without the right compiler ends"
with_compiler; refused "the unpacked compiler $tree is missing"
fresh "a compiler that lies elsewhere does not count"
with_compiler; lay "$store" right; refused "is missing"
fresh "a run with a changed compiler ends"
with_compiler wrong; refused "is not the one of this gate"
fresh "a changed address ends the run, though the manifest is the same"
with_compiler right; sed -i 's#example.org/llvm#example.org/other#' "$build"; refused "is missing"
fresh "a changed rule ends the run, though the manifest is the same"
with_compiler right; echo another > "$gate/toolchains/fetch.bzl"; refused "is missing"
fresh "a gate without its manifest ends the run"
with_compiler right; rm "$gate/toolchains/llvm.manifest"; refused "the gate has not all of llvm.manifest, BUCK, fetch.bzl"
fresh "a link in the store ends the run"
with_compiler right; mv "$gate/toolchains/prefetched/$tree" "$gate/elsewhere"; ln -s "$gate/elsewhere" "$gate/toolchains/prefetched/$tree"; refused "is missing"
fresh "a gate that names its compiler in another way ends the run"
with_compiler right; sed -i 's/^fetched_tree($/fetched_tree(  # moved/' "$build"; refused "names its compiler in another way"
run name "$gate"
same "$code: $said" "66: "

fresh "both programs give the folder the same name"
with_compiler right
run name "$gate"
same "$code: $said" "0: $tree"
words=$(sed -n '/^tools="\$tree/,/^place=/p' "$image/simple/unpack-compiler.sh")
same "$(tree=$base store=/store bash -euc "$words"$'\necho "$place"')" "/store/$tree"
fresh "a call that is no call"
for words in "" "serve $gate" "what $gate $store" "serve $gate/none $store" "name"; do
  # shellcheck disable=SC2086 # several words
  run $words; same "$code" 64
done

name="fetch-claude keeps only the pinned program"
pinned() { sed -n "s/^ENV $1=//p" "$image/Dockerfile"; }
claude() { # claude BODY [THERE]: the exit, what is in the folder afterwards and the address that was asked
  local base=$work/claude
  mkdir -p "$base/image" "$base/into" "$base/tools"
  cp "$image/fetch-claude" "$base/image"
  printf 'ENV FACTORY_CLAUDE_VERSION=1.2.3\nENV FACTORY_CLAUDE_SHA256=%s\n' "$right" > "$base/image/Dockerfile"
  printf '#!/bin/sh\necho "$@" >> "%s/asked"\nwhile [ "$1" != -o ]; do shift; done\nprintf %%s "%s" > "$2"\n' "$base" "$1" > "$base/tools/curl"
  chmod 755 "$base/tools/curl"
  [ $# = 1 ] || printf %s "$2" > "$base/into/claude"
  PATH="$base/tools:$PATH" bash "$base/image/fetch-claude" "$base/into" > /dev/null 2>&1
  echo "$? $(ls "$base/into") $(grep -o 'https://.*' "$base/asked" 2> /dev/null)"
  rm -r "$base"
}
same "$(claude right)" "0 claude https://downloads.claude.ai/claude-code-releases/1.2.3/linux-x64/claude"
same "$(claude wrong)" "1  https://downloads.claude.ai/claude-code-releases/1.2.3/linux-x64/claude"
same "$(claude wrong right)" "0 claude "
has "$(pinned FACTORY_CLAUDE_VERSION | sed -E 's/^[0-9]+[.][0-9]+[.][0-9]+$/a version/')" "a version"
has "$(pinned FACTORY_CLAUDE_SHA256 | sed -E 's/^[0-9a-f]{64}$/a sum/')" "a sum"

name="the settings of Claude Code"
settings=$image/claude.json
same "$(jq -r '.permissions.allow[]' "$settings")" "$(grep '^Tools of Claude Code: ' "$image/README.md" | grep -oE '`[A-Za-z0-9_]+`' | tr -d '`')"
same "$(jq -c '[.permissions.defaultMode, .autoMemoryEnabled, .env.CLAUDE_CODE_DISABLE_AUTO_MEMORY]' "$settings")" '["dontAsk",false,"1"]'
same "$(jq -c '["Agent", "Bash(gh *)", "Bash(git push *)", "RemoteTrigger", "WebFetch", "WebSearch"] - .permissions.deny' "$settings")" "[]"

name="the log of Claude Code"
login=sk-ant-oat01-made_up_for_tests-0123456789-0123456789
echo "$login" > "$work/login"
log() { code=0; timeout 60 "$image/factory-log" --claude-login "$work/login" > "$work/out" 2> "$work/err" || code=$?; } # log < EVENTS
talk() { jq -cn --arg text "$1" '{type: "assistant", message: {content: [{type: "text", text: $text}]}}'; }
{ talk "a $login b sk-ant-oat01-another_one-0123456789 c"; echo "no event $login"; } | { log; echo "$code" > "$work/code"; }
same "$(cat "$work/code" "$work/err")" $'0\nagent: a [login] b [login] c'
same "$(head -n 1 "$work/out" | jq -c .)" "$(talk "a [login] b [login] c")"
same "$(tail -n +2 "$work/out")" "no event [login]"
line='{"type":"assistant",  "message":{"content":[{"type":"text","text":"clean"}]}}'
log <<< "$line"
same "$code $(cat "$work/out" "$work/err")" "0 $line"$'\nagent: clean'
log <<< $'{"type":"assistant","error":"authentication_failed","message":{"content":[]}}\n{"type":"result","is_error":true,"result":"No."}'
same "$code $(cat "$work/err")" $'66 error: authentication_failed\nerror: No.'
talk '{"error":"authentication_failed"}' > "$work/events"
log < "$work/events"
same "$code" 0
jq -cn '{type: "assistant", message: {content: [{type: "text", text: ("word and more / " * 60000)}]}}' > "$work/events"
log < "$work/events"
same "$code $(jq -r '.message.content[0].text | length' "$work/out")" "0 960000"

echo "downloads_test: $passed passed, $failed failed"
[ "$failed" = 0 ]
