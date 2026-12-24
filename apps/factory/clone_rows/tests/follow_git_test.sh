#!/usr/bin/env bash
set -euo pipefail

if ! command -v git > /dev/null 2>&1; then
  echo "follow_git_test: git is not available" >&2
  exit 1
fi
git_bin="$(command -v git)"
work="$(mktemp -d "${TMPDIR:-/tmp}/follow-git-test.XXXXXX")"
cleanup() {
  rm -rf -- "$work"
}
trap cleanup EXIT

row_copy='clone --quiet --no-checkout --no-hardlinks --template= -- .'
row_sparse='sparse-checkout set --no-cone /* !AGENTS.md !AGENTS.override.md !CLAUDE.md !CLAUDE.local.md !GEMINI.md !.cursorrules !.mcp.json !opencode.json !opencode.jsonc !.claude !.agent !.agents !.opencode !.gemini !.cursor !.codex'
row_switch='switch --quiet --detach'
row_unremote='remote remove origin'
row_gate='-c protocol.file.allow=always -c submodule update --quiet --init gate'
row_apply='--attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904 apply --index --whitespace=nowarn'
row_diff='--no-replace-objects --attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904 diff --cached --no-ext-diff --no-textconv --binary --no-renames --no-color --full-index --unified=3 --inter-hunk-context=0 --diff-algorithm=myers --indent-heuristic --src-prefix=a/ --dst-prefix=b/ --ignore-submodules=none --'

read -r -a copy_arr <<< "$row_copy"
set -f
read -r -a sparse_arr <<< "$row_sparse"
set +f
read -r -a switch_arr <<< "$row_switch"
read -r -a unremote_arr <<< "$row_unremote"
read -r -a gate_arr <<< "$row_gate"
read -r -a apply_arr <<< "$row_apply"
read -r -a diff_arr <<< "$row_diff"

fail() {
  echo "follow_git_test: $*" >&2
  exit 1
}

git_clean() {
  env -i LC_ALL=C PATH=/usr/bin:/bin GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_TERMINAL_PROMPT=0 \
    "$git_bin" "$@"
}

git_make() {
  git_clean -c user.name=t -c user.email=t@example.invalid -c commit.gpgsign=false "$@"
}

clone_mirror() {
  local mirror="$1" hooks="$2" clone="$3" rev="$4"
  (cd "$clone" && git_clean "${copy_arr[@]:0:5}" "--config=core.hooksPath=$hooks" "${copy_arr[5]}" "$mirror" "${copy_arr[6]}")
  (cd "$clone" && git_clean "${sparse_arr[@]}")
  (cd "$clone" && git_clean "${switch_arr[@]}" "$rev")
}

make_clone() {
  local name="$1"
  local base_dir="$work/$name"
  local src="$base_dir/src"
  local mirror="$base_dir/mirror"
  local hooks="$base_dir/hooks"
  local clone="$base_dir/clone"
  mkdir -p "$src" "$hooks" "$clone"
  git_make init -q --initial-branch=main "$src"
  printf 'hello\n' > "$src/keep.txt"
  printf 'bye\n' > "$src/gone.txt"
  printf 'mode\n' > "$src/exec.txt"
  printf 'both\n' > "$src/exec_edit.txt"
  printf 'no newline' > "$src/nonl.txt"
  printf 'one\r\ntwo\r\n' > "$src/crlf.txt"
  printf 'rules\n' > "$src/AGENTS.md"
  mkdir -p "$src/sub" "$src/.claude"
  printf 'sub rules\n' > "$src/sub/AGENTS.md"
  printf 'claude\n' > "$src/CLAUDE.md"
  printf 'inside\n' > "$src/sub/inside.txt"
  ln -s "$work/$name-outside" "$src/out_link"
  ln -s sub "$src/in_link"
  git_make -C "$src" add -A
  git_make -C "$src" commit -q -m base
  base="$(git_make -C "$src" rev-parse HEAD)"
  git_clean clone -q --mirror "$src" "$mirror"
  clone_mirror "$mirror" "$hooks" "$clone" "$base"
  echo "$clone"
}

step_apply() {
  local clone="$1" patch="$2"
  (cd "$clone" && git_clean "${apply_arr[@]}" "$patch")
}

step_diff() {
  local clone="$1" rev="$2" out="$3"
  local last=$(( ${#diff_arr[@]} - 1 ))
  (cd "$clone" && git_clean "${diff_arr[@]:0:$last}" "$rev" "${diff_arr[$last]}" > "$out")
}

make_patch_from_work() {
  local name="$1" patch="$2"
  local clone
  local rev
  clone="$(make_clone "$name")"
  rev="$(git_clean -C "$clone" rev-parse HEAD)"
  shift 2
  (cd "$clone" && "$@")
  step_diff "$clone" "$rev" "$patch"
}

edit_normal() {
  rm gone.txt
  chmod +x exec.txt
  printf 'both changed\n' > exec_edit.txt
  chmod +x exec_edit.txt
  : > empty.txt
  printf 'no newline two' > nonl.txt
  printf 'one\r\nthree\r\n' > crlf.txt
  git_clean add -A
}
make_patch_from_work normal_src "$work/normal.patch" edit_normal
clone="$(make_clone normal)"
base="$(git_clean -C "$clone" rev-parse HEAD)"
before="$base"
step_apply "$clone" "$work/normal.patch"
step_diff "$clone" "$base" "$work/normal.out"
cmp -s "$work/normal.patch" "$work/normal.out" || fail "normal patch did not round-trip"
[ "$(git_clean -C "$clone" rev-parse HEAD)" = "$before" ] || fail "normal patch committed something"
[ -x "$clone/exec.txt" ] && [ -x "$clone/exec_edit.txt" ] && [ ! -e "$clone/gone.txt" ] || fail "normal tree wrong"
echo "follow_git_test: normal patch ok"

edit_binary() {
  printf '\000\001\002\003\377' > bin.dat
  git_clean add bin.dat
}
make_patch_from_work bin_src "$work/bin.patch" edit_binary
clone="$(make_clone bin)"
base="$(git_clean -C "$clone" rev-parse HEAD)"
step_apply "$clone" "$work/bin.patch"
step_diff "$clone" "$base" "$work/bin.out"
cmp -s "$work/bin.patch" "$work/bin.out" || fail "binary patch did not round-trip"
echo "follow_git_test: binary patch (patch_check refuses it before step 7) ok"

for kind in out_link in_link; do
  mkdir -p "$work/sym_${kind}-outside"
  clone="$(make_clone "sym_${kind}")"
  cat > "$work/sym_${kind}.patch" <<EOF
diff --git a/$kind/evil.txt b/$kind/evil.txt
new file mode 100644
index 0000000000000000000000000000000000000000..e69de29bb2d1d6434b8b29ae775ad8c2e48c5391
EOF
  err=0
  step_apply "$clone" "$work/sym_${kind}.patch" > /dev/null 2> "$work/sym_${kind}.err" || err=$?
  [ "$err" -ne 0 ] || fail "git apply took write through $kind"
  grep -q "beyond a symbolic link" "$work/sym_${kind}.err" || fail "wrong error for $kind: $(cat "$work/sym_${kind}.err")"
  [ -z "$(ls -A "$work/sym_${kind}-outside")" ] || fail "outside dir changed for $kind"
  [ ! -e "$clone/sub/evil.txt" ] || fail "inside dir changed for $kind"
  [ -z "$(git_clean -C "$clone" status --porcelain)" ] || fail "clone dirty after $kind"
done
echo "follow_git_test: write through symlink refused ok"

clone="$(make_clone linktype)"
cat > "$work/linktype.patch" <<'EOF'
diff --git a/in_link b/in_link
index 0000000000000000000000000000000000000000..ce013625030ba8dba906f756967f9e9ca394464a 100644
--- a/in_link
+++ b/in_link
@@ -1 +1 @@
-sub
+hello
EOF
err=0
step_apply "$clone" "$work/linktype.patch" > /dev/null 2> "$work/linktype.err" || err=$?
[ "$err" -ne 0 ] || fail "git apply changed symlink as regular file"
grep -q "wrong type" "$work/linktype.err" || fail "wrong error for linktype: $(cat "$work/linktype.err")"
[ -z "$(git_clean -C "$clone" status --porcelain)" ] || fail "clone dirty after linktype"
echo "follow_git_test: symlink edited as file refused ok"

clone="$(make_clone oldmode)"
base="$(git_clean -C "$clone" rev-parse HEAD)"
printf 'diff --git a/keep.txt b/keep.txt\nold mode 100755\nnew mode 100644\n' > "$work/oldmode.patch"
step_apply "$clone" "$work/oldmode.patch" 2> "$work/oldmode.err"
step_diff "$clone" "$base" "$work/oldmode.out"
! cmp -s "$work/oldmode.patch" "$work/oldmode.out" || fail "wrong old mode came out the same"
echo "follow_git_test: wrong old mode caught by step 8 ok"

edit_hidden() {
  mkdir -p sub .claude
  printf 'evil rules\n' > AGENTS.md
  printf 'evil sub rules\n' > sub/AGENTS.md
  printf 'evil claude\n' > CLAUDE.md
  printf 'secret\n' > .claude/new.txt
  git_clean add --sparse AGENTS.md sub/AGENTS.md CLAUDE.md .claude/new.txt
}
make_patch_from_work hidden_src "$work/hidden.patch" edit_hidden
clone="$(make_clone hidden)"
base="$(git_clean -C "$clone" rev-parse HEAD)"
step_apply "$clone" "$work/hidden.patch"
step_diff "$clone" "$base" "$work/hidden.out"
cmp -s "$work/hidden.patch" "$work/hidden.out" || fail "hidden patch did not round-trip"
[ -f "$clone/AGENTS.md" ] && [ -f "$clone/sub/AGENTS.md" ] && [ -f "$clone/CLAUDE.md" ] && [ -f "$clone/.claude/new.txt" ] \
  || fail "expected hidden files to appear without patch_check"

edit_hidden_del() {
  git_clean rm --sparse --cached -q AGENTS.md
}
make_patch_from_work hidden_del_src "$work/hidden_del.patch" edit_hidden_del
clone="$(make_clone hidden_del)"
base="$(git_clean -C "$clone" rev-parse HEAD)"
step_apply "$clone" "$work/hidden_del.patch"
step_diff "$clone" "$base" "$work/hidden_del.out"
cmp -s "$work/hidden_del.patch" "$work/hidden_del.out" || fail "deleted hidden patch did not round-trip"
echo "follow_git_test: hidden files (patch_check refuses them before step 7) ok"

mkdir -p "$work/filter_src" "$work/filter_hooks" "$work/filter_clone" "$work/filter_ctrl"
printf '#!/bin/sh\ntouch "%s/ran"\ncat\n' "$work" > "$work/evil_filter.sh"
printf '#!/bin/sh\ntouch "%s/ran_ctrl"\ncat\n' "$work" > "$work/ctrl_filter.sh"
chmod 755 "$work/evil_filter.sh" "$work/ctrl_filter.sh"
git_make init -q --initial-branch=main "$work/filter_src"
printf '*.txt filter=evil\n' > "$work/filter_src/.gitattributes"
printf 'one\n' > "$work/filter_src/file.txt"
git_make -C "$work/filter_src" add -A
git_make -C "$work/filter_src" commit -q -m base
fbase="$(git_make -C "$work/filter_src" rev-parse HEAD)"
git_clean clone -q --mirror "$work/filter_src" "$work/filter_mirror"
clone_mirror "$work/filter_mirror" "$work/filter_hooks" "$work/filter_clone" "$fbase"
clone_mirror "$work/filter_mirror" "$work/filter_hooks" "$work/filter_ctrl" "$fbase"
git_clean -C "$work/filter_clone" config filter.evil.clean "$work/evil_filter.sh"
git_clean -C "$work/filter_clone" config filter.evil.smudge "$work/evil_filter.sh"
git_clean -C "$work/filter_ctrl" config filter.evil.clean "$work/ctrl_filter.sh"
git_clean -C "$work/filter_ctrl" config filter.evil.smudge "$work/ctrl_filter.sh"
printf 'two\n' > "$work/filter_src/file.txt"
git_clean -C "$work/filter_src" add file.txt
step_diff "$work/filter_src" "$fbase" "$work/filter.patch"
step_apply "$work/filter_clone" "$work/filter.patch"
step_diff "$work/filter_clone" "$fbase" "$work/filter.out"
cmp -s "$work/filter.patch" "$work/filter.out" || fail "filter patch did not round-trip"
[ ! -e "$work/ran" ] || fail "filter program ran"
(cd "$work/filter_ctrl" && git_clean "${apply_arr[@]:1}" "$work/filter.patch")
[ -e "$work/ran_ctrl" ] || fail "filter control did not run the filter program"
echo "follow_git_test: filter program never ran ok"

mkdir -p "$work/conf_hooks" "$work/conf_clone"
git_make init -q --initial-branch=main "$work/conf_gate"
printf 'rules\n' > "$work/conf_gate/rules.txt"
git_make -C "$work/conf_gate" add -A
git_make -C "$work/conf_gate" commit -q -m gate
git_clean clone -q --mirror "$work/conf_gate" "$work/conf_gate_mirror"
git_make init -q --initial-branch=main "$work/conf_src"
git_make -c protocol.file.allow=always -C "$work/conf_src" submodule --quiet add "$work/conf_gate" gate
git_make -C "$work/conf_src" commit -q -m base
cbase="$(git_make -C "$work/conf_src" rev-parse HEAD)"
git_clean clone -q --mirror "$work/conf_src" "$work/conf_mirror"
clone_mirror "$work/conf_mirror" "$work/conf_hooks" "$work/conf_clone" "$cbase"
(cd "$work/conf_clone" && git_clean "${unremote_arr[@]}")
(cd "$work/conf_clone" && git_clean "${gate_arr[@]:0:3}" "submodule.gate.url=$work/conf_gate_mirror" "${gate_arr[@]:3}")
[ -f "$work/conf_clone/gate/rules.txt" ] || fail "the gate step brought no files"
config="$(git_clean -C "$work/conf_clone" config --list)"
[ -z "$(git_clean -C "$work/conf_clone" remote)" ] || fail "the clone has a remote"
if grep -Eiq '^(remote|credential|include|includeif|url|http)\.' <<< "$config"; then fail "config of the clone: $config"; fi
[ "$(grep -i '^core\.hookspath=' <<< "$config")" = "core.hookspath=$work/conf_hooks" ] || fail "hook path: $config"
inner="$(git_clean -C "$work/conf_clone/gate" config --list)"
if grep -Eiq '^(credential|include|includeif|url|http)\.|^core\.hookspath=|\.pushurl=' <<< "$inner"; then fail "config of gate: $inner"; fi
[ "$(grep -E '^remote\..*\.url=' <<< "$inner")" = "remote.origin.url=$work/conf_gate_mirror" ] || fail "remotes of gate: $inner"
[ -z "$(find "$work/conf_clone/.git/hooks" "$work/conf_clone/.git/modules/gate/hooks" -type f ! -name '*.sample' 2> /dev/null)" ] \
  || fail "the clone holds a hook"
echo "follow_git_test: no remote, credential helper or hook in the clone ok"

echo "follow_git_test: ok"
