#!/usr/bin/env bash
# needs: //tools/landaudit:landaudit
set -euo pipefail

tool="$1"
q_one="1111111111111111111111111111111111111111111111111111111111111111"
q_two="2222222222222222222222222222222222222222222222222222222222222222"
q_three="3333333333333333333333333333333333333333333333333333333333333333"
q_bad="9999999999999999999999999999999999999999999999999999999999999999"
day_jan31=1769903999
day_feb01=1769904000
day_feb02=1769990400

fail() {
  echo "landaudit real_git: $*" >&2
  exit 1
}

make_repo() {
  local repo="$1"
  git init -q --bare --initial-branch=latest "$repo"
}

make_commit() {
  local repo="$1" parent="$2" file="$3" content="$4" msg="$5" when="$6"
  local idx="$TMPDIR/idx_$$"
  rm -f "$idx"
  if [ -n "$parent" ]; then
    GIT_INDEX_FILE="$idx" git --git-dir="$repo" read-tree "$parent"
  fi
  local blob
  blob="$(printf '%s\n' "$content" | git --git-dir="$repo" hash-object -w --stdin)"
  GIT_INDEX_FILE="$idx" git --git-dir="$repo" update-index --add --cacheinfo "100644,$blob,$file"
  local tree
  tree="$(GIT_INDEX_FILE="$idx" git --git-dir="$repo" write-tree)"
  rm -f "$idx"
  local date_str="${when} +0000"
  if [ -n "$parent" ]; then
    GIT_AUTHOR_DATE="$date_str" GIT_COMMITTER_DATE="$date_str" \
      git -c user.name=Ann -c user.email=ann@example.invalid --git-dir="$repo" commit-tree "$tree" -p "$parent" -m "$msg"
  else
    GIT_AUTHOR_DATE="$date_str" GIT_COMMITTER_DATE="$date_str" \
      git -c user.name=Ann -c user.email=ann@example.invalid --git-dir="$repo" commit-tree "$tree" -m "$msg"
  fi
}

land_part_msg() {
  local title="$1" num="$2" place="$3" total="$4" qhex="$5"
  printf '%s\n\nLanding: %s %s/%s\nLanding-change: %s.1\nLanding-question: sha256:%s\n' \
    "$title" "$num" "$place" "$total" "$num" "$qhex"
}

land_msg() {
  local title="$1" num="$2" qhex="$3" back="$4"
  printf '%s\n\nLanding: %s 1/1\nLanding-change: %s.1\nLanding-question: sha256:%s\n' "$title" "$num" "$num" "$qhex"
  if [ "$back" != "0" ]; then
    printf 'Landing-takes-back: %s\n' "$back"
  fi
}

tree_of() {
  git --git-dir="$1" rev-parse "${2}^{tree}"
}

rec_line() {
  local num="$1" commit="$2" tree="$3" qhex="$4" offered="$5" landed="$6" good="$7" back="$8" kind="$9" read_at="${10}"
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$num" "$commit" "$tree" "$qhex" "$offered" "$landed" "$good" "$back" "$kind" "$read_at"
}

run_audit() {
  local out="$1" want_rc="$2"
  shift 2
  local rc=0
  "$tool" "$@" > "$out" 2> "$out.err" || rc=$?
  if [ "$rc" != "$want_rc" ]; then
    fail "expected exit $want_rc, got $rc; out=$(cat "$out") err=$(cat "$out.err")"
  fi
}

expect_single_finding() {
  local out="$1" want_kind="$2"
  local count
  count="$(awk -F'\t' '$1 == "finding" { c++ } END { print c + 0 }' "$out")"
  if [ "$count" != "1" ]; then
    fail "expected exactly 1 finding ($want_kind), got $count; out=$(cat "$out")"
  fi
  local got_kind
  got_kind="$(awk -F'\t' '$1 == "finding" { print $2; exit }' "$out")"
  if [ "$got_kind" != "$want_kind" ]; then
    fail "expected finding $want_kind, got $got_kind; out=$(cat "$out")"
  fi
}

# 1. Clean repo crossing UTC month change (2026-01-31T23:59:59Z -> 2026-02-01T00:00:00Z)
r_clean="$TMPDIR/r_clean.git"
make_repo "$r_clean"
base="$(make_commit "$r_clean" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_clean" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c2="$(make_commit "$r_clean" "$c1" "a.txt" "v2" "$(land_msg "L2" 2 "$q_two" 0)" "$day_feb01")"
git --git-dir="$r_clean" update-ref refs/heads/latest "$c2"
{
  rec_line 1 "$c1" "$(tree_of "$r_clean" "$c1")" "$q_one" "$((day_jan31 - 60))" "$day_jan31" "$((day_jan31 + 10))" 0 none -
  rec_line 2 "$c2" "$(tree_of "$r_clean" "$c2")" "$q_two" "$((day_feb01 - 30))" "$day_feb01" "$((day_feb01 + 20))" 0 none -
} > "$TMPDIR/clean.tsv"
run_audit "$TMPDIR/clean.out" 0 "$r_clean" latest "$base" "$TMPDIR/clean.tsv"
grep -qx 'day	2026-01-31	1	0' "$TMPDIR/clean.out" || fail "missing 2026-01-31 UTC day: $(cat "$TMPDIR/clean.out")"
grep -qx 'day	2026-02-01	1	0' "$TMPDIR/clean.out" || fail "missing 2026-02-01 UTC day: $(cat "$TMPDIR/clean.out")"
[ "$(tail -n 1 "$TMPDIR/clean.out")" = $'clean_days\t2' ] || fail "expected clean_days 2: $(cat "$TMPDIR/clean.out")"

# 2. commit_without_landing + a_day_with_one_commit_past_the_order_breaks_the_row
r_direct="$TMPDIR/r_direct.git"
make_repo "$r_direct"
base="$(make_commit "$r_direct" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_direct" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
cdirect="$(make_commit "$r_direct" "$c1" "a.txt" "bad" "direct push" "$day_feb01")"
c2="$(make_commit "$r_direct" "$cdirect" "a.txt" "v2" "$(land_msg "L2" 2 "$q_two" 0)" "$day_feb02")"
git --git-dir="$r_direct" update-ref refs/heads/latest "$c2"
{
  rec_line 1 "$c1" "$(tree_of "$r_direct" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 2 "$c2" "$(tree_of "$r_direct" "$c2")" "$q_two" - "$day_feb02" - 0 none -
} > "$TMPDIR/direct.tsv"
run_audit "$TMPDIR/direct.out" 1 "$r_direct" latest "$base" "$TMPDIR/direct.tsv"
expect_single_finding "$TMPDIR/direct.out" commit_without_landing
grep -qx 'day	2026-02-01	0	1' "$TMPDIR/direct.out" || fail "direct push day wrong: $(cat "$TMPDIR/direct.out")"
[ "$(tail -n 1 "$TMPDIR/direct.out")" = $'clean_days\t1' ] || fail "direct push did not break row: $(cat "$TMPDIR/direct.out")"

# 3. landing_without_commit (lost push)
r_lost="$TMPDIR/r_lost.git"
make_repo "$r_lost"
base="$(make_commit "$r_lost" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_lost" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c2_lost="$(make_commit "$r_lost" "$c1" "a.txt" "lost" "$(land_msg "L2" 2 "$q_two" 0)" "$day_feb01")"
c3="$(make_commit "$r_lost" "$c1" "a.txt" "v3" "$(land_msg "L3" 3 "$q_three" 0)" "$day_feb02")"
git --git-dir="$r_lost" update-ref refs/heads/latest "$c3"
{
  rec_line 1 "$c1" "$(tree_of "$r_lost" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 2 "$c2_lost" "$(tree_of "$r_lost" "$c2_lost")" "$q_two" - "$day_feb01" - 0 none -
  rec_line 3 "$c3" "$(tree_of "$r_lost" "$c3")" "$q_three" - "$day_feb02" - 0 none -
} > "$TMPDIR/lost.tsv"
run_audit "$TMPDIR/lost.out" 1 "$r_lost" latest "$base" "$TMPDIR/lost.tsv"
expect_single_finding "$TMPDIR/lost.out" landing_without_commit

# 4. wrong_tree
r_tree="$TMPDIR/r_tree.git"
make_repo "$r_tree"
base="$(make_commit "$r_tree" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_tree" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c2_other="$(make_commit "$r_tree" "$c1" "a.txt" "other" "$(land_msg "L2" 2 "$q_two" 0)" "$day_feb01")"
c2="$(make_commit "$r_tree" "$c1" "a.txt" "v2" "$(land_msg "L2" 2 "$q_two" 0)" "$day_feb01")"
git --git-dir="$r_tree" update-ref refs/heads/latest "$c2"
{
  rec_line 1 "$c1" "$(tree_of "$r_tree" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 2 "$c2" "$(tree_of "$r_tree" "$c2_other")" "$q_two" - "$day_feb01" - 0 none -
} > "$TMPDIR/tree.tsv"
run_audit "$TMPDIR/tree.out" 1 "$r_tree" latest "$base" "$TMPDIR/tree.tsv"
expect_single_finding "$TMPDIR/tree.out" wrong_tree

# 5. missing_number
r_miss="$TMPDIR/r_miss.git"
make_repo "$r_miss"
base="$(make_commit "$r_miss" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_miss" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c3="$(make_commit "$r_miss" "$c1" "a.txt" "v3" "$(land_msg "L3" 3 "$q_three" 0)" "$day_feb01")"
git --git-dir="$r_miss" update-ref refs/heads/latest "$c3"
{
  rec_line 1 "$c1" "$(tree_of "$r_miss" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 3 "$c3" "$(tree_of "$r_miss" "$c3")" "$q_three" - "$day_feb01" - 0 none -
} > "$TMPDIR/miss.tsv"
run_audit "$TMPDIR/miss.out" 1 "$r_miss" latest "$base" "$TMPDIR/miss.tsv"
expect_single_finding "$TMPDIR/miss.out" missing_number

# 6. duplicate_number
r_dup="$TMPDIR/r_dup.git"
make_repo "$r_dup"
base="$(make_commit "$r_dup" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_dup" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c1_dup="$(make_commit "$r_dup" "$c1" "a.txt" "v1b" "$(land_msg "L1b" 1 "$q_one" 0)" "$day_feb01")"
git --git-dir="$r_dup" update-ref refs/heads/latest "$c1_dup"
{
  rec_line 1 "$c1" "$(tree_of "$r_dup" "$c1")" "$q_one" - "$day_jan31" - 0 none -
} > "$TMPDIR/dup.tsv"
run_audit "$TMPDIR/dup.out" 1 "$r_dup" latest "$base" "$TMPDIR/dup.tsv"
expect_single_finding "$TMPDIR/dup.out" duplicate_number

# 7. unknown_proof
r_proof="$TMPDIR/r_proof.git"
make_repo "$r_proof"
base="$(make_commit "$r_proof" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_proof" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_bad" 0)" "$day_jan31")"
git --git-dir="$r_proof" update-ref refs/heads/latest "$c1"
{
  rec_line 1 "$c1" "$(tree_of "$r_proof" "$c1")" "$q_one" - "$day_jan31" - 0 none -
} > "$TMPDIR/proof.tsv"
run_audit "$TMPDIR/proof.out" 1 "$r_proof" latest "$base" "$TMPDIR/proof.tsv"
expect_single_finding "$TMPDIR/proof.out" unknown_proof

# 8. order_differs
r_ord="$TMPDIR/r_ord.git"
make_repo "$r_ord"
base="$(make_commit "$r_ord" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_ord" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c2="$(make_commit "$r_ord" "$c1" "a.txt" "v2" "$(land_msg "L2" 2 "$q_two" 0)" "$day_feb01")"
c3="$(make_commit "$r_ord" "$c2" "a.txt" "v3" "$(land_msg "L3" 3 "$q_three" 0)" "$day_feb02")"
git --git-dir="$r_ord" update-ref refs/heads/latest "$c3"
{
  rec_line 1 "$c1" "$(tree_of "$r_ord" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 3 "$c3" "$(tree_of "$r_ord" "$c3")" "$q_three" - "$day_feb02" - 0 none -
  rec_line 2 "$c2" "$(tree_of "$r_ord" "$c2")" "$q_two" - "$day_feb01" - 0 none -
} > "$TMPDIR/ord.tsv"
run_audit "$TMPDIR/ord.out" 1 "$r_ord" latest "$base" "$TMPDIR/ord.tsv"
expect_single_finding "$TMPDIR/ord.out" order_differs

# 9. unread_undo (an_undoing_that_nobody_read_is_named_after_a_day)
r_undo="$TMPDIR/r_undo.git"
make_repo "$r_undo"
base="$(make_commit "$r_undo" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_undo" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c2="$(make_commit "$r_undo" "$c1" "a.txt" "base" "$(land_msg "Undo L1" 2 "$q_two" 1)" "$day_feb01")"
git --git-dir="$r_undo" update-ref refs/heads/latest "$c2"
{
  rec_line 1 "$c1" "$(tree_of "$r_undo" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 2 "$c2" "$(tree_of "$r_undo" "$c2")" "$q_two" - "$day_feb01" - 1 rule -
} > "$TMPDIR/undo.tsv"
run_audit "$TMPDIR/undo.out" 1 "$r_undo" latest "$base" "$TMPDIR/undo.tsv"
expect_single_finding "$TMPDIR/undo.out" unread_undo
grep -q "^finding	unread_undo	2026-02-01	2	$c2	no_read_after$" "$TMPDIR/undo.out" ||
  fail "unread undo names the wrong landing: $(cat "$TMPDIR/undo.out")"
run_audit "$TMPDIR/undo_at.out" 0 --now "$((day_feb01 + 86400))" "$r_undo" latest "$base" "$TMPDIR/undo.tsv"
run_audit "$TMPDIR/undo_over.out" 1 --now "$((day_feb01 + 86401))" "$r_undo" latest "$base" "$TMPDIR/undo.tsv"
expect_single_finding "$TMPDIR/undo_over.out" unread_undo
run_audit "$TMPDIR/now_bad.out" 2 --now 1x "$r_undo" latest "$base" "$TMPDIR/undo.tsv"
run_audit "$TMPDIR/now_list.out" 2 --now 1 --from-branch "$r_undo" latest "$base"
fresh="$(($(date +%s) - 60))"
c2_fresh="$(make_commit "$r_undo" "$c1" "a.txt" "base" "$(land_msg "Undo L1" 2 "$q_two" 1)" "$fresh")"
git --git-dir="$r_undo" update-ref refs/heads/latest "$c2_fresh"
{
  rec_line 1 "$c1" "$(tree_of "$r_undo" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 2 "$c2_fresh" "$(tree_of "$r_undo" "$c2_fresh")" "$q_two" - "$fresh" - 1 rule -
} > "$TMPDIR/undo_fresh.tsv"
run_audit "$TMPDIR/undo_fresh.out" 0 "$r_undo" latest "$base" "$TMPDIR/undo_fresh.tsv"

# 10. the_list_from_the_branch_equals_the_list_from_the_records (200 landings)
r_200="$TMPDIR/r_200.git"
make_repo "$r_200"
base="$(make_commit "$r_200" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
prev="$base"
: > "$TMPDIR/want200.tsv"
for i in $(seq 1 200); do
  when="$((day_feb01 + i * 600))"
  qhex="$(printf '%064x' "$i")"
  cur="$(make_commit "$r_200" "$prev" "a.txt" "val-$i" "$(land_msg "L$i" "$i" "$qhex" 0)" "$when")"
  rec_line "$i" "$cur" "$(tree_of "$r_200" "$cur")" "$qhex" - "$when" - 0 none - >> "$TMPDIR/want200.tsv"
  prev="$cur"
done
git --git-dir="$r_200" update-ref refs/heads/latest "$prev"
run_audit "$TMPDIR/got200.tsv" 0 --from-branch "$r_200" latest "$base"
cmp -s "$TMPDIR/want200.tsv" "$TMPDIR/got200.tsv" || fail "200-landing --from-branch output differed from records"

# 11. Old times ratio & R35
printf 'offered_to_landed\t60\noffered_to_good\t100\n' > "$TMPDIR/old.tsv"
clean_base="$(git --git-dir="$r_clean" rev-list --max-parents=0 refs/heads/latest)"
run_audit "$TMPDIR/cmp_ok.out" 0 "$r_clean" latest "$clean_base" "$TMPDIR/clean.tsv" "$TMPDIR/old.tsv"
grep -qx 'compare	offered_to_landed	30	60	60	60	0.50	met' "$TMPDIR/cmp_ok.out" || fail "compare landed wrong: $(cat "$TMPDIR/cmp_ok.out")"
grep -qx 'compare	offered_to_good	50	70	100	100	0.50	met' "$TMPDIR/cmp_ok.out" || fail "compare good wrong: $(cat "$TMPDIR/cmp_ok.out")"

# 12. duplicate_number in records
r_duprec="$TMPDIR/r_duprec.git"
make_repo "$r_duprec"
base="$(make_commit "$r_duprec" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1="$(make_commit "$r_duprec" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
git --git-dir="$r_duprec" update-ref refs/heads/latest "$c1"
{
  rec_line 1 "$c1" "$(tree_of "$r_duprec" "$c1")" "$q_one" - "$day_jan31" - 0 none -
  rec_line 1 "$c1" "$(tree_of "$r_duprec" "$c1")" "$q_one" - "$day_jan31" - 0 none -
} > "$TMPDIR/duprec.tsv"
run_audit "$TMPDIR/duprec.out" 1 "$r_duprec" latest "$base" "$TMPDIR/duprec.tsv"
expect_single_finding "$TMPDIR/duprec.out" duplicate_number

# 13. Clean landing at UINT32_MAX (4294967295)
r_maxnum="$TMPDIR/r_maxnum.git"
make_repo "$r_maxnum"
base="$(make_commit "$r_maxnum" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
cmax="$(make_commit "$r_maxnum" "$base" "a.txt" "vmax" "$(land_msg "Lmax" 4294967295 "$q_one" 0)" "$day_feb01")"
git --git-dir="$r_maxnum" update-ref refs/heads/latest "$cmax"
rec_line 4294967295 "$cmax" "$(tree_of "$r_maxnum" "$cmax")" "$q_one" - "$day_feb01" - 0 none - > "$TMPDIR/maxnum.tsv"
run_audit "$TMPDIR/maxnum.out" 0 "$r_maxnum" latest "$base" "$TMPDIR/maxnum.tsv"
grep -qx 'day	2026-02-01	1	0' "$TMPDIR/maxnum.out" || fail "UINT32_MAX day wrong: $(cat "$TMPDIR/maxnum.out")"

# 14. Missing middle commit (1/3 and 3/3)
r_mid="$TMPDIR/r_mid.git"
make_repo "$r_mid"
base="$(make_commit "$r_mid" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
cm1="$(make_commit "$r_mid" "$base" "a.txt" "p1" "$(land_part_msg "L5a" 5 1 3 "$q_one")" "$day_feb01")"
cm3="$(make_commit "$r_mid" "$cm1" "a.txt" "p3" "$(land_part_msg "L5c" 5 3 3 "$q_one")" "$day_feb01")"
git --git-dir="$r_mid" update-ref refs/heads/latest "$cm3"
rec_line 5 "$cm3" "$(tree_of "$r_mid" "$cm3")" "$q_one" - "$day_feb01" - 0 none - > "$TMPDIR/mid.tsv"
run_audit "$TMPDIR/mid.out" 1 "$r_mid" latest "$base" "$TMPDIR/mid.tsv"
expect_single_finding "$TMPDIR/mid.out" commit_without_landing
run_audit "$TMPDIR/mid_fb.out" 0 --from-branch "$r_mid" latest "$base"
[ ! -s "$TMPDIR/mid_fb.out" ] || fail "incomplete 1/3+3/3 emitted by --from-branch: $(cat "$TMPDIR/mid_fb.out")"

# 15. Out-of-order multi-commit (2/2 then 1/2 with bad proof)
r_ooo="$TMPDIR/r_ooo.git"
make_repo "$r_ooo"
base="$(make_commit "$r_ooo" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
co2="$(make_commit "$r_ooo" "$base" "a.txt" "p2" "$(land_part_msg "L5b" 5 2 2 "$q_one")" "$day_jan31")"
co1="$(make_commit "$r_ooo" "$co2" "a.txt" "p1" "$(land_part_msg "L5a" 5 1 2 "$q_bad")" "$day_jan31")"
git --git-dir="$r_ooo" update-ref refs/heads/latest "$co1"
rec_line 5 "$co2" "$(tree_of "$r_ooo" "$co2")" "$q_one" - "$day_jan31" - 0 none - > "$TMPDIR/ooo.tsv"
run_audit "$TMPDIR/ooo.out" 1 "$r_ooo" latest "$base" "$TMPDIR/ooo.tsv"
expect_single_finding "$TMPDIR/ooo.out" unknown_proof

# 16. --from-branch with gap larger than LANDAUDIT_FINDINGS_MOST
r_gap="$TMPDIR/r_gap.git"
make_repo "$r_gap"
base="$(make_commit "$r_gap" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
cg1="$(make_commit "$r_gap" "$base" "a.txt" "g1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
cg2="$(make_commit "$r_gap" "$cg1" "a.txt" "g2" "$(land_msg "L5000" 5000 "$q_two" 0)" "$day_feb01")"
git --git-dir="$r_gap" update-ref refs/heads/latest "$cg2"
run_audit "$TMPDIR/gap_fb.out" 0 --from-branch "$r_gap" latest "$base"
[ "$(wc -l < "$TMPDIR/gap_fb.out")" -eq 2 ] || fail "expected 2 lines from --from-branch gap: $(cat "$TMPDIR/gap_fb.out")"

# 17. Out-of-range record timestamps fail with exit 2
rec_line 1 "$cg1" "$(tree_of "$r_gap" "$cg1")" "$q_one" - 253402300800 - 0 none - > "$TMPDIR/y10000.tsv"
run_audit "$TMPDIR/y10000.out" 2 "$r_gap" latest "$base" "$TMPDIR/y10000.tsv"
rec_line 1 "$cg1" "$(tree_of "$r_gap" "$cg1")" "$q_one" - 18446744073709551615 - 0 none - > "$TMPDIR/u64max.tsv"
run_audit "$TMPDIR/u64max.out" 2 "$r_gap" latest "$base" "$TMPDIR/u64max.tsv"

# 18. Commit count limit: 4096 passes, 4097 fails with exit 2
r_clim="$TMPDIR/r_clim.git"
make_repo "$r_clim"
{
  printf 'commit refs/heads/latest\nmark :1\ncommitter Ann <ann@example.invalid> %s +0000\ndata 4\nbase\n' "$((day_jan31 - 100))"
  for i in $(seq 1 4097); do
    mark="$((i + 1))"
    prev_mark="$i"
    msg="$(land_msg "L$i" "$i" "$q_one" 0)"
    printf 'commit refs/heads/latest\nmark :%s\ncommitter Ann <ann@example.invalid> %s +0000\ndata %s\n%s\nfrom :%s\n' \
      "$mark" "$day_feb01" "${#msg}" "$msg" "$prev_mark"
  done
} | git --git-dir="$r_clim" fast-import --quiet
base_clim="$(git --git-dir="$r_clim" rev-list --max-parents=0 refs/heads/latest)"
tip_4096="$(git --git-dir="$r_clim" rev-parse refs/heads/latest~1)"
git --git-dir="$r_clim" update-ref refs/heads/at4096 "$tip_4096"
run_audit "$TMPDIR/clim_ok.out" 0 --from-branch "$r_clim" at4096 "$base_clim"
[ "$(wc -l < "$TMPDIR/clim_ok.out")" -eq 4096 ] || fail "expected 4096 lines from at4096"
run_audit "$TMPDIR/clim_over.out" 2 --from-branch "$r_clim" latest "$base_clim"

# 19. The landed commit is lost and another one with the same block and tree stands there
r_other="$TMPDIR/r_other.git"
make_repo "$r_other"
base="$(make_commit "$r_other" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
c1_landed="$(make_commit "$r_other" "$base" "a.txt" "v1" "$(land_msg "L1" 1 "$q_one" 0)" "$day_jan31")"
c1_by_hand="$(make_commit "$r_other" "$base" "a.txt" "v1" "$(land_msg "By hand" 1 "$q_one" 0)" "$day_feb01")"
git --git-dir="$r_other" update-ref refs/heads/latest "$c1_by_hand"
rec_line 1 "$c1_landed" "$(tree_of "$r_other" "$c1_landed")" "$q_one" - "$day_jan31" - 0 none - > "$TMPDIR/other.tsv"
run_audit "$TMPDIR/other.out" 1 "$r_other" latest "$base" "$TMPDIR/other.tsv"
expect_single_finding "$TMPDIR/other.out" landing_without_commit
grep -q "	1	$c1_landed	branch_has:$c1_by_hand$" "$TMPDIR/other.out" || fail "other commit wrong: $(cat "$TMPDIR/other.out")"
[ "$(tail -n 1 "$TMPDIR/other.out")" = $'clean_days\t0' ] || fail "other commit did not break row"

# 20. Four landings: records of the whole log, an order that jumps, an old commit pushed past the order
r_four="$TMPDIR/r_four.git"
make_repo "$r_four"
base="$(make_commit "$r_four" "" "a.txt" "base" "base" "$((day_jan31 - 100))")"
prev="$base"
four=("$base")
for i in 1 2 3 4; do
  prev="$(make_commit "$r_four" "$prev" "a.txt" "v$i" "$(land_msg "L$i" "$i" "$q_one" 0)" "$((day_feb01 + i * 86400))")"
  four+=("$prev")
done
git --git-dir="$r_four" update-ref refs/heads/latest "$prev"
four_records() {
  local num
  for num in "$@"; do
    rec_line "$num" "${four[$num]}" "$(tree_of "$r_four" "${four[$num]}")" "$q_one" - "$((day_feb01 + num * 86400))" - 0 none -
  done
}
four_records 1 2 3 4 > "$TMPDIR/four.tsv"
run_audit "$TMPDIR/four.out" 0 "$r_four" latest "$base" "$TMPDIR/four.tsv"
run_audit "$TMPDIR/four_from.out" 0 "$r_four" latest "${four[2]}" "$TMPDIR/four.tsv"
[ "$(cat "$TMPDIR/four_from.out")" = $'day\t2026-02-04\t1\t0\nday\t2026-02-05\t1\t0\nclean_days\t2' ] ||
  fail "records before the start were counted: $(cat "$TMPDIR/four_from.out")"
{
  four_records 1 2 3 4
  rec_line 5 "00000000000000000000000000000000000000ff" "$(tree_of "$r_four" "$prev")" "$q_one" - "$((day_feb01 + 5 * 86400))" - 0 none -
} > "$TMPDIR/four_gone.tsv"
run_audit "$TMPDIR/four_gone.out" 1 "$r_four" latest "${four[2]}" "$TMPDIR/four_gone.tsv"
expect_single_finding "$TMPDIR/four_gone.out" landing_without_commit
four_records 1 3 4 2 > "$TMPDIR/four_order.tsv"
run_audit "$TMPDIR/four_order.out" 1 "$r_four" latest "$base" "$TMPDIR/four_order.tsv"
[ "$(awk -F'\t' '$1 == "finding" { print $2, $4 }' "$TMPDIR/four_order.out")" = $'order_differs 3\norder_differs 4' ] ||
  fail "order 1 3 4 2 wrong: $(cat "$TMPDIR/four_order.out")"
run_audit "$TMPDIR/four_order_from.out" 1 "$r_four" latest "${four[2]}" "$TMPDIR/four_order.tsv"
[ "$(awk -F'\t' '$1 == "finding" { print $2, $4 }' "$TMPDIR/four_order_from.out")" = $'order_differs 3\norder_differs 4' ] ||
  fail "order 1 3 4 2 from landing 2 wrong: $(cat "$TMPDIR/four_order_from.out")"
again="$(make_commit "$r_four" "$prev" "a.txt" "again" "$(land_msg "Again" 2 "$q_one" 0)" "$((day_feb01 + 5 * 86400))")"
git --git-dir="$r_four" update-ref refs/heads/again "$again"
{
  four_records 1 2 3 4
  rec_line 2 "$again" "$(tree_of "$r_four" "$again")" "$q_one" - "$((day_feb01 + 5 * 86400))" - 0 none -
} > "$TMPDIR/again.tsv"
run_audit "$TMPDIR/again.out" 1 "$r_four" again "$base" "$TMPDIR/again.tsv"
[ "$(awk -F'\t' '$1 == "finding" { print $2, $4 }' "$TMPDIR/again.out")" = $'duplicate_number 2\nduplicate_number 2' ] ||
  fail "number 2 given again wrong: $(cat "$TMPDIR/again.out")"
run_audit "$TMPDIR/again_from.out" 1 "$r_four" again "$prev" "$TMPDIR/again.tsv"
[ "$(cat "$TMPDIR/again_from.out")" = "finding	duplicate_number	2026-02-06	2	$again	duplicate_record
day	2026-02-06	1	1
clean_days	0" ] || fail "number 2 given again after the start wrong: $(cat "$TMPDIR/again_from.out")"
run_audit "$TMPDIR/again_past.out" 0 "$r_four" again "$again" "$TMPDIR/again.tsv"
late="$(make_commit "$r_four" "$prev" "a.txt" "late" "dated before the landings" "$day_jan31")"
git --git-dir="$r_four" update-ref refs/heads/latest "$late"
run_audit "$TMPDIR/late.out" 1 "$r_four" latest "$base" "$TMPDIR/four.tsv"
expect_single_finding "$TMPDIR/late.out" commit_without_landing
grep -qx 'day	2026-02-05	1	1' "$TMPDIR/late.out" || fail "old commit on the wrong day: $(cat "$TMPDIR/late.out")"
[ "$(tail -n 1 "$TMPDIR/late.out")" = $'clean_days\t0' ] || fail "old commit did not break row: $(cat "$TMPDIR/late.out")"

echo "landaudit: real git checks green"
