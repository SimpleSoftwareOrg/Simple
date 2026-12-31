#!/usr/bin/env bash
# Tests of tools/graphask/graphask-compare (shell + jq + sort + comm).
# tests/fixtures holds what Buck2 printed for the tree in FILES (README, "graphask-compare").
# Without GRAPHASK_BIN=/path/to/graphask a small stand-in with fixed answers stands in for graphask.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
SCRIPT="$HERE/../graphask-compare"
FIXTURES="$HERE/fixtures"
PASSED=0
FAILED=0
WORK=""

cleanup() {
  if [ -n "$WORK" ] && [ -d "$WORK" ]; then
    rm -rf -- "$WORK"
  fi
}

fail() {
  echo "FAIL: $current_case: $*" >&2
  exit 1
}

new_place() {
  cleanup
  WORK="$(mktemp -d "${TMPDIR:-/tmp}/graphask-cmp-test.XXXXXX")"
  REPO="$WORK/repo"
  mkdir -p "$REPO/lib/a" "$REPO/lib/b" "$REPO/lib/c"
  cat > "$REPO/lib/a/BUCK" <<'EOF'
load("@gate//rules:c.bzl", "c_library", "c_test")
c_library(name = "a", srcs = ["a.c"], headers = ["a.h"])
c_test(name = "a_test", srcs = ["a_test.c"], deps = [":a"])
EOF
  printf 'int alpha(void);\n' > "$REPO/lib/a/a.h"
  printf 'int alpha(void) { return 1; }\n' > "$REPO/lib/a/a.c"
  printf 'int beta(void) { return 0; }\n' > "$REPO/lib/a/a_test.c"
  cat > "$REPO/lib/b/BUCK" <<'EOF'
load("@gate//rules:c.bzl", "c_embed", "c_fuzz", "c_library")
c_library(name = "b", srcs = ["b.c"], deps = ["gate//third_party/mbedtls:mbedtls"], exported_deps = ["//lib/a:a"])
c_embed(name = "words", src = "words.txt", symbol = "words")
c_fuzz(name = "b_fuzz", srcs = ["b_fuzz.c"], deps = [":b", ":words"])
EOF
  printf 'int gamma(void) { return 2; }\n' > "$REPO/lib/b/b.c"
  printf 'int delta(void) { return 3; }\n' > "$REPO/lib/b/b_fuzz.c"
  printf 'ten\n' > "$REPO/lib/b/words.txt"
  cat > "$REPO/lib/c/BUCK" <<'EOF'
load("@gate//rules:c.bzl", "c_binary")
c_binary(name = "c", srcs = ["c.c"], deps = ["//lib/b:b"])
EOF
  printf 'int main(void) { return 0; }\n' > "$REPO/lib/c/c.c"

  if [ -n "${GRAPHASK_BIN:-}" ]; then
    BIN="$GRAPHASK_BIN"
  else
    BIN="$WORK/stand_in.sh"
    cat > "$BIN" <<'EOF'
#!/usr/bin/env bash
if [ ! -d "$1" ]; then
  echo "graphask: cannot open directory" >&2
  exit 2
fi
shift
case "$*" in
  targets)
    printf '//lib/a:a\tc_library\n//lib/a:a_test\tc_test\n//lib/b:b\tc_library\n//lib/b:b_fuzz\tc_fuzz\n//lib/b:words\tc_embed\n//lib/c:c\tc_binary\n' ;;
  deps)
    printf '//lib/a:a_test\t//lib/a:a\n//lib/b:b\t//lib/a:a\n//lib/b:b\tgate//third_party/mbedtls:mbedtls\n//lib/b:b_fuzz\t//lib/b:b\n//lib/b:b_fuzz\t//lib/b:words\n//lib/c:c\t//lib/b:b\n' ;;
  "users lib/a")
    printf '//lib/a:a\n//lib/a:a_test\n//lib/b:b\n//lib/b:b_fuzz\n//lib/c:c\n' ;;
  "users lib/b")
    printf '//lib/b:b\n//lib/b:b_fuzz\n//lib/b:words\n//lib/c:c\n' ;;
  "users lib/c")
    printf '//lib/c:c\n' ;;
  "tests lib/a lib/b lib/c")
    printf '//lib/a:a_test\n' ;;
  *)
    echo "unexpected query: $*" >&2
    exit 1 ;;
esac
EOF
    chmod 755 "$BIN"
  fi
  cp "$FIXTURES/uquery.json" "$WORK/graph.json"
  cp "$FIXTURES/users.json" "$WORK/users.json"
  cp "$FIXTURES/tests.json" "$WORK/tests.json"
}

run_cmp() {
  local target_repo="$REPO"
  if [ "${1:-}" = "--repo" ]; then target_repo="$2"; shift 2; fi
  cmp_rc=0
  "$SCRIPT" "$target_repo" --graphask "$BIN" "$@" > "$WORK/out" 2> "$WORK/err" || cmp_rc=$?
  cmp_out="$(cat "$WORK/out")"
  cmp_err="$(cat "$WORK/err")"
}

cmp_graph() {
  local file="$1"; shift
  run_cmp --targets "$file" --deps "$file" "$@"
}

jq_edit() {
  local src="$1" dst="$2" expr="$3"
  jq "$expr" "$src" > "$dst.tmp"
  mv "$dst.tmp" "$dst"
}

assert_diffs() {
  local want_count="$#"
  local want_rc=0
  [ "$want_count" -eq 0 ] || want_rc=1
  [ "$cmp_rc" = "$want_rc" ] || fail "rc=$cmp_rc want=$want_rc out='$cmp_out' err='$cmp_err'"
  local got_body=""
  if [ "$(wc -l < "$WORK/out")" -gt 1 ]; then
    got_body="$(sed '$d' "$WORK/out")"
  fi
  local want_body=""
  if [ "$want_count" -gt 0 ]; then
    want_body="$(printf '%s\n' "$@")"
  fi
  [ "$got_body" = "$want_body" ] || fail "diff mismatch:\nWANT:\n$want_body\nGOT:\n$got_body"
  local last
  last="$(tail -n 1 "$WORK/out")"
  [[ "$last" == *"differences=$want_count "* ]] || fail "bad summary: $last"
}

assert_refused() {
  local words="$1"
  [ "$cmp_rc" = 2 ] || fail "expected rc=2, got $cmp_rc (out='$cmp_out', err='$cmp_err')"
  [ -z "$cmp_out" ] || fail "expected empty stdout, got '$cmp_out'"
  [[ "$cmp_err" == *"$words"* ]] || fail "stderr '$cmp_err' missing '$words'"
}

test_what_buck2_printed_has_no_difference() {
  local graph
  for graph in uquery.json targets.json; do
    run_cmp --targets "$FIXTURES/$graph" --deps "$FIXTURES/$graph" \
      --users "$FIXTURES/users.json" --tests "$FIXTURES/tests.json"
    assert_diffs
    [ "$cmp_out" = "SUMMARY questions=6 differences=0 users=checked tests=checked" ] || fail "$graph: $cmp_out"
  done
}

test_a_forgotten_edge_is_found() {
  jq_edit "$WORK/graph.json" "$WORK/graph.json" '.["simple//lib/c:c"].deps += ["simple//lib/a:a"]'
  cmp_graph "$WORK/graph.json"
  assert_diffs "DIFF deps only-tool //lib/c:c //lib/a:a"
  jq_edit "$WORK/graph.json" "$WORK/graph.json" '.["simple//lib/c:c"].deps = ["simple//lib/a:a"]'
  cmp_graph "$WORK/graph.json"
  assert_diffs "DIFF deps only-graphask //lib/c:c //lib/b:b" "DIFF deps only-tool //lib/c:c //lib/a:a"
}

test_edges_of_a_fuzz_target_and_of_a_test() {
  jq_edit "$WORK/graph.json" "$WORK/graph.json" '
    .["simple//lib/b:b_fuzz__bin"].deps += ["simple//lib/a:a"] |
    .["simple//lib/a:a_test"].deps += ["root//ctest:perf"] |
    .["simple//lib/c:c"].deps += ["root//ctest:ctest"]
  '
  cmp_graph "$WORK/graph.json"
  assert_diffs \
    "DIFF deps only-tool //lib/a:a_test gate//ctest:perf" \
    "DIFF deps only-tool //lib/b:b_fuzz //lib/a:a" \
    "DIFF deps only-tool //lib/c:c gate//ctest:ctest"
}

test_unknown_types_stay_differences() {
  jq_edit "$WORK/graph.json" "$WORK/graph.json" '
    .["simple//lib/a:a"]["buck.type"] = "c_library" |
    .["simple//lib/c:made"] = {"buck.type": "genrule"}
  '
  cmp_graph "$WORK/graph.json"
  [ "$cmp_rc" = 1 ] || fail "rc=$cmp_rc"
  grep -qxF "DIFF targets kind //lib/a:a graphask=c_library tool=unknown:c_library" "$WORK/out" || fail "$cmp_out"
  grep -qxF "DIFF targets only-tool //lib/c:made unknown:genrule" "$WORK/out" || fail "$cmp_out"
}

test_kinds_and_missing_targets_are_differences() {
  jq_edit "$WORK/graph.json" "$WORK/graph.json" '
    .["simple//lib/c:c"]["buck.type"] = "cxx_library" |
    del(.["simple//lib/c:c_needed"]) |
    del(.["simple//lib/b:words__gen"]) |
    .["simple//lib/c:extra"] = {"buck.type": "cxx_test"}
  '
  cmp_graph "$WORK/graph.json"
  assert_diffs \
    "DIFF targets kind //lib/b:words graphask=c_embed tool=c_library" \
    "DIFF targets kind //lib/c:c graphask=c_binary tool=c_library" \
    "DIFF targets only-tool //lib/c:extra c_test"
  jq_edit "$FIXTURES/uquery.json" "$WORK/kept.json" 'with_entries(select(.key | startswith("simple//lib/c:") | not))'
  cmp_graph "$WORK/kept.json"
  assert_diffs \
    "DIFF targets only-graphask //lib/c:c c_binary" \
    "DIFF deps only-graphask //lib/c:c //lib/b:b"
}

test_a_wrapper_needs_its_owner() {
  local spec label kind
  for spec in \
    lonely_facts:c_facts \
    lonely_facts_san:c_san_facts \
    c_mutsrc:mutsrc \
    c__gen:c_embed_gen \
    c_coverage:cov_report \
    c_results:ctest_results \
    lonely_needed:needed_product \
    c_other:c_facts
  do
    label="${spec%:*}"
    kind="${spec#*:}"
    jq_edit "$WORK/graph.json" "$WORK/w.json" ".[\"simple//lib/c:$label\"] = {\"buck.type\": \"$kind\"}"
    cmp_graph "$WORK/w.json"
    assert_diffs "DIFF targets only-tool //lib/c:$label unknown:$kind"
  done
  for spec in c__bin:cxx_binary:c_binary c__facts_unit:cxx_library:c_library; do
    label="${spec%%:*}"
    local rest="${spec#*:}"
    local btype="${rest%:*}"
    kind="${rest#*:}"
    jq_edit "$WORK/graph.json" "$WORK/w.json" ".[\"simple//lib/c:$label\"] = {\"buck.type\": \"$btype\"}"
    cmp_graph "$WORK/w.json"
    assert_diffs "DIFF targets only-tool //lib/c:$label $kind"
  done
}

test_the_twin_of_a_test_belongs_to_the_test() {
  jq_edit "$WORK/graph.json" "$WORK/graph.json" '
    .["simple//lib/a:a_test__bin"] = {"buck.type": "cxx_binary", "deps": ["simple//lib/a:a", "root//ctest:ctest"]}
  '
  cmp_graph "$WORK/graph.json"
  assert_diffs
}

test_users_and_tests_differences() {
  jq_edit "$WORK/users.json" "$WORK/users.json" '
    .["simple//lib/c:"] += ["simple//lib/a:a_test_facts"] |
    .["simple//lib/b:"] -= ["simple//lib/b:words"] |
    .["simple//lib/a:"] = ([.["simple//lib/a:"][] | select(contains(":c") | not)] + ["simple//lib/z:z"])
  '
  printf '["simple//lib/c:c_test"]\n' > "$WORK/tests.json"
  cmp_graph "$WORK/graph.json" --users "$WORK/users.json" --tests "$WORK/tests.json"
  assert_diffs \
    "DIFF users package=lib/a only-graphask //lib/c:c" \
    "DIFF users package=lib/a only-tool //lib/z:z" \
    "DIFF users package=lib/c only-tool //lib/a:a_test" \
    "DIFF tests only-graphask //lib/a:a_test" \
    "DIFF tests only-tool //lib/c:c_test"
}

test_the_drawn_packages_are_enough() {
  local seen_file="$WORK/seen"
  : > "$seen_file"
  local seed
  for seed in $(seq 0 11); do
    run_cmp --draw --seed "$seed" --sample 2
    [ "$cmp_rc" = 0 ] || fail "seed $seed rc=$cmp_rc err=$cmp_err"
    local count
    count="$(wc -l < "$WORK/out")"
    [ "$count" = 2 ] || fail "seed $seed count=$count"
    local sorted
    sorted="$(sort "$WORK/out")"
    [ "$cmp_out" = "$sorted" ] || fail "seed $seed not sorted: $cmp_out"
    printf '%s\n' "$(tr '\n' ' ' < "$WORK/out")" >> "$seen_file"
    local keep_json
    keep_json="$(jq -R -s 'split("\n") | map(select(length > 0))' "$WORK/out")"
    jq --argjson keys "$keep_json" 'with_entries(select(.key as $k | $keys | index($k)))' "$WORK/users.json" > "$WORK/u_sub.json"
    cmp_graph "$WORK/graph.json" --users "$WORK/u_sub.json" --seed "$seed" --sample 2
    assert_diffs
    [[ "$cmp_out" == *"SUMMARY questions=4 "* ]] || fail "seed $seed summary: $cmp_out"
  done
  local distinct
  distinct="$(sort -u "$seen_file" | wc -l)"
  [ "$distinct" -gt 1 ] || fail "draw did not vary across seeds"
  run_cmp --draw
  [ "$cmp_out" = $'simple//lib/a:\nsimple//lib/b:\nsimple//lib/c:' ] || fail "default draw: $cmp_out"
}

test_users_of_other_packages_are_refused() {
  cmp_graph "$WORK/graph.json" --users "$WORK/users.json" --sample 2
  assert_refused "--draw"
  jq_edit "$WORK/users.json" "$WORK/u_miss.json" 'del(.["simple//lib/b:"])'
  cmp_graph "$WORK/graph.json" --users "$WORK/u_miss.json"
  assert_refused "'lib/b'"
  jq_edit "$WORK/users.json" "$WORK/u_err.json" '.["simple//lib/b:"] = {"$error": "Error evaluating expression"}'
  cmp_graph "$WORK/graph.json" --users "$WORK/u_err.json"
  assert_refused "Error evaluating expression"
}

test_duplicates_are_refused() {
  local row='{"buck.type": "cxx_library"}'
  printf '{"simple//lib/a:a": %s, "simple//lib/a:a": %s}\n' "$row" "$row" > "$WORK/d1.json"
  cmp_graph "$WORK/d1.json"
  assert_refused "duplicate"
  printf '{"simple//lib/a:a": %s, "//lib/a:a": %s}\n' "$row" "$row" > "$WORK/d2.json"
  cmp_graph "$WORK/d2.json"
  assert_refused "duplicate"
  jq '. + [.[0]]' "$FIXTURES/targets.json" > "$WORK/d3.json"
  cmp_graph "$WORK/d3.json"
  assert_refused "duplicate"
  jq_edit "$WORK/users.json" "$WORK/u_dup.json" '.["//lib/a"] = []'
  cmp_graph "$WORK/graph.json" --users "$WORK/u_dup.json"
  assert_refused "duplicate"
}

test_bad_input_is_refused() {
  local bad_inputs=(
    ""
    "{broken"
    $' \n\t '
    $'\xef\xbb\xbf{"simple//lib/a:a": {"buck.type": "cxx_library"}}'
    "3"
    '{"simple//lib/a:a": {}}'
    '{"lib/a": {"buck.type": "cxx_library"}}'
    '[{"name": "a", "buck.type": "cxx_library"}]'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "deps": "simple//lib/b:b"}}'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "deps": null}}'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "deps": false}}'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "exported_deps": null}}'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "exported_deps": false}}'
    '{"simple//lib/a:a\tb": {"buck.type": "cxx_library"}}'
    '{"simple//lib/a:a\nb": {"buck.type": "cxx_library"}}'
    '{"simple//lib/a:a\rb": {"buck.type": "cxx_library"}}'
    '{"simple//lib/a:a\u0000b": {"buck.type": "cxx_library"}}'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "deps": ["simple//lib/b:b\tc"]}}'
    '{"simple//lib/a:a": {"buck.type": "cxx_library", "deps": ["simple//lib/b:b\nc"]}}'
  )
  local bad
  for bad in "${bad_inputs[@]}"; do
    printf '%s' "$bad" > "$WORK/bad.json"
    cmp_graph "$WORK/bad.json"
    assert_refused "bad.json: "
  done
  printf '{"simple//lib/a:a": {"buck.type": "cxx_library", "extra": "\377"}}\n' > "$WORK/bad_utf8.json"
  cmp_graph "$WORK/bad_utf8.json"
  assert_refused "invalid UTF-8"
  run_cmp --targets /no/such/file --deps /no/such/file
  assert_refused "/no/such/file"
  run_cmp --targets x
  assert_refused "--deps"
  run_cmp --draw --sample -1
  assert_refused "--sample"
  run_cmp --repo "$WORK/gone" --draw
  assert_refused "graphask targets failed"
}

test_missing_root_package_is_refused() {
  local root_bin="$WORK/root_stand_in.sh"
  cat > "$root_bin" <<'EOF'
#!/usr/bin/env bash
shift
case "$*" in
  targets) printf '//:top\tc_library\n' ;;
  deps) : ;;
  "users ") printf '//:top\n' ;;
  *) echo "unexpected query: $*" >&2; exit 1 ;;
esac
EOF
  chmod 755 "$root_bin"
  printf '{"simple//:top": {"buck.type": "cxx_library"}}\n' > "$WORK/root_graph.json"
  printf '{}\n' > "$WORK/root_users_empty.json"
  local saved_bin="$BIN"
  BIN="$root_bin"
  cmp_graph "$WORK/root_graph.json" --users "$WORK/root_users_empty.json"
  assert_refused "1 differ, first ''"
  printf '{"simple//:": ["simple//:top"]}\n' > "$WORK/root_users_ok.json"
  cmp_graph "$WORK/root_graph.json" --users "$WORK/root_users_ok.json"
  assert_diffs
  [ "$cmp_out" = "SUMMARY questions=3 differences=0 users=checked tests=skipped" ] || fail "$cmp_out"
  BIN="$saved_bin"
}

test_extra_faults() {
  printf '{"simple//lib/a:a":{"buck.type":"cxx_library","buck.type":"cxx_test"}}\n' > "$WORK/e1.json"
  cmp_graph "$WORK/e1.json"
  assert_refused "duplicate"
  printf '{}{}\n' > "$WORK/e2.json"
  cmp_graph "$WORK/e2.json"
  assert_refused "extra JSON value"
  printf '{"simple//lib/a:a":{"buck.type":"cxx_library","deps":["  simple//lib/b:b"]}}\n' > "$WORK/e3.json"
  cmp_graph "$WORK/e3.json"
  assert_refused "not a target label"
  printf '[]\n' > "$WORK/e4.json"
  cmp_graph "$WORK/e4.json"
  [ "$cmp_rc" = 1 ] || fail "empty array expected rc=1, got $cmp_rc"
  run_cmp --draw --seed abc
  assert_refused "--seed"
}

trap cleanup EXIT
CASES=(
  test_what_buck2_printed_has_no_difference
  test_a_forgotten_edge_is_found
  test_edges_of_a_fuzz_target_and_of_a_test
  test_unknown_types_stay_differences
  test_kinds_and_missing_targets_are_differences
  test_a_wrapper_needs_its_owner
  test_the_twin_of_a_test_belongs_to_the_test
  test_users_and_tests_differences
  test_the_drawn_packages_are_enough
  test_users_of_other_packages_are_refused
  test_duplicates_are_refused
  test_bad_input_is_refused
  test_missing_root_package_is_refused
  test_extra_faults
)

for current_case in "${CASES[@]}"; do
  new_place
  if ( "$current_case" ); then
    echo "ok $current_case"
    PASSED=$((PASSED + 1))
  else
    FAILED=$((FAILED + 1))
  fi
done
echo "test_graphask_compare: $PASSED passed, $FAILED failed"
[ "$FAILED" -eq 0 ]
