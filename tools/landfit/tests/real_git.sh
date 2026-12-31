#!/usr/bin/env bash
# needs: //tools/landfit:landfit //tools/guard:guard
# reads: tools/landfit tools/testtime
set -euo pipefail

tool="$1" guard="$2"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$TMPDIR/repo.git"
zero40="0000000000000000000000000000000000000000"
qhex="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

fail() {
  echo "landfit real_git: $*" >&2
  exit 1
}

field() {
  local file="$1" key="$2"
  awk -v k="$key" '$1 == k { print substr($0, length(k) + 2); exit }' "$file"
}

commit() {
  local parent="$1" msg="$2"
  shift 2
  export GIT_INDEX_FILE="$TMPDIR/idx"
  rm -f "$GIT_INDEX_FILE"
  [ -z "$parent" ] || git --git-dir="$repo" read-tree "$parent"
  local row
  for row in "$@"; do
    if [ "${row#-}" != "$row" ]; then
      printf '0 %s\t%s\n' "$zero40" "${row#-}" | git --git-dir="$repo" update-index --index-info
      continue
    fi
    local path="${row%%=*}"
    local val="${row#*=}"
    local blob
    blob="$(printf '%b' "$val" | git --git-dir="$repo" hash-object -w --stdin)"
    git --git-dir="$repo" update-index --add --cacheinfo "100644,$blob,$path"
  done
  local tree
  tree="$(git --git-dir="$repo" write-tree)"
  git -c user.name=Ann -c user.email=ann@example.invalid --git-dir="$repo" commit-tree "$tree" ${parent:+-p "$parent"} -m "$msg"
  unset GIT_INDEX_FILE
}

write_order() {
  local out="$1" latest="$2" make="$3" landing="$4" undoes="$5"
  shift 5
  local count="$#"
  {
    printf 'landorder fit 1\n'
    printf 'repository %s\n' "$repo"
    printf 'latest %s\n' "$latest"
    printf 'make %s\n' "$make"
    printf 'landing %s\n' "$landing"
    printf 'time 1700000000\n'
    printf 'question %s\n' "$qhex"
    printf 'undoes %s\n' "$undoes"
    printf 'changes %s\n' "$count"
    local idx=1 c
    for c in "$@"; do
      printf 'change %s.1\n' "$idx"
      printf 'commit %s\n' "$c"
      printf 'author %s\n' "${order_author:-}"
      printf 'message 0\n\n'
      idx=$((idx + 1))
    done
    printf 'end\n'
  } > "$out"
}

check_ref_unchanged() {
  local expected="$1"
  local actual
  actual="$(git --git-dir="$repo" rev-parse refs/heads/latest)"
  [ "$actual" = "$expected" ] || fail "refs/heads/latest moved: $actual != $expected"
}

git init -q --bare --initial-branch=latest "$repo"

buck_base='load("@gate//rules:c.bzl", "c_library")\nc_library(name = "base", srcs = ["base.c"])\n'
buck_user='load("@gate//rules:c.bzl", "c_library")\nc_library(name = "user", srcs = ["user.c"], deps = ["//lib/base:base"])\n'
buck_top='load("@gate//rules:c.bzl", "c_library")\nc_library(name = "top", srcs = ["top.c"], deps = ["//lib/user:user"])\n'

base="$(commit "" "base" "a.txt=1\n2\n3\n" "madefiles.tsv=gen/\t//gen:all\n" "gen/out.c=base\n" "lib/base/BUCK=$buck_base" "lib/base/base.c=b0\n" "f0=0\n" "f1=0\n" "f2=0\n" "f3=0\n" "f4=0\n" "f5=0\n" "f6=0\n" "f7=0\n" "move.txt=mv\n" "del.txt=dl\n" "ren.txt=rn\n" "slot=file\n")"
latest="$(commit "$base" $'L1\n\nLanding: 10 1/1\nLanding-change: 1.1\nLanding-question: sha256:'"$qhex" "a.txt=L\n2\n3\n" "gen/out.c=latest\n")"
git --git-dir="$repo" update-ref refs/heads/latest "$latest"

c_fit="$(commit "$base" "fit change" "extra.txt=ok\n")"
c_clash_latest="$(commit "$base" "clash latest" "a.txt=X\n2\n3\n")"
c_missing="1111111111111111111111111111111111111111"

write_order "$TMPDIR/o_fit" "$latest" trees 11 0 "$c_fit"
"$tool" "$TMPDIR/o_fit" > "$TMPDIR/r_fit"
[ "$(field "$TMPDIR/r_fit" result)" = "fits" ] || fail "fits failed: $(cat "$TMPDIR/r_fit")"
[ "$(field "$TMPDIR/r_fit" protected)" = "not-known" ] || fail "default guard should be not-known"
check_ref_unchanged "$latest"

write_order "$TMPDIR/o_cl" "$latest" trees 11 0 "$c_clash_latest"
"$tool" "$TMPDIR/o_cl" > "$TMPDIR/r_cl"
[ "$(field "$TMPDIR/r_cl" result)" = "conflict-with-latest" ] || fail "conflict-with-latest failed"
grep -qx 'path a.txt' "$TMPDIR/r_cl" || fail "missing path a.txt"

write_order "$TMPDIR/o_nh" "$latest" trees 11 0 "$c_missing"
"$tool" "$TMPDIR/o_nh" > "$TMPDIR/r_nh"
[ "$(field "$TMPDIR/r_nh" result)" = "not-here" ] || fail "not-here failed"

printf 'bad order\n' > "$TMPDIR/o_bad"
"$tool" "$TMPDIR/o_bad" > "$TMPDIR/r_bad"
[ "$(field "$TMPDIR/r_bad" result)" = "refused" ] || fail "refused failed"

# twice_the_same_order_gives_the_same_ids
write_order "$TMPDIR/o_cm" "$latest" commits 11 0 "$c_fit"
"$tool" --commits "$TMPDIR/o_cm" > "$TMPDIR/r_cm1"
"$tool" --commits "$TMPDIR/o_cm" > "$TMPDIR/r_cm2"
cmp -s "$TMPDIR/r_cm1" "$TMPDIR/r_cm2" || fail "twice_the_same_order_gives_the_same_ids differed"
made_id="$(field "$TMPDIR/r_cm1" made)"
[ "$made_id" != "$zero40" ] || fail "no commit made"
git --git-dir="$repo" cat-file commit "$made_id" | grep -q 'fit change' || fail "commit message not read from commit"
git --git-dir="$repo" cat-file commit "$made_id" | grep -q 'Landing: 11 1/1' || fail "missing Landing trailer"

# layout yes
c_lock="$(commit "$base" "lock change" "lib/mod/x/catalog/x.lock=lock\n")"
write_order "$TMPDIR/o_lock" "$latest" trees 11 0 "$c_lock"
"$tool" "$TMPDIR/o_lock" > "$TMPDIR/r_lock"
[ "$(field "$TMPDIR/r_lock" layout)" = "yes" ] || fail "layout lock not detected"

# only_a_made_file_collides
c_made="$(commit "$base" "made change" "gen/out.c=theirs\n")"
write_order "$TMPDIR/o_made" "$latest" trees 11 0 "$c_made"
"$tool" "$TMPDIR/o_made" > "$TMPDIR/r_made"
[ "$(field "$TMPDIR/r_made" result)" = "make-again" ] || fail "make-again failed: $(cat "$TMPDIR/r_made")"
grep -qx 'target //gen:all' "$TMPDIR/r_made" || fail "missing target //gen:all"

mkdir -p "$TMPDIR/made/gen"
printf 'regenerated\n' > "$TMPDIR/made/gen/out.c"
"$tool" --made-dir "$TMPDIR/made" "$TMPDIR/o_made" > "$TMPDIR/r_made_ok"
[ "$(field "$TMPDIR/r_made_ok" result)" = "fits" ] || fail "made-dir did not fit: $(cat "$TMPDIR/r_made_ok")"
made_tree="$(field "$TMPDIR/r_made_ok" tree)"
[ "$(git --git-dir="$repo" cat-file -p "$made_tree:gen/out.c")" = "regenerated" ] || fail "made file content wrong"

c_made_real="$(commit "$base" "made plus real" "gen/out.c=theirs\n" "a.txt=X\n2\n3\n")"
write_order "$TMPDIR/o_mr" "$latest" trees 11 0 "$c_made_real"
"$tool" --made-dir "$TMPDIR/made" "$TMPDIR/o_mr" > "$TMPDIR/r_mr"
[ "$(field "$TMPDIR/r_mr" result)" = "conflict-with-latest" ] || fail "made+real must be real conflict"

# cut at 512 made files is real conflict, never make-again
export GIT_INDEX_FILE="$TMPDIR/idx_big"
rm -f "$GIT_INDEX_FILE"
git --git-dir="$repo" read-tree "$base"
for i in $(seq -w 1 513); do
  b_l="$(printf 'L%s\n' "$i" | git --git-dir="$repo" hash-object -w --stdin)"
  git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_l,gen/f$i"
done
t_bl="$(git --git-dir="$repo" write-tree)"
c_bl="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_bl" -p "$base" -m bigL)"
rm -f "$GIT_INDEX_FILE"
git --git-dir="$repo" read-tree "$base"
for i in $(seq -w 1 513); do
  b_r="$(printf 'R%s\n' "$i" | git --git-dir="$repo" hash-object -w --stdin)"
  git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_r,gen/f$i"
done
t_br="$(git --git-dir="$repo" write-tree)"
c_br="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_br" -p "$base" -m bigR)"
unset GIT_INDEX_FILE
write_order "$TMPDIR/o_big" "$c_bl" trees 11 0 "$c_br"
"$tool" "$TMPDIR/o_big" > "$TMPDIR/r_big"
[ "$(field "$TMPDIR/r_big" result)" = "conflict-with-latest" ] || fail "513 made files must be real conflict"
[ "$(field "$TMPDIR/r_big" found)" = "513" ] || fail "found must be 513"
[ "$(field "$TMPDIR/r_big" paths)" = "512" ] || fail "paths must be cut at 512"

# a_conflict_between_two_waiting_changes_names_the_right_one (stack of 8, all 28 pairs)
for i in 0 1 2 3 4 5 6 7; do
  for j in 0 1 2 3 4 5 6 7; do
    [ "$j" -gt "$i" ] || continue
    args=()
    for k in $(seq 0 "$j"); do
      if [ "$k" -eq "$j" ]; then
        ck="$(commit "$base" "c$k" "f$i=clash\n")"
      else
        ck="$(commit "$base" "c$k" "f$k=val$k\n")"
      fi
      args+=("$ck")
    done
    write_order "$TMPDIR/o_pair" "$latest" trees 20 0 "${args[@]}"
    "$tool" "$TMPDIR/o_pair" > "$TMPDIR/r_pair"
    [ "$(field "$TMPDIR/r_pair" result)" = "conflict-with-change" ] || fail "pair ($i,$j) wrong result: $(cat "$TMPDIR/r_pair")"
    want="$((i + 1)).1"
    [ "$(field "$TMPDIR/r_pair" with)" = "$want" ] || fail "pair ($i,$j) expected $want, got $(field "$TMPDIR/r_pair" with)"
  done
done

# moved, deleted, renamed file, and file becomes folder
c_move="$(commit "$base" "move" -move.txt "moved.txt=mv\n")"
c_del="$(commit "$base" "del" -del.txt)"
c_ren="$(commit "$base" "ren" -ren.txt "ren2.txt=rn\n")"
c_dir="$(commit "$base" "dir" -slot "slot/inside=dir\n")"
write_order "$TMPDIR/o_shape" "$latest" trees 12 0 "$c_move" "$c_del" "$c_ren" "$c_dir"
"$tool" "$TMPDIR/o_shape" > "$TMPDIR/r_shape"
[ "$(field "$TMPDIR/r_shape" result)" = "fits" ] || fail "moved/deleted/renamed/dir failed: $(cat "$TMPDIR/r_shape")"

c_slot_file="$(commit "$base" "slot file edit" "slot=changed\n")"
write_order "$TMPDIR/o_fd" "$latest" trees 12 0 "$c_dir" "$c_slot_file"
"$tool" "$TMPDIR/o_fd" > "$TMPDIR/r_fd"
[ "$(field "$TMPDIR/r_fd" result)" = "conflict-with-change" ] || fail "file-to-folder conflict failed"

# a_landing_is_taken_back & a_new_user_of_the_folder_counts_as_later_work
l1="$(commit "$base" $'L1\n\nLanding: 21 1/1\nLanding-change: 5.1\nLanding-question: sha256:'"$qhex" "lib/base/base.c=b1\n")"
l2="$(commit "$l1" $'L2\n\nLanding: 22 1/1\nLanding-change: 6.1\nLanding-question: sha256:'"$qhex" "extra2=ok\n")"
write_order "$TMPDIR/o_tb_clean" "$l2" taking-back 0 21
"$tool" --take-back 21 "$TMPDIR/o_tb_clean" > "$TMPDIR/r_tb_clean"
[ "$(field "$TMPDIR/r_tb_clean" result)" = "fits" ] || fail "clean undo failed"
[ "$(field "$TMPDIR/r_tb_clean" built-on)" = "nothing" ] || fail "clean undo built-on should be nothing"

l3_user="$(commit "$l2" $'L3\n\nLanding: 23 1/1\nLanding-change: 7.1\nLanding-question: sha256:'"$qhex" "lib/user/BUCK=$buck_user" "lib/user/user.c=u1\n")"
l4_top="$(commit "$l3_user" $'L4\n\nLanding: 24 1/1\nLanding-change: 8.1\nLanding-question: sha256:'"$qhex" "lib/top/BUCK=$buck_top" "lib/top/top.c=t1\n")"
write_order "$TMPDIR/o_tb_user" "$l4_top" taking-back 0 21
"$tool" --take-back 21 "$TMPDIR/o_tb_user" > "$TMPDIR/r_tb_user"
[ "$(field "$TMPDIR/r_tb_user" result)" = "fits" ] || fail "undo with user failed"
[ "$(field "$TMPDIR/r_tb_user" built-on)" = "folders-that-use-them" ] || fail "expected folders-that-use-them: $(cat "$TMPDIR/r_tb_user")"
[ "$(field "$TMPDIR/r_tb_user" built-on-landing)" = "24" ] || fail "expected built-on-landing 24"

l5_clash="$(commit "$l4_top" $'L5\n\nLanding: 25 1/1\nLanding-change: 9.1\nLanding-question: sha256:'"$qhex" "lib/base/base.c=b2\n")"
write_order "$TMPDIR/o_tb_clash" "$l5_clash" taking-back 0 21
"$tool" --take-back 21 "$TMPDIR/o_tb_clash" > "$TMPDIR/r_tb_clash"
[ "$(field "$TMPDIR/r_tb_clash" result)" = "conflict-with-latest" ] || fail "conflicting undo must fail"
grep -qx 'path lib/base/base.c' "$TMPDIR/r_tb_clash" || fail "missing undo conflict path"
[ "$(field "$TMPDIR/r_tb_clash" built-on)" = "same-folders" ] || fail "expected same-folders on conflict"

# blame preserves conflict paths and counts across shorter-stack probes
c_bc_base="$(commit "$base" "bc base" "short.c=b0\n" "long_conflict_name_alpha.c=a0\n" "long_conflict_name_beta.c=b0\n")"
c_bc_latest="$(commit "$c_bc_base" "bc latest" "short.c=L\n")"
c_bc_one="$(commit "$c_bc_base" "bc one" "short.c=L\n" "long_conflict_name_alpha.c=A1\n" "long_conflict_name_beta.c=B1\n")"
c_bc_two="$(commit "$c_bc_base" "bc two" "short.c=T\n" "long_conflict_name_alpha.c=A2\n" "long_conflict_name_beta.c=B2\n")"
write_order "$TMPDIR/o_bc" "$c_bc_latest" trees 30 0 "$c_bc_one" "$c_bc_two"
"$tool" "$TMPDIR/o_bc" > "$TMPDIR/r_bc"
[ "$(field "$TMPDIR/r_bc" result)" = "conflict-with-latest" ] || fail "bc wrong result: $(cat "$TMPDIR/r_bc")"
[ "$(field "$TMPDIR/r_bc" found)" = "3" ] || fail "bc found expected 3: $(cat "$TMPDIR/r_bc")"
[ "$(field "$TMPDIR/r_bc" paths)" = "3" ] || fail "bc paths expected 3: $(cat "$TMPDIR/r_bc")"
grep -qx 'path long_conflict_name_alpha.c' "$TMPDIR/r_bc" || fail "bc missing alpha path: $(cat "$TMPDIR/r_bc")"
grep -qx 'path long_conflict_name_beta.c' "$TMPDIR/r_bc" || fail "bc missing beta path: $(cat "$TMPDIR/r_bc")"
grep -qx 'path short.c' "$TMPDIR/r_bc" || fail "bc missing short path: $(cat "$TMPDIR/r_bc")"

# undo conflict preserves undone layout in both directions
ul_yes_1="$(commit "$base" $'UY1\n\nLanding: 31 1/1\nLanding-change: 1.1\nLanding-question: sha256:'"$qhex" "lib/mod/foo/catalog/foo.lock=u1\n")"
ul_yes_2="$(commit "$ul_yes_1" $'UY2\n\nLanding: 32 1/1\nLanding-change: 2.1\nLanding-question: sha256:'"$qhex" "lib/mod/foo/catalog/foo.lock=u2\n" "src/long_non_lock_file_name.c=x\n")"
write_order "$TMPDIR/o_ul_yes" "$ul_yes_2" taking-back 0 31
"$tool" --take-back 31 "$TMPDIR/o_ul_yes" > "$TMPDIR/r_ul_yes"
[ "$(field "$TMPDIR/r_ul_yes" result)" = "conflict-with-latest" ] || fail "ul_yes wrong result"
[ "$(field "$TMPDIR/r_ul_yes" layout)" = "yes" ] || fail "ul_yes expected layout yes: $(cat "$TMPDIR/r_ul_yes")"

ul_no_1="$(commit "$base" $'UN1\n\nLanding: 33 1/1\nLanding-change: 1.1\nLanding-question: sha256:'"$qhex" "src/alpha.c=u1\n")"
ul_no_2="$(commit "$ul_no_1" $'UN2\n\nLanding: 34 1/1\nLanding-change: 2.1\nLanding-question: sha256:'"$qhex" "src/alpha.c=u2\n" "lib/mod/foo/catalog/foo.lock=x\n")"
write_order "$TMPDIR/o_ul_no" "$ul_no_2" taking-back 0 33
"$tool" --take-back 33 "$TMPDIR/o_ul_no" > "$TMPDIR/r_ul_no"
[ "$(field "$TMPDIR/r_ul_no" result)" = "conflict-with-latest" ] || fail "ul_no wrong result"
[ "$(field "$TMPDIR/r_ul_no" layout)" = "no" ] || fail "ul_no expected layout no: $(cat "$TMPDIR/r_ul_no")"

# symlink in --made-dir writes refused record and exits 0
mkdir -p "$TMPDIR/made_sym/gen"
ln -s /etc/hosts "$TMPDIR/made_sym/gen/out.c"
"$tool" --made-dir "$TMPDIR/made_sym" "$TMPDIR/o_made" > "$TMPDIR/r_sym"
[ "$(field "$TMPDIR/r_sym" result)" = "refused" ] || fail "symlink made-dir expected refused: $(cat "$TMPDIR/r_sym")"
[ -n "$(field "$TMPDIR/r_sym" why)" ] || fail "symlink made-dir expected non-empty why"

# overlong real conflict path alongside made file is real conflict, never make-again or fits
long_seg="$(printf 'a%.0s' $(seq 1 200))"
long_dir="src/$(printf '%s/' $(for _ in $(seq 1 21); do echo "$long_seg"; done))x"
c_ol_base="$(commit "" "ol base" "madefiles.tsv=gen/\t//gen:all\n")"
c_ol_1="$(commit "$c_ol_base" "ol1" "gen/out.c=v1\n" "$long_dir=v1\n")"
c_ol_2="$(commit "$c_ol_base" "ol2" "gen/out.c=v2\n" "$long_dir=v2\n")"
write_order "$TMPDIR/o_ol" "$c_ol_base" trees 35 0 "$c_ol_1" "$c_ol_2"
"$tool" "$TMPDIR/o_ol" > "$TMPDIR/r_ol"
[ "$(field "$TMPDIR/r_ol" result)" = "conflict-with-change" ] || fail "overlong real conflict must not be make-again: $(cat "$TMPDIR/r_ol")"
[ "$(field "$TMPDIR/r_ol" found)" = "2" ] || fail "overlong real conflict expected found 2: $(cat "$TMPDIR/r_ol")"
[ "$(field "$TMPDIR/r_ol" paths)" = "1" ] || fail "overlong real conflict expected paths 1: $(cat "$TMPDIR/r_ol")"
"$tool" --made-dir "$TMPDIR/made" "$TMPDIR/o_ol" > "$TMPDIR/r_ol_dir"
[ "$(field "$TMPDIR/r_ol_dir" result)" = "conflict-with-change" ] || fail "overlong real conflict must not fit: $(cat "$TMPDIR/r_ol_dir")"

# missing landing before root reports non-empty why
write_order "$TMPDIR/o_tb_miss" "$l2" taking-back 0 999
"$tool" --take-back 999 "$TMPDIR/o_tb_miss" > "$TMPDIR/r_tb_miss"
[ "$(field "$TMPDIR/r_tb_miss" result)" = "refused" ] || fail "missing landing expected refused"
[ -n "$(field "$TMPDIR/r_tb_miss" why)" ] || fail "missing landing expected non-empty why"

# oversized order file (> 262144 bytes) exits 1
python3 -c 'import sys; open(sys.argv[1], "wb").write(b"bad" + b"x" * 270000)' "$TMPDIR/o_huge"
if "$tool" "$TMPDIR/o_huge" > "$TMPDIR/r_huge" 2> "$TMPDIR/e_huge"; then
  fail "oversized order file must exit non-zero"
fi

# symlinked parent directory in --made-dir with missing target refuses (not make-again)
mkdir -p "$TMPDIR/empty_target" "$TMPDIR/made_psym"
ln -s "$TMPDIR/empty_target" "$TMPDIR/made_psym/gen"
"$tool" --made-dir "$TMPDIR/made_psym" "$TMPDIR/o_made" > "$TMPDIR/r_psym"
[ "$(field "$TMPDIR/r_psym" result)" = "refused" ] || fail "parent symlink made-dir expected refused: $(cat "$TMPDIR/r_psym")"
[ "$(field "$TMPDIR/r_psym" why)" = "unsafe made file" ] || fail "parent symlink made-dir wrong why: $(cat "$TMPDIR/r_psym")"

# symlink madefiles.tsv in latest is refused (not make-again)
sym_blob="$(printf 'gen/\t//gen:all\n' | git --git-dir="$repo" hash-object -w --stdin)"
export GIT_INDEX_FILE="$TMPDIR/idx_msym"
rm -f "$GIT_INDEX_FILE"
git --git-dir="$repo" read-tree "$base"
git --git-dir="$repo" update-index --add --cacheinfo "120000,$sym_blob,madefiles.tsv"
t_msym="$(git --git-dir="$repo" write-tree)"
c_msym="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_msym" -p "$base" -m msym)"
unset GIT_INDEX_FILE
write_order "$TMPDIR/o_msym" "$c_msym" trees 40 0 "$c_made"
"$tool" "$TMPDIR/o_msym" > "$TMPDIR/r_msym"
[ "$(field "$TMPDIR/r_msym" result)" = "refused" ] || fail "symlink madefiles.tsv expected refused: $(cat "$TMPDIR/r_msym")"

# make taking-back writes a commit even without --commits
write_order "$TMPDIR/o_tb_commit" "$l2" taking-back 0 21
"$tool" "$TMPDIR/o_tb_commit" > "$TMPDIR/r_tb_commit"
[ "$(field "$TMPDIR/r_tb_commit" result)" = "fits" ] || fail "taking-back without flag failed: $(cat "$TMPDIR/r_tb_commit")"
tb_made="$(field "$TMPDIR/r_tb_commit" made)"
[ "$tb_made" != "$zero40" ] || fail "taking-back without flag should write commit"
git --git-dir="$repo" cat-file commit "$tb_made" | grep -qx 'Take back landing 21' || fail "wrong taking-back commit message"

# repository path > 1000 bytes is refused instead of truncated
python3 - "$TMPDIR" "$tool" "$latest" "$c_fit" "$qhex" <<'PY'
import os, subprocess, sys
tmp, tool, latest, c_fit, qhex = sys.argv[1:6]
cur = os.path.join(tmp, "rlen")
os.makedirs(cur, exist_ok=True)
while len(cur) + 1 + 200 < 996:
    cur = os.path.join(cur, "d" * 200)
rem = 1000 - len(cur) - 1 - len(".git")
valid_repo = os.path.join(cur, "p" * rem + ".git")
assert len(valid_repo) == 1000, len(valid_repo)
os.makedirs(valid_repo, exist_ok=True)
subprocess.check_call(["git", "init", "-q", "--bare", valid_repo])
subprocess.check_call(["git", "--git-dir=" + valid_repo, "fetch", "-q", os.path.join(tmp, "repo.git"), latest, c_fit])
long_repo = valid_repo + "_more"
assert len(long_repo) == 1005 and not os.path.exists(long_repo)
order_path = os.path.join(tmp, "o_long_repo")
with open(order_path, "w") as out:
    out.write(f"landorder fit 1\nrepository {long_repo}\nlatest {latest}\nmake trees\nlanding 41\ntime 1700000000\nquestion {qhex}\nundoes 0\nchanges 1\nchange 1.1\ncommit {c_fit}\nauthor \nmessage 0\n\nend\n")
res = subprocess.run([tool, order_path], capture_output=True, text=True, check=True)
if "result refused" not in res.stdout:
    raise SystemExit("expected refused for 1005-byte repo path, got:\n" + res.stdout)
PY

# take-back with 33 packages keeps uncollapsed built-on classification
export GIT_INDEX_FILE="$TMPDIR/idx_33"
rm -f "$GIT_INDEX_FILE"
git --git-dir="$repo" read-tree --empty
for i in $(seq -w 0 32); do
  b_buck="$(printf '%b' "$buck_base" | git --git-dir="$repo" hash-object -w --stdin)"
  b_file="$(printf 'v0\n' | git --git-dir="$repo" hash-object -w --stdin)"
  git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_buck,p$i/BUCK"
  git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_file,p$i/x.c"
done
t_33_base="$(git --git-dir="$repo" write-tree)"
c_33_base="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_33_base" -m base33)"
for i in $(seq -w 0 32); do
  b_file="$(printf 'v1\n' | git --git-dir="$repo" hash-object -w --stdin)"
  git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_file,p$i/x.c"
done
t_33_l10="$(git --git-dir="$repo" write-tree)"
c_33_l10="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_33_l10" -p "$c_33_base" -m $'L10\n\nLanding: 10 1/1\nLanding-change: 1.1\nLanding-question: sha256:'"$qhex")"
b_note="$(printf 'note\n' | git --git-dir="$repo" hash-object -w --stdin)"
git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_note,notes.txt"
t_33_note="$(git --git-dir="$repo" write-tree)"
c_33_note="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_33_note" -p "$c_33_l10" -m $'L11\n\nLanding: 11 1/1\nLanding-change: 2.1\nLanding-question: sha256:'"$qhex")"
git --git-dir="$repo" read-tree "$c_33_l10"
b_same="$(printf 'v2\n' | git --git-dir="$repo" hash-object -w --stdin)"
git --git-dir="$repo" update-index --add --cacheinfo "100644,$b_same,p00/x2.c"
t_33_same="$(git --git-dir="$repo" write-tree)"
c_33_same="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_33_same" -p "$c_33_l10" -m $'L11\n\nLanding: 11 1/1\nLanding-change: 2.1\nLanding-question: sha256:'"$qhex")"
unset GIT_INDEX_FILE

write_order "$TMPDIR/o_33_note" "$c_33_note" trees 0 10
"$tool" --take-back 10 "$TMPDIR/o_33_note" > "$TMPDIR/r_33_note"
[ "$(field "$TMPDIR/r_33_note" built-on)" = "nothing" ] || fail "33-pkg unrelated root expected nothing: $(cat "$TMPDIR/r_33_note")"

write_order "$TMPDIR/o_33_same" "$c_33_same" trees 0 10
"$tool" --take-back 10 "$TMPDIR/o_33_same" > "$TMPDIR/r_33_same"
[ "$(field "$TMPDIR/r_33_same" built-on)" = "same-folders" ] || fail "33-pkg same folder expected same-folders: $(cat "$TMPDIR/r_33_same")"

# 100 conflicting paths of 2618 bytes trim and report why
python3 - "$TMPDIR" "$repo" "$tool" "$qhex" <<'PY'
import os, subprocess, sys
tmp, repo, tool, qhex = sys.argv[1:5]
env = os.environ.copy()
idx = os.path.join(tmp, "idx_trim")
env["GIT_INDEX_FILE"] = idx
def git(*args, data=None):
    return subprocess.check_output(["git", "--git-dir=" + repo, *args], input=data, env=env).decode().strip()
def mk(parent, val, msg, long_files=True):
    if os.path.exists(idx):
        os.unlink(idx)
    blob = git("hash-object", "-w", "--stdin", data=val.encode())
    lines = []
    if long_files:
        for i in range(100):
            seg = "d" * 199
            path = "/".join([f"{i:03d}" + seg[3:]] + [seg] * 12) + f"/file_{i:03d}_zzzzzzzzz"
            assert len(path) == 2618, len(path)
            lines.append(f"100644 {blob}\t{path}\0")
    else:
        lines.append(f"100644 {blob}\tk\0")
    subprocess.run(["git", "--git-dir=" + repo, "update-index", "-z", "--index-info"],
                   input="".join(lines).encode(), env=env, check=True)
    tree = git("write-tree")
    args = ["-c", "user.name=A", "-c", "user.email=a@example.invalid", "commit-tree", tree, "-m", msg]
    if parent:
        args += ["-p", parent]
    return git(*args)
c0 = mk("", "base\n", "c0", long_files=False)
c1 = mk(c0, "left\n", "c1", long_files=True)
c2 = mk(c0, "right\n", "c2", long_files=True)
order = os.path.join(tmp, "o_trim")
with open(order, "w") as out:
    out.write(f"landorder fit 1\nrepository {repo}\nlatest {c0}\nmake trees\nlanding 50\ntime 1700000000\nquestion {qhex}\nundoes 0\nchanges 2\nchange 1.1\ncommit {c1}\nauthor \nmessage 0\n\nchange 2.1\ncommit {c2}\nauthor \nmessage 0\n\nend\n")
res = subprocess.run([tool, order], capture_output=True, text=True, check=True)
fields = {}
for line in res.stdout.splitlines():
    k, _, v = line.partition(" ")
    if k not in fields:
        fields[k] = v
if fields.get("found") != "100" or int(fields.get("paths", "999")) >= 100 or not fields.get("why"):
    raise SystemExit(f"trim check failed: found={fields.get('found')} paths={fields.get('paths')} why={fields.get('why')!r}")
PY

# more than 512 packages are ordinary: unrelated later work is nothing
export GIT_INDEX_FILE="$TMPDIR/idx_600"
rm -f "$GIT_INDEX_FILE"
b_buck="$(printf '%b' "$buck_base" | git --git-dir="$repo" hash-object -w --stdin)"
for i in $(seq -w 1 600); do printf '100644 %s\tpk%s/BUCK\n' "$b_buck" "$i"; done |
  git --git-dir="$repo" update-index --index-info
t_600="$(git --git-dir="$repo" write-tree)"
unset GIT_INDEX_FILE
c_600="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$t_600" -m base600)"
mark() { printf 'L%s\n\nLanding: %s %s\nLanding-change: %s.1\nLanding-question: sha256:%s' "$1" "$1" "$2" "$3" "$qhex"; }
l_600a="$(commit "$c_600" "$(mark 10 1/1 1)" "pk599/x.c=1\n")"
l_600b="$(commit "$l_600a" "$(mark 11 1/1 2)" "pk600/x.c=1\n")"
write_order "$TMPDIR/o_600" "$l_600b" trees 0 10
"$tool" --take-back 10 "$TMPDIR/o_600" > "$TMPDIR/r_600"
[ "$(field "$TMPDIR/r_600" built-on)" = "nothing" ] || fail "600 packages: expected nothing: $(cat "$TMPDIR/r_600")"
[ "$(field "$TMPDIR/r_600" folder)" = "pk599" ] || fail "600 packages: expected folder pk599"

# commits stand on each other, with the author, the time and the lines of the order
c_brk="$(commit "$base" $'Breaking title\n\nWords.\n\nLanding-breaks: lib/fmt/example' "brk.txt=1\n")"
order_author="Bea <bea@example.invalid>"
write_order "$TMPDIR/o_st" "$latest" commits 61 0 "$c_fit" "$c_brk"
order_author=""
"$tool" "$TMPDIR/o_st" > "$TMPDIR/r_st"
[ "$(field "$TMPDIR/r_st" result)" = "fits" ] || fail "stack of two commits: $(cat "$TMPDIR/r_st")"
mapfile -t made < <(awk '$1 == "made" { print $2 }' "$TMPDIR/r_st")
mapfile -t trees < <(awk '$1 == "tree" { print $2 }' "$TMPDIR/r_st")
[ "${#made[@]}" = 2 ] || fail "expected two commits"
show() { git --git-dir="$repo" show -s --format="$1" "$2"; }
[ "$(show '%P' "${made[0]}")" = "$latest" ] || fail "first commit must stand on latest"
[ "$(show '%P' "${made[1]}")" = "${made[0]}" ] || fail "second commit must stand on the first"
for i in 0 1; do
  [ "$(show '%T' "${made[$i]}")" = "${trees[$i]}" ] || fail "commit $i has another tree"
  [ "$(show '%an <%ae> %at %ct' "${made[$i]}")" = "Bea <bea@example.invalid> 1700000000 1700000000" ] ||
    fail "commit $i has another author or time: $(show '%an <%ae> %at %ct' "${made[$i]}")"
  show '%B' "${made[$i]}" | grep -qx "Landing: 61 $((i + 1))/2" || fail "commit $i has another place"
  show '%B' "${made[$i]}" | grep -qx "Landing-change: $((i + 1)).1" || fail "commit $i names another change"
done
[ "$(show '%B' "${made[1]}" | grep -cx 'Landing-breaks: lib/fmt/example')" = 1 ] || fail "lost the line of breaks"

# commits without a landing number are refused, and a refusal has no step
c_forged="$(commit "$base" "$(mark 77 1/1 1)" "forged.txt=1\n")"
write_order "$TMPDIR/o_l0" "$latest" commits 0 0 "$c_forged"
"$tool" "$TMPDIR/o_l0" > "$TMPDIR/r_l0"
[ "$(field "$TMPDIR/r_l0" why)" = "commits need a landing number and a question" ] || fail "landing 0: $(cat "$TMPDIR/r_l0")"
write_order "$TMPDIR/o_l5" "$latest" commits 5 0 "$c_fit" "$c_forged"
"$tool" "$TMPDIR/o_l5" > "$TMPDIR/r_l5"
[ "$(field "$TMPDIR/r_l5" result)" = "refused" ] || fail "a landing line of the author must be refused"
[ "$(field "$TMPDIR/r_l5" steps)" = "0" ] || fail "refused must have no step: $(cat "$TMPDIR/r_l5")"

# a landing of three changes is taken back whole
t_one="$(commit "$base" "$(mark 71 1/3 1)" "n1=1\n" "a.txt=N\n2\n3\n")"
t_two="$(commit "$t_one" "$(mark 71 2/3 2)" "n2=1\n")"
t_three="$(commit "$t_two" "$(mark 71 3/3 3)" -del.txt "n3=1\n")"
write_order "$TMPDIR/o_three" "$t_three" taking-back 0 71
"$tool" "$TMPDIR/o_three" > "$TMPDIR/r_three"
[ "$(field "$TMPDIR/r_three" tree)" = "$(git --git-dir="$repo" rev-parse "$base^{tree}")" ] ||
  fail "a landing of three was not taken back whole: $(cat "$TMPDIR/r_three")"

# the real guard is asked in its own form: the list of before counts, a new pin of a submodule is seen, its folders go away, deep ones too
deep="$(printf 'd/%.0s' $(seq 1 40))x"
rows='kept.tsv\tlines_open\nrules.txt\tsealed\ngate\tjudge\ntools/guard/files.tsv\tlines_shut\n'
pin() { # pin COMMIT DIGIT: the same files and a submodule at another commit
  export GIT_INDEX_FILE="$TMPDIR/idx_pin"
  rm -f "$GIT_INDEX_FILE"
  git --git-dir="$repo" read-tree "$1"
  git --git-dir="$repo" update-index --add --cacheinfo "160000,$(printf "$2%.0s" $(seq 1 40)),gate"
  git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$(git --git-dir="$repo" write-tree)" -p "$1" -m pin
  unset GIT_INDEX_FILE
}
says() { # says GUARD COMMIT: what the program at GUARD makes of the change
  write_order "$TMPDIR/o_says" "$guarded" trees 11 0 "$2"
  "$tool" --guard "$1" "$TMPDIR/o_says" > "$TMPDIR/r_says"
  [ "$(field "$TMPDIR/r_says" result)" = "fits" ] || fail "the change for the guard does not fit: $(cat "$TMPDIR/r_says")"
  field "$TMPDIR/r_says" protected
}
asks() { # asks NAME EXPECTED COMMIT
  local said
  said="$(says "$guard" "$3")"
  [ "$said" = "$2" ] || fail "the guard about $1: $said, expected $2"
}
guarded="$(pin "$(commit "$base" "guarded" "tools/guard/files.tsv=$rows" "kept.tsv=a\n" "rules.txt=one\r\n")" 1)"
plain="$(commit "$guarded" "plain" "a.txt=N\n2\n3\n" "$deep=1\n")"
asks "a plain change" nobody "$plain"

# a guard that answers and then goes on for more than 60 s: asked beside all that follows, looked at in the end
mkdir "$TMPDIR/late"
printf '#!/usr/bin/env bash\nprintf "answer\\tnobody\\t0 protected of 2 changed\\n"\n. "%s/../../testtime/until.sh"\nTESTTIME_HANG_TRIES=1400 testtime_hang\n' "$here" > "$TMPDIR/late/guard"
chmod 755 "$TMPDIR/late/guard"
write_order "$TMPDIR/late/order" "$guarded" trees 11 0 "$plain"
TMPDIR="$TMPDIR/late" "$tool" --guard "$TMPDIR/late/guard" "$TMPDIR/late/order" > "$TMPDIR/late/answer" &
late=$!
asks "a line more in a list that is open" owner "$(commit "$guarded" "more" "kept.tsv=a\nb\n")"
asks "a sealed file among others" owner "$(commit "$guarded" "sealed" "a.txt=N\n" "rules.txt=two\n")"
asks "a change that takes its own file from the list" owner "$(commit "$guarded" "own" "rules.txt=two\n" "tools/guard/files.tsv=kept.tsv\tlines_open\n")"
asks "a line more in the list itself" two-readers "$(commit "$guarded" "stricter" "tools/guard/files.tsv=${rows}more.txt\tsealed\n")"
asks "a new pin alone" judge-alone "$(pin "$guarded" 2)"
asks "a new pin beside a plain change" judge-alone "$(pin "$plain" 2)"
odd="$(printf 'x\ngate')"
asks "a line break in a name" not-known "$(commit "$guarded" "odd" "$odd=1\n")"
asks "a sealed file that looks as before through attributes" owner \
  "$(commit "$guarded" "attributes" "rules.txt=one\n" ".gitattributes=rules.txt text eol=crlf\n")"

long='one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\n'
guarded_long="$(commit "$guarded" "long" "rules.txt=$long")"
short="$guarded" guarded="$guarded_long"
asks "a sealed file that moved away" owner "$(commit "$guarded" "away" -rules.txt "other.txt=$long")"
asks "a sealed file that is gone, beside a plain change" owner "$(commit "$guarded" "gone" -rules.txt "a.txt=N\n2\n3\n")"
guarded="$short"

# the list is the one of latest and of the step before, not the one the change began with
short="$guarded"
guarded="$(commit "$short" "a row more" "tools/guard/files.tsv=${rows}a.txt\tsealed\n")"
asks "a change from before the row that protects it" owner "$plain"
asks "a change from before a row that is not about it" nobody "$(commit "$short" "old" "new.txt=1\n")"
guarded="$short"
write_order "$TMPDIR/o_two" "$guarded" trees 11 0 "$(commit "$guarded" "a row more" "tools/guard/files.tsv=${rows}a.txt\tsealed\n")" "$plain"
"$tool" --guard "$guard" "$TMPDIR/o_two" > "$TMPDIR/r_two"
[ "$(awk '$1 == "protected" { printf "%s ", $2 }' "$TMPDIR/r_two")" = "two-readers owner " ] || fail "two changes, the first protects: $(cat "$TMPDIR/r_two")"

# taking back is asked in its own direction: the line that went out of the open list comes in again
taken="$(commit "$guarded" $'T\n\nLanding: 41 1/1\nLanding-change: 1.1\nLanding-question: sha256:'"$qhex" "kept.tsv=")"
write_order "$TMPDIR/o_taken" "$taken" taking-back 0 41
"$tool" --take-back 41 --guard "$guard" "$TMPDIR/o_taken" > "$TMPDIR/r_taken"
[ "$(field "$TMPDIR/r_taken" protected)" = "owner" ] || fail "taking back a line of an open list: $(cat "$TMPDIR/r_taken")"

# a repository with a working folder may say that a submodule is not looked at
quiet="$(commit "$guarded" "quiet" ".gitmodules=[submodule \"gate\"]\n\tpath = gate\n\turl = ./gate\n\tignore = all\n")"
git --git-dir="$repo" update-ref refs/heads/quiet "$quiet"
git --git-dir="$repo" symbolic-ref HEAD refs/heads/quiet
git --git-dir="$repo" config core.bare false
asks "a new pin that .gitmodules hides" judge-alone "$(pin "$guarded" 2)"
asks "a new pin that .gitmodules hides, beside a plain change" judge-alone "$(pin "$plain" 2)"
git --git-dir="$repo" symbolic-ref HEAD refs/heads/latest
git --git-dir="$repo" config submodule.gate.ignore all
asks "a new pin that the settings hide, beside a plain change" judge-alone "$(pin "$plain" 2)"
git --git-dir="$repo" config --unset submodule.gate.ignore
git --git-dir="$repo" config core.bare true

# a link out of the change is taken away, not what it points to
mkdir "$TMPDIR/outside"
echo stays > "$TMPDIR/outside/file"
export GIT_INDEX_FILE="$TMPDIR/idx_link"
git --git-dir="$repo" read-tree "$guarded"
git --git-dir="$repo" update-index --add --cacheinfo "120000,$(printf %s "$TMPDIR/outside" | git --git-dir="$repo" hash-object -w --stdin),link"
linked="$(git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$(git --git-dir="$repo" write-tree)" -p "$guarded" -m link)"
unset GIT_INDEX_FILE
asks "a link to a folder outside" nobody "$linked"
[ "$(cat "$TMPDIR/outside/file")" = "stays" ] || fail "a file behind a link of the change is gone"

# whatever is not an answer of the guard is not known
fake() { # fake EXPECTED BODY: a program that is no guard
  printf '#!/bin/sh\n%s\n' "$2" > "$TMPDIR/fake"
  chmod 755 "$TMPDIR/fake"
  local said
  said="$(says "$TMPDIR/fake" "$plain")"
  [ "$said" = "$1" ] || fail "a guard that does '$2': $said, expected $1"
}
fake nobody 'printf "answer\\tnobody\\t0 protected of 2 changed\\n"'
fake nobody 'printf "answer\\tnobody\\t0 protected of %s changed\\n" "$(tr -cd "\\n" < "$4" | wc -c)"'
[ "$(says "$TMPDIR/fake" "$(commit "$guarded" "odd" "$odd=1\n")")" = "not-known" ] || fail "a guard was asked with a name it could misread"
[ "$(says "$TMPDIR/fake" "$(commit "$guarded" "nothing")")" = "not-known" ] || fail "a guard that says yes to a change without a path was believed"
fake not-known 'exit 0'
fake not-known 'echo protected nobody'
fake not-known 'printf "answer\\tnobody\\t0 protected of 2 changed\\n"; exit 2'
fake not-known 'printf "answer\\tnobody\\t0 protected of 2 changed\\n"; exit 11'
fake not-known 'printf "answer\\tnobody\\t0 protected of 2 changed\\n"; kill -9 $$'
fake not-known 'printf "answer\\tthe owner\\t1 protected of 2 changed\\n"'
fake not-known 'printf "answer\\tnobody\\t0 protected of 2 changed"'
fake not-known 'i=0; while [ $i -lt 9000 ]; do echo "nobody x"; i=$((i + 1)); done; printf "answer\\tnobody\\t0\\n"'
fake not-known 'head -c 65497 /dev/zero | tr "\\0" "\\n"; printf "answer\\tnobody\\t0 protected of 2 changed\\nthe owner\\tx\\ty\\n"'
fake nobody 'printf "answer\\tnobody\\t0 protected of 2 changed\\n"'
[ "$(says ../fake "$plain")" = "not-known" ] || fail "a guard with a name that does not begin at the root was asked"
[ "$(says /nonexistent/guard "$plain")" = "not-known" ] || fail "a guard that is not there"
no_rooms() { # no_rooms WHEN
  local left
  for left in "$TMPDIR"/landfit-*; do
    [ ! -e "$left" ] || fail "left behind $1: $left"
  done
}
no_rooms "after all answers"

# a run that was ended leaves its room, and the next one clears it
printf '#!/bin/sh\nkill -9 $PPID\n' > "$TMPDIR/ends"
chmod 755 "$TMPDIR/ends"
write_order "$TMPDIR/o_ends" "$guarded" trees 11 0 "$plain"
if "$tool" --guard "$TMPDIR/ends" "$TMPDIR/o_ends" > "$TMPDIR/r_ends" 2>&1; then fail "a run that was ended gave an answer"; fi
[ -n "$(ls -d "$TMPDIR"/landfit-room-*)" ] || fail "a run that was ended left nothing: the case proves nothing"
asks "a plain change after a run that was ended" nobody "$plain"
no_rooms "after a run that was ended"

# a room that is in use stays, and so does what only looks like one
mkdir "$TMPDIR/landfit-room-of-somebody"
ln -s "$TMPDIR/outside" "$TMPDIR/landfit-room-1-2-3-0"
fake nobody "TMPDIR='$TMPDIR' '$tool' --guard '$guard' '$TMPDIR/o_ends' > /dev/null; [ -e \"\$1/a.txt\" ] && printf 'answer\\tnobody\\t0 protected of 2 changed\\n'"
[ -d "$TMPDIR/landfit-room-of-somebody" ] || fail "a folder of somebody else is gone"
[ -L "$TMPDIR/landfit-room-1-2-3-0" ] && [ -e "$TMPDIR/outside/file" ] || fail "a link that looks like a room was followed"
rm "$TMPDIR/landfit-room-1-2-3-0"
rmdir "$TMPDIR/landfit-room-of-somebody"
no_rooms "after two runs at once"

# a room that was moved aside while the guard worked: what a link in its place points to stays
fake nobody "room=\"\$(dirname \"\$1\")\"; mv \"\$room\" '$TMPDIR/aside'; ln -s '$TMPDIR/outside' \"\$room\"; printf 'answer\\tnobody\\t0 protected of 2 changed\\n'"
[ "$(cat "$TMPDIR/outside/file")" = "stays" ] || fail "a link in the place of the room was followed"
[ -z "$(ls -A "$TMPDIR/aside")" ] || fail "the room that was moved aside is not empty"
rm "$TMPDIR"/landfit-room-*
rmdir "$TMPDIR/aside"

# what one change laid out is gone before the next one is asked about
write_order "$TMPDIR/o_next" "$guarded" trees 11 0 "$plain" "$(commit "$guarded" "next" "one.txt=1\n" "two.txt=2\n")"
fake nobody '[ "$(ls "$(dirname "$1")" | wc -l)" = 3 ] && printf "answer\\tnobody\\t0 protected of 2 changed\\n"'
"$tool" --guard "$TMPDIR/fake" "$TMPDIR/o_next" > "$TMPDIR/r_next"
[ "$(awk '$1 == "protected" { printf "%s ", $2 }' "$TMPDIR/r_next")" = "nobody nobody " ] || fail "two changes, the first one's folders stay: $(cat "$TMPDIR/r_next")"

# after that nothing is written behind the link, and the next change of the same run is not known
fake nobody "room=\"\$(dirname \"\$1\")\"; [ -L \"\$room\" ] || { mv \"\$room\" '$TMPDIR/aside'; ln -s '$TMPDIR/outside' \"\$room\"; }; printf 'answer\\tnobody\\t0 protected of 2 changed\\n'"
rm "$TMPDIR"/landfit-room-*
rmdir "$TMPDIR/aside"
"$tool" --guard "$TMPDIR/fake" "$TMPDIR/o_next" > "$TMPDIR/r_swap"
[ "$(awk '$1 == "protected" { printf "%s ", $2 }' "$TMPDIR/r_swap")" = "nobody not-known " ] || fail "two changes, the room was swapped: $(cat "$TMPDIR/r_swap")"
[ "$(ls -A "$TMPDIR/outside")" = "file" ] || fail "something was written behind the link"
rm "$TMPDIR"/landfit-room-*
rmdir "$TMPDIR/aside"
if "$tool" --made-dir "" "$TMPDIR/o_made" > "$TMPDIR/r_nodir" 2> "$TMPDIR/e_nodir"; then
  fail "an empty --made-dir must exit non-zero"
fi

# every target is named, however many and long; with all of them made again it fits
many="$TMPDIR/many"
mkdir "$many"
target() { printf '//gen/some/long/folder/name/that/is/ordinary%03d:all' "$1"; }
for i in $(seq 0 199); do printf 'gen/d%03d/\t%s\n' "$i" "$(target "$i")"; done > "$many/table"
many_commit() {
  local parent="$1" text="$2" blob tree i
  export GIT_INDEX_FILE="$TMPDIR/idx_many"
  rm -f "$GIT_INDEX_FILE"
  blob="$(git --git-dir="$repo" hash-object -w "$many/table")"
  printf '100644 %s\tmadefiles.tsv\n' "$blob" | git --git-dir="$repo" update-index --index-info
  blob="$(printf '%s\n' "$text" | git --git-dir="$repo" hash-object -w --stdin)"
  for i in $(seq 0 199); do printf '100644 %s\tgen/d%03d/out\n' "$blob" "$i"; done |
    git --git-dir="$repo" update-index --index-info
  tree="$(git --git-dir="$repo" write-tree)"
  unset GIT_INDEX_FILE
  git -c user.name=A -c user.email=a@example.invalid --git-dir="$repo" commit-tree "$tree" ${parent:+-p "$parent"} -m "$text"
}
m_base="$(many_commit "" base)"
m_latest="$(many_commit "$m_base" latest)"
m_change="$(many_commit "$m_base" change)"
write_order "$TMPDIR/o_many" "$m_latest" trees 11 0 "$m_change"
"$tool" "$TMPDIR/o_many" > "$TMPDIR/r_many"
[ "$(field "$TMPDIR/r_many" result)" = "make-again" ] || fail "200 targets: expected make-again: $(cat "$TMPDIR/r_many")"
[ "$(grep -c '^target ' "$TMPDIR/r_many")" = 200 ] || fail "200 targets: $(field "$TMPDIR/r_many" targets) named"
for i in $(seq 0 199); do
  if grep -qxF "target $(target "$i")" "$TMPDIR/r_many"; then
    folder="$(printf '%s/made/gen/d%03d' "$many" "$i")"
    mkdir -p "$folder"
    echo again > "$folder/out"
  fi
done
"$tool" --made-dir "$many/made" "$TMPDIR/o_many" > "$TMPDIR/r_many"
[ "$(field "$TMPDIR/r_many" result)" = "fits" ] || fail "200 targets made again: $(field "$TMPDIR/r_many" result)"

# a folder whose name cannot be written is answered with the nearest one above
tab="$(printf 'up/tab\tdir')"
c_tab="$(commit "$base" "tab" "up/BUCK=$buck_base" "$tab/BUCK=$buck_base")"
c_tabbed="$(commit "$c_tab" "tabbed" "$tab/x.c=1\n")"
write_order "$TMPDIR/o_tab" "$c_tab" trees 11 0 "$c_tabbed"
"$tool" "$TMPDIR/o_tab" > "$TMPDIR/r_tab" || fail "a tab in a folder name: no answer"
[ "$(field "$TMPDIR/r_tab" result)" = "fits" ] || fail "a tab in a folder name: $(cat "$TMPDIR/r_tab")"
[ "$(field "$TMPDIR/r_tab" folder)" = "up" ] || fail "a tab in a folder name: $(field "$TMPDIR/r_tab" folder)"

# an answer that cannot be written says so
if "$tool" "$TMPDIR/o_fit" > /dev/full 2> "$TMPDIR/e_full"; then fail "a full output must exit non-zero"; fi
grep -qx 'landfit: cannot write the answer' "$TMPDIR/e_full" || fail "a full output said: $(cat "$TMPDIR/e_full")"

wait "$late" || fail "a guard that is late: no answer"
[ "$(field "$TMPDIR/late/answer" result)" = "fits" ] || fail "a guard that is late: $(cat "$TMPDIR/late/answer")"
[ "$(field "$TMPDIR/late/answer" protected)" = "not-known" ] || fail "the answer of a guard that is late was taken"

check_ref_unchanged "$latest"
echo "landfit: real git checks green"
