#!/usr/bin/env bash
# Tests of tools/realgit/run.sh and limit over scratch git repositories with a stand-in build.
# Usage: test_realgit.sh /path/to/limit
# Cases avoid waiting on real time: blocking helpers wait on FIFOs and are ended by exit or signal,
# and limit values are checked directly or with a stand-in wrapper.
set -euo pipefail

if [ "$#" -ne 1 ]; then
  echo "usage: test_realgit.sh LIMIT_BIN" >&2
  exit 2
fi
LIMIT_BIN="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
[ -f "$LIMIT_BIN" ] && [ -x "$LIMIT_BIN" ] || { echo "test_realgit: not executable: $LIMIT_BIN" >&2; exit 2; }

RUN="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/run.sh"
GIT_BIN="$(command -v git)"
BASH_BIN="$(command -v bash)"
SETSID_BIN="$(command -v setsid)"
ORIG_PATH="$PATH"
GREEN=$'#!/usr/bin/env bash\ntrue\n'
PASSED=0
FAILED=0
TEST_WORK=""

cleanup_work() {
  if [ -n "$TEST_WORK" ] && [ -d "$TEST_WORK" ]; then
    rm -rf -- "$TEST_WORK"
  fi
}

fail() {
  echo "FAIL: $current_case: $*" >&2
  exit 1
}

new_place() {
  cleanup_work
  TEST_WORK="$(mktemp -d "${TMPDIR:-/tmp}/test-realgit.XXXXXX")"
  tree="$TEST_WORK/tree"
  scratch="$TEST_WORK/scratch"
  marks="$TEST_WORK/marks"
  mkdir -p "$tree" "$scratch" "$marks"
  git_in init -q
  build="$TEST_WORK/build.sh"
  printf 'echo "$@" >> %q/built\nexit 1\n' "$marks" > "$build"
  chmod 755 "$build"
}

git_in() {
  env -u GIT_DIR -u GIT_WORK_TREE -u GIT_INDEX_FILE -u GIT_OBJECT_DIRECTORY \
    GIT_CONFIG_GLOBAL=/dev/null "$GIT_BIN" -C "$tree" "$@"
}

put() {
  local name="$1" text="${2-$GREEN}" known="${3:-1}"
  local path="$tree/$name"
  mkdir -p "$(dirname "$path")"
  printf '%s' "$text" > "$path"
  if [ "$known" = 1 ]; then
    git_in add -- "$name"
  fi
}

run_all() {
  local folder="$tree" base="" use_limit="$LIMIT_BIN"
  local extra_env=()
  while [ "$#" -gt 0 ]; do
    case "$1" in
      --cwd) folder="$2"; shift 2 ;;
      --base) base="$2"; shift 2 ;;
      --no-limit) use_limit=""; shift ;;
      --env) extra_env+=("$2"); shift 2 ;;
      *) fail "bad run_all option: $1"; return 1 ;;
    esac
  done
  local run_tmp="$TEST_WORK/run_tmp"
  mkdir -p "$run_tmp"
  local run_env=("PATH=$ORIG_PATH" "RUNNER_TEMP=$scratch" "TMPDIR=$run_tmp" "REALGIT_BUILD=$build")
  if [ -n "$use_limit" ]; then
    run_env+=("REALGIT_LIMIT=$use_limit")
  fi
  run_env+=("${extra_env[@]}")
  local args=("$BASH_BIN" "$RUN")
  [ -z "$base" ] || args+=("$base")
  run_rc=0
  (cd "$folder" && env -i "${run_env[@]}" "${args[@]}") > "$TEST_WORK/raw" 2>&1 || run_rc=$?
  if [ -n "$(ls -A "$scratch")" ]; then
    fail "scratch not empty: $(ls -A "$scratch")"
    return 1
  fi
  sed -E 's/ \([0-9]+\.[0-9]{3} s\)//g' "$TEST_WORK/raw" > "$TEST_WORK/said"
  run_said="$(cat "$TEST_WORK/said")"
  run_last="$(tail -n 1 "$TEST_WORK/said")"
}

assert_run() {
  local want_rc="$1"
  shift
  local want_lines=()
  while [ "$#" -gt 0 ] && [ "$1" != "--" ]; do
    want_lines+=("$1")
    shift
  done
  [ "${1:-}" != "--" ] || shift
  run_all "$@"
  [ "$run_rc" = "$want_rc" ] || fail "exit $run_rc != $want_rc: $run_said"
  local want_body=""
  if [ "${#want_lines[@]}" -gt 0 ]; then
    want_body="$(printf '%s\n' "${want_lines[@]}")"
  fi
  local got_body=""
  if [ "$(wc -l < "$TEST_WORK/said")" -gt 1 ]; then
    got_body="$(sed '$d' "$TEST_WORK/said")"
  fi
  [ "$got_body" = "$want_body" ] || fail "body mismatch:\nWANT:\n$want_body\nGOT:\n$got_body"
}

assert_pids_dead() {
  local want_count="$1"
  local pids=()
  mapfile -t pids < "$marks/pids"
  [ "${#pids[@]}" = "$want_count" ] || fail "expected $want_count pids, got ${#pids[@]}"
  local pid
  for pid in "${pids[@]}"; do
    if kill -0 "$pid" 2> /dev/null; then
      fail "process $pid is still alive"
    fi
  done
}

write_sleepers() {
  local tail_cmd="$1"
  mkfifo "$marks/hold" "$marks/r1" "$marks/r2" "$marks/r3"
  cat <<EOF
cat < '$marks/hold' > /dev/null &
pid_one=\$!
echo "\$pid_one" >> '$marks/pids'
echo ok > '$marks/r1' &
$SETSID_BIN cat < '$marks/hold' > /dev/null &
pid_two=\$!
echo "\$pid_two" >> '$marks/pids'
echo ok > '$marks/r2' &
(env -i $SETSID_BIN cat < '$marks/hold' > /dev/null & echo "\$!" >> '$marks/pids'; echo ok > '$marks/r3' &)
read -r _ < '$marks/r1'
read -r _ < '$marks/r2'
read -r _ < '$marks/r3'
$tail_cmd
EOF
}

test_a_new_test_is_found_without_a_new_line() {
  put "one/tests/real_git.sh"
  put "tests/real_git.sh"
  local name
  for name in one/real_git.sh one/tests/deep/real_git.sh one/tests/real_git.sh.old one/mytests/real_git.sh; do
    put "$name" $'exit 1\n'
  done
  put "two/tests/real_git.sh" "$GREEN" 0
  assert_run 0 "realgit: green one/tests/real_git.sh" "realgit: green tests/real_git.sh"
  [[ "$run_last" == *"realgit: 2 tests, 0 red, git version "* ]] || fail "bad summary: $run_last"
  git_in add -- two/tests/real_git.sh
  assert_run 0 "realgit: green one/tests/real_git.sh" "realgit: green tests/real_git.sh" "realgit: green two/tests/real_git.sh"
  [[ "$run_last" == *"realgit: 3 tests, 0 red, git version "* ]] || fail "bad summary: $run_last"
  [ ! -e "$marks/built" ] || fail "build should not have run"
}

test_without_a_test_the_step_is_red() {
  put "one/tests/other.sh"
  run_all
  [ "$run_rc" = 1 ] || fail "exit $run_rc != 1"
  [ "$run_said" = "realgit: red: git knows no tests/real_git.sh here" ] || fail "got: $run_said"
}

test_without_git_the_step_is_red() {
  put "one/tests/real_git.sh"
  local empty="$TEST_WORK/empty"
  mkdir -p "$empty"
  run_all --env "PATH=$empty"
  [ "$run_rc" = 1 ] || fail "exit $run_rc != 1"
  [ "$run_said" = "realgit: red: there is no git in the search path" ] || fail "got: $run_said"
}

test_a_git_that_is_too_old_is_red() {
  put "one/tests/real_git.sh"
  local tools="$TEST_WORK/tools"
  mkdir -p "$tools"
  local spec version code
  for spec in 1.99.0:1 2.9.5:1 2.44.9:1 2.45.0:0 2.100.1:0 3.0.0:0; do
    version="${spec%:*}"
    code="${spec#*:}"
    printf '#!/bin/sh\n[ "$1" != version ] || { echo "git version %s"; exit 0; }\nexec %q "$@"\n' "$version" "$GIT_BIN" > "$tools/git"
    chmod 755 "$tools/git"
    run_all --env "PATH=$tools:$ORIG_PATH"
    [ "$run_rc" = "$code" ] || fail "version $version: exit $run_rc != $code: $run_said"
    if [ "$code" = 1 ]; then
      [ "$run_last" = "realgit: red: git version $version is older than 2.45" ] || fail "version $version: $run_last"
    fi
  done
}

test_a_red_test_makes_the_step_red() {
  put "one/tests/real_git.sh" $'echo first\necho second >&2\nexit 3\n'
  assert_run 1 "realgit: red one/tests/real_git.sh: ended with 3" "  | first" "  | second"
  [[ "$run_last" == *"realgit: 1 tests, 1 red, "* ]] || fail "bad summary: $run_last"
}

test_the_second_test_runs_when_the_first_is_red() {
  put "one/tests/real_git.sh" $'exit 1\n'
  put "two/tests/real_git.sh"
  assert_run 1 "realgit: red one/tests/real_git.sh: ended with 1" "realgit: green two/tests/real_git.sh"
  [[ "$run_last" == *"realgit: 2 tests, 1 red, "* ]] || fail "bad summary: $run_last"
}

test_a_test_that_says_skipped_is_red() {
  put "one/tests/real_git.sh" $'echo \'OK (Skipped=1)\'\n'
  put "two/tests/real_git.sh" $'echo no_skipped_file is here\n'
  assert_run 1 "realgit: red one/tests/real_git.sh: it says that something was skipped" "  | OK (Skipped=1)" "realgit: green two/tests/real_git.sh"
}

test_a_test_gets_a_clean_environment() {
  local body
  body="set -e
env | cut -d= -f1 | sort | grep -vE '^(PWD|SHLVL|_|OLDPWD)$' | tr '\n' ' ' > '$marks/names'
[ -z \"\$(ls -A \"\$HOME\")\" ]
[ -z \"\$(ls -A \"\$TMPDIR\")\" ]
[ \"\$HOME\" != \"\$TMPDIR\" ]
pwd > '$marks/pwd'
"
  put "one/tests/real_git.sh" "$body"
  assert_run 0 "realgit: green one/tests/real_git.sh" -- \
    --env GIT_DIR=/nowhere --env GIT_AUTHOR_NAME=x --env GITHUB_TOKEN=invented --env GITHUB_ENV=/nowhere
  local got_names
  got_names="$(cat "$marks/names")"
  [ "$got_names" = "GIT_CONFIG_GLOBAL GIT_CONFIG_NOSYSTEM GIT_TERMINAL_PROMPT HOME LC_ALL PATH TMPDIR " ] || fail "env names: '$got_names'"
  local real_scratch got_pwd
  real_scratch="$(cd "$scratch" && pwd -P)"
  got_pwd="$(cat "$marks/pwd")"
  [[ "$got_pwd" =~ ^"$real_scratch"/realgit\.[A-Za-z0-9]+/1/tree$ ]] || fail "unexpected pwd: $got_pwd"
}

test_a_red_test_shows_only_the_last_100_lines() {
  put "one/tests/real_git.sh" $'seq 1 101\nexit 1\n'
  local lines=("realgit: red one/tests/real_git.sh: ended with 1")
  local num
  for num in $(seq 2 101); do
    lines+=("  | $num")
  done
  assert_run 1 "${lines[@]}"
  [[ "$run_last" == *"realgit: 1 tests, 1 red, "* ]] || fail "bad summary: $run_last"
}

test_a_test_that_hangs_ends() {
  local hold="$marks/hold_zero"
  mkfifo "$hold"
  put "one/tests/real_git.sh" "exec cat < '$hold'"$'\n'
  put "two/tests/real_git.sh" "exec cat < '$hold'"$'\n'
  assert_run 1 "realgit: red one/tests/real_git.sh: did not end within 0 s" "realgit: red two/tests/real_git.sh: did not end within 0 s" -- \
    --env REALGIT_ONE_SECONDS=0 --env REALGIT_ALL_SECONDS=1
  new_place
  put "one/tests/real_git.sh" "$(write_sleepers "exec cat < '$marks/hold'")"
  assert_run 1 "realgit: red one/tests/real_git.sh: did not end within 1 s" -- \
    --env REALGIT_ONE_SECONDS=1 --env REALGIT_ALL_SECONDS=5
  assert_pids_dead 3
}

test_what_a_green_test_leaves_behind_ends() {
  put "one/tests/real_git.sh" "$(write_sleepers "exit 0")"
  assert_run 0 "realgit: green one/tests/real_git.sh"
  assert_pids_dead 3
}

test_limit_ends_tree_on_signal() {
  put "one/tests/real_git.sh" "$(write_sleepers "kill -TERM \$\$")"
  assert_run 1 "realgit: red one/tests/real_git.sh: ended with 143"
  assert_pids_dead 3
}

test_limit_resets_ignored_sigchld() {
  local rc=0
  env --ignore-signal=CHLD "$LIMIT_BIN" 5 true > /dev/null 2>&1 || rc=$?
  [ "$rc" = 0 ] || fail "limit with SIGCHLD=SIG_IGN exited $rc != 0"
}

test_the_time_for_all_ends() {
  put "one/tests/real_git.sh"
  put "two/tests/real_git.sh"
  assert_run 1 "realgit: red one/tests/real_git.sh: not run, the 0 s for all are over" \
    "realgit: red two/tests/real_git.sh: not run, the 0 s for all are over" -- \
    --env REALGIT_ALL_SECONDS=0 --env REALGIT_JOBS=1
  [[ "$run_last" == *"realgit: 2 tests, 2 red, "* ]] || fail "bad summary: $run_last"
  local fake_limit="$TEST_WORK/cap_limit.sh"
  printf '#!/bin/sh\necho "$1" >> %q/cap_args\nexit 0\n' "$marks" > "$fake_limit"
  chmod 755 "$fake_limit"
  assert_run 0 "realgit: green one/tests/real_git.sh" "realgit: green two/tests/real_git.sh" -- \
    --env REALGIT_ONE_SECONDS=10 --env REALGIT_ALL_SECONDS=1 --env REALGIT_JOBS=1 --env "REALGIT_LIMIT=$fake_limit"
  [ "$(head -n 1 "$marks/cap_args")" = "1" ] || fail "expected capped limit 1, got $(cat "$marks/cap_args")"
}

test_a_file_over_the_limit_ends_the_test_red() {
  put "one/tests/real_git.sh" $'dd if=/dev/zero of="$TMPDIR/big" bs=1 count=1 seek=268435456\n'
  run_all
  [ "$run_rc" = 1 ] || fail "exit $run_rc != 1: $run_said"
  [[ "$run_said" == "realgit: red one/tests/real_git.sh: ended with "* ]] || fail "unexpected output: $run_said"
}

test_limit_allows_exact_file_size() {
  put "one/tests/real_git.sh" $'dd if=/dev/zero of="$TMPDIR/exact" bs=1 count=1 seek=268435455 2>/dev/null\n'
  assert_run 0 "realgit: green one/tests/real_git.sh"
}

make_program() {
  local name="$1"
  local base="${name##*:}"
  local path="$TEST_WORK/program $base"
  printf 'made up %s\n' "$name" > "$path"
  echo "$path"
}

test_a_test_gets_the_paths_of_its_programs() {
  local first second
  first="$(make_program //tools/x:x)"
  second="$(make_program //tools/y:y)"
  printf 'echo "$@" >> %q/built\necho "simple//tools/x:x %s"\necho "simple//tools/y:y %s"\nexit 0\n' "$marks" "$first" "$second" > "$build"
  put "one/tests/real_git.sh" "#!/usr/bin/env bash"$'\n'"# needs: //tools/x:x //tools/y:y"$'\n'"[ \"\$#/\$1/\$2\" = \"2/$first/$second\" ]"$'\n'
  put "two/tests/real_git.sh" "# needs: //tools/x:x"$'\n'"[ \"\$#/\$1\" = \"1/$first\" ]"$'\n'
  run_all
  [ "$run_rc" = 0 ] || fail "exit $run_rc != 0: $run_said"
  [[ "$(sed -n '1p' "$TEST_WORK/said")" =~ ^realgit:\ 2\ programs,\ built\ in\ [0-9]+\ s$ ]] || fail "bad build line: $run_said"
  [ "$(sed -n '2,3p' "$TEST_WORK/said")" = $'realgit: green one/tests/real_git.sh\nrealgit: green two/tests/real_git.sh' ] || fail "bad test lines: $run_said"
  [ "$(cat "$marks/built")" = "//tools/x:x //tools/y:y" ] || fail "built: $(cat "$marks/built")"
}

test_the_time_of_the_build_does_not_count() {
  local target
  target="$(make_program //tools/x:x)"
  echo 1000000 > "$marks/clock"
  printf 'echo 2000000 > %q/clock\necho "simple//tools/x:x %s"\nexit 0\n' "$marks" "$target" > "$build"
  put "one/tests/real_git.sh" $'# needs: //tools/x:x\ntrue\n'
  run_all --env REALGIT_ALL_SECONDS=1 --env "REALGIT_CLOCK_FILE=$marks/clock"
  [ "$run_rc" = 0 ] || fail "exit $run_rc != 0: $run_said"
  [ "$(sed -n '1p' "$TEST_WORK/said")" = "realgit: 1 programs, built in 1000 s" ] || fail "bad build line: $run_said"
  [ "$(sed -n '2p' "$TEST_WORK/said")" = "realgit: green one/tests/real_git.sh" ] || fail "bad line: $run_said"
}

test_a_program_that_was_not_built_makes_its_test_red() {
  local target
  target="$(make_program //tools/x:x)"
  printf 'echo "$@" >> %q/built\necho "simple//tools/x:x %s"\nexit 3\n' "$marks" "$target" > "$build"
  put "one/tests/real_git.sh" $'# needs: //tools/y:y\n'
  put "two/tests/real_git.sh" $'# needs: //tools/x:x\n'
  run_all
  [ "$run_rc" = 1 ] || fail "exit $run_rc != 1: $run_said"
  [ "$(sed -n '1p' "$TEST_WORK/said")" = "realgit: red: the build ended with 3" ] || fail "line 1: $run_said"
  [ "$(sed -n '3,4p' "$TEST_WORK/said")" = $'realgit: red one/tests/real_git.sh: //tools/y:y was not built\nrealgit: green two/tests/real_git.sh' ] || fail "lines 3-4: $run_said"
  [[ "$run_last" == *"realgit: 2 tests, 2 red, "* ]] || fail "bad summary: $run_last"
}

test_limit_is_built_when_not_given() {
  put "one/tests/real_git.sh"
  printf 'echo "$@" >> %q/built\necho "simple//tools/realgit:limit %s"\nexit 0\n' "$marks" "$LIMIT_BIN" > "$build"
  run_all --no-limit
  [ "$run_rc" = 0 ] || fail "exit $run_rc != 0: $run_said"
  [ "$(cat "$marks/built")" = "//tools/realgit:limit" ] || fail "built: $(cat "$marks/built")"
  printf 'exit 0\n' > "$build"
  run_all --no-limit
  [ "$run_rc" = 1 ] || fail "exit $run_rc != 1 when limit missing: $run_said"
  [[ "$run_said" == *"//tools/realgit:limit was not built"* ]] || fail "got: $run_said"
}

test_a_wrong_line_of_programs_is_red() {
  local many="" num
  for num in $(seq 0 16); do many="$many //tools/x:x$num"; done
  local texts=(
    $'# needs: tools/x:x\n'
    $'# needs:\n'
    $'# needs: //tools/x:x,\n'
    "# needs:${many}"$'\n'
    $'true\n# needs: //tools/x:x\n'
    $'#!/usr/bin/env bash\n\n# needs: //tools/x:x\n'
  )
  local text
  for text in "${texts[@]}"; do
    put "one/tests/real_git.sh" "$text"
    run_all
    [ "$run_rc" = 1 ] || fail "expected red for: $text"
    grep -qxF 'realgit: red one/tests/real_git.sh: it cannot be read, or a line "# needs:" in it is wrong' "$TEST_WORK/said" || fail "wrong message for: $text -> $run_said"
  done
}

test_a_test_without_a_word_sees_only_its_own_folder() {
  put "a/one/tool" "x"
  put "a/one/deep/more" "x"
  put "a/other/tool" "x"
  put "a/one/tests/real_git.sh" "find . -path ./.git -prune -o -type f -print | sort > '$marks/seen'"$'\n'"git ls-files > '$marks/known'"$'\n'
  assert_run 0 "realgit: green a/one/tests/real_git.sh"
  [ "$(tr '\n' ' ' < "$marks/seen")" = "./a/one/deep/more ./a/one/tests/real_git.sh ./a/one/tool " ] || fail "seen: $(cat "$marks/seen")"
  [ "$(tr '\n' ' ' < "$marks/known")" = "a/one/deep/more a/one/tests/real_git.sh a/one/tool " ] || fail "known: $(cat "$marks/known")"
}

test_a_test_sees_what_it_names_and_what_a_table_names() {
  local name
  for name in a/tool b/one b/two c/three c/four; do put "$name" "x"; done
  put "b/table.tsv" $'# c/four\nc/three\tmore words\n'
  put "a/tests/real_git.sh" "# reads: a/to* b/one"$'\n'"# reads-list: b/table.tsv"$'\n'"find . -path ./.git -prune -o -type f -print | sort > '$marks/seen'"$'\n'
  assert_run 0 "realgit: green a/tests/real_git.sh"
  [ "$(tr '\n' ' ' < "$marks/seen")" = "./a/tests/real_git.sh ./a/tool ./b/one ./b/table.tsv ./c/three " ] || fail "seen: $(cat "$marks/seen")"
}

test_a_file_that_nobody_named_is_missing() {
  put "b/one" "x"
  put "a/tests/real_git.sh" $'grep -q x b/one\n'
  run_all
  [ "$run_rc" = 1 ] || fail "exit $run_rc != 1"
  [ "$(sed -n '1p' "$TEST_WORK/said")" = "realgit: red a/tests/real_git.sh: ended with 2" ] || fail "got: $run_said"
}

test_a_wrong_line_of_what_is_read_is_red() {
  local cases=(
    $'# reads: gone/file\n|what it reads cannot be laid out'
    $'# reads: :!a\n|a line "# reads:" in it is wrong'
    $'# reads:\n|a line "# reads:" in it is wrong'
    $'true\n# reads: a\n|a line "# reads:" in it is wrong'
    $'# reads-list: gone/table\n|a line "# reads:" in it is wrong'
  )
  local item text reason got_red
  for item in "${cases[@]}"; do
    text="${item%|*}"
    reason="${item#*|}"
    put "a/tests/real_git.sh" "$text"
    run_all
    got_red="$(grep '^realgit: red ' "$TEST_WORK/said" || true)"
    [ "$run_rc" = 1 ] && [ "$got_red" = "realgit: red a/tests/real_git.sh: $reason" ] || fail "for '$text': rc=$run_rc got='$got_red'"
  done
}

test_the_tests_run_side_by_side() {
  mkfifo "$marks/sync"
  put "one/tests/real_git.sh" "echo ok > '$marks/sync'"$'\n'
  put "two/tests/real_git.sh" "read -r val < '$marks/sync'"$'\n'"[ \"\$val\" = ok ]"$'\n'
  assert_run 0 "realgit: green one/tests/real_git.sh" "realgit: green two/tests/real_git.sh"
}

choose_setup() {
  changed="$TEST_WORK/changed.sh"
  printf 'exit 9\n' > "$changed"
  chmod 755 "$changed"
  put "one/tests/real_git.sh"
  put "two/tests/real_git.sh" $'# needs: //lib/y:y\n# reads: two/tests shared\n'
  local name
  for name in one/tool shared/words lib/y/y.c docs/a.md tools/realgit/run.sh .github/ci/image.sh .buckconfig; do
    put "$name" "x"
  done
  choose_commit
  git_in tag base
}

choose_commit() {
  git_in add -A
  git_in -c user.name=t -c user.email=t@example.invalid commit -q --allow-empty -m x
}

choose_ran() {
  local answer="$1" code="$2" base="$3"
  shift 3
  git_in reset -q --hard base
  local name
  for name in "$@"; do
    put "$name" "$(cat "$tree/$name")"$'\n# more\n'
  done
  choose_commit
  printf 'echo "$@" > %q/asked\nprintf "%s"\nexit %d\n' "$marks" "$answer" "$code" > "$changed"
  local program="$TEST_WORK/y"
  printf 'x' > "$program"
  printf 'echo "simple//lib/y:y %s"\n' "$program" > "$build"
  run_all --base "$base" --env "REALGIT_CHANGED=$changed"
  [ "$run_rc" = 0 ] || fail "choose exit $run_rc: $run_said"
  local left green
  left="$(awk '/^realgit: not run / { sub(/:$/, "", $4); print $4 }' "$TEST_WORK/said")"
  green="$(awk '/^realgit: green / { print $3 }' "$TEST_WORK/said")"
  local combined
  combined="$(printf '%s\n%s\n' "$left" "$green" | sed '/^$/d' | sort | tr '\n' ' ')"
  [ "$combined" = "one/tests/real_git.sh two/tests/real_git.sh " ] || fail "combined: $combined"
  local left_count=0
  if [ -n "$left" ]; then
    left_count="$(printf '%s\n' "$left" | wc -l)"
  fi
  local want_part="git version "
  [ "$left_count" = 0 ] || want_part="$left_count not run, "
  [[ "$run_last" == *"realgit: 2 tests, 0 red, $want_part"* ]] || fail "bad summary: $run_last"
  chosen_green="$(printf '%s\n' "$green" | sed '/^$/d' | tr '\n' ' ')"
}

test_a_change_elsewhere_runs_nothing() {
  choose_setup
  choose_ran "" 0 base docs/a.md
  [ "$chosen_green" = "" ] || fail "got: $chosen_green"
  [ "$(cat "$marks/asked")" = "base //lib/y:y" ] || fail "asked: $(cat "$marks/asked")"
}

test_nothing_is_built_when_no_test_is_due() {
  choose_setup
  put "docs/a.md" "another word"
  choose_commit
  printf 'echo "$@" >> %q/built\nexit 1\n' "$marks" > "$build"
  printf 'exit 0\n' > "$changed"
  rm -f -- "$marks/built"
  run_all --no-limit --base base --env "REALGIT_CHANGED=$changed"
  [ "$run_rc" = 0 ] || fail "exit $run_rc != 0: $run_said"
  [ ! -e "$marks/built" ] || fail "built: $(cat "$marks/built")"
}

test_a_change_of_what_a_test_reads_runs_it_alone() {
  choose_setup
  choose_ran "" 0 base one/tool
  [ "$chosen_green" = "one/tests/real_git.sh " ] || fail "one/tool: $chosen_green"
  choose_ran "" 0 base one/tests/real_git.sh
  [ "$chosen_green" = "one/tests/real_git.sh " ] || fail "one test: $chosen_green"
  choose_ran "" 0 base shared/words
  [ "$chosen_green" = "two/tests/real_git.sh " ] || fail "shared: $chosen_green"
}

test_a_changed_program_runs_the_tests_that_need_it() {
  choose_setup
  choose_ran '//lib/y:y\n' 0 base lib/y/y.c
  [ "$chosen_green" = "two/tests/real_git.sh " ] || fail "got: $chosen_green"
}

test_when_buck2_cannot_tell_each_test_with_a_program_runs() {
  choose_setup
  choose_ran "" 1 base docs/a.md
  [ "$chosen_green" = "two/tests/real_git.sh " ] || fail "got: $chosen_green"
}

test_a_change_of_the_step_or_of_what_it_builds_with_runs_all() {
  choose_setup
  local name
  for name in tools/realgit/run.sh .github/ci/image.sh .buckconfig; do
    choose_ran "" 0 base "$name"
    [ "$chosen_green" = "one/tests/real_git.sh two/tests/real_git.sh " ] || fail "$name: $chosen_green"
  done
}

test_when_git_cannot_tell_all_run() {
  choose_setup
  local zeros="0000000000000000000000000000000000000000"
  choose_ran "" 0 "$zeros" docs/a.md
  [ "$chosen_green" = "one/tests/real_git.sh two/tests/real_git.sh " ] || fail "got: $chosen_green"
}

test_a_deleted_file_runs_its_test() {
  choose_setup
  git_in rm -q one/tool
  choose_commit
  build=/nonexistent run_all --base base --env "REALGIT_CHANGED=$changed"
  grep -qxF "realgit: green one/tests/real_git.sh" "$TEST_WORK/said" || fail "got: $run_said"
}

trap cleanup_work EXIT
CASES=(
  test_a_new_test_is_found_without_a_new_line
  test_without_a_test_the_step_is_red
  test_without_git_the_step_is_red
  test_a_git_that_is_too_old_is_red
  test_a_red_test_makes_the_step_red
  test_the_second_test_runs_when_the_first_is_red
  test_a_test_that_says_skipped_is_red
  test_a_test_gets_a_clean_environment
  test_a_red_test_shows_only_the_last_100_lines
  test_a_test_that_hangs_ends
  test_what_a_green_test_leaves_behind_ends
  test_limit_ends_tree_on_signal
  test_limit_resets_ignored_sigchld
  test_the_time_for_all_ends
  test_a_file_over_the_limit_ends_the_test_red
  test_limit_allows_exact_file_size
  test_a_test_gets_the_paths_of_its_programs
  test_the_time_of_the_build_does_not_count
  test_a_program_that_was_not_built_makes_its_test_red
  test_limit_is_built_when_not_given
  test_a_wrong_line_of_programs_is_red
  test_a_test_without_a_word_sees_only_its_own_folder
  test_a_test_sees_what_it_names_and_what_a_table_names
  test_a_file_that_nobody_named_is_missing
  test_a_wrong_line_of_what_is_read_is_red
  test_the_tests_run_side_by_side
  test_a_change_elsewhere_runs_nothing
  test_nothing_is_built_when_no_test_is_due
  test_a_change_of_what_a_test_reads_runs_it_alone
  test_a_changed_program_runs_the_tests_that_need_it
  test_when_buck2_cannot_tell_each_test_with_a_program_runs
  test_a_change_of_the_step_or_of_what_it_builds_with_runs_all
  test_when_git_cannot_tell_all_run
  test_a_deleted_file_runs_its_test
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
echo "test_realgit: $PASSED passed, $FAILED failed"
[ "$FAILED" -eq 0 ]
