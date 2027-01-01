#!/usr/bin/env bash
# .github/ci/tool-tests-test.sh: tool-tests.sh in a throwaway repository with invented folders: which tests it finds and starts, and what
# makes the step red. Run by tool-tests.sh itself when one of its files differs. Needs bash, git and python3.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
n=0 bad=0
good=tools/lake/one/tests/test_good.py reads=tools/graphask/tests/test_reads.py listed=tools/lake/two/tests/test_listed.py
list=.github/ci/tool-tests-not-run.txt

write() { mkdir -p "$(dirname "$1")" && cat > "$1"; }
python_test() { # python_test FILE LINE: a file with one test, whose body is LINE
  printf 'import unittest\n\n\nclass Small(unittest.TestCase):\n    def test_small(self):\n        %s\n\n\nif __name__ == "__main__":\n    unittest.main()\n' "$2" | write "$1"
}
shell_test() { # shell_test FILE BODY: a shell test script whose body is BODY
  printf '#!/usr/bin/env bash\n%s\n' "$2" | write "$1"
  chmod 755 "$1"
}
fresh() { git reset -q --hard "$base" && git clean -fdq; }
look() { # look: commits the change, runs the script against the base; its output in $work/said, its exit code in $code
  git add -A && git commit -qm change
  code=0
  .github/ci/tool-tests.sh "$base" > "$work/said" 2>&1 || code=$?
}
is() { # is NAME CODE [PATTERN...]: a pattern must fit a line of the output; one that begins with ! must fit none
  local name="$1" want="$2" pattern ok=1
  shift 2
  [ "$code" = "$want" ] || ok=0
  for pattern in "$@"; do
    case "$pattern" in
      '!'*) ! grep -qE -- "${pattern#!}" "$work/said" || ok=0 ;;
      *) grep -qE -- "$pattern" "$work/said" || ok=0 ;;
    esac
  done
  n=$((n + 1))
  [ "$ok" = 1 ] || { bad=1; printf 'tool-tests-test: %s: exit %s, wanted %s and: %s\ngot\n' "$name" "$code" "$want" "$*"; cat "$work/said"; }
}

mkdir -p "$work/repo" && cd "$work/repo" && git init -q
mkdir -p .github/ci
# The script with two invented folders in the place of its own list.
sed -E 's,^(list=.* folders=)[(][^)]*[)]$,\1(tools/graphask tools/lake),' "$here/tool-tests.sh" > .github/ci/tool-tests.sh && chmod 755 .github/ci/tool-tests.sh
printf '#!/bin/sh\necho "a stand-in for this test"\n' > .github/ci/tool-tests-test.sh && chmod 755 .github/ci/tool-tests-test.sh
printf '# invented\n%s  needs a program that is not here\n' "$listed" > "$list"
python_test "$good" 'self.assertTrue(True)'
python_test "$reads" 'self.assertTrue(True)'
sed -i '1a # reads: lib/read *.table' "$reads"
echo 'raise RuntimeError("a program is missing")' | write "$listed"
echo 1 | write lib/read/deep/words.txt
echo 1 | write lib/other/words.txt
echo 1 | write docs/a.table
git add -A && git commit -qm base
base="$(git rev-parse HEAD)"

shell_test tools/tests/test_checker.sh 'echo "test_checker: 1 passed, 0 failed"'
kept="$base" base=all && look
is a_whole_run_starts_all_whatever_changed 0 "$good: Ran 1 test in " "$reads: Ran 1 test in " 'tests/test_checker\.sh: test_checker: 1 passed, 0 failed$' '^tool tests: 3 files in ' "not run: $listed: " '^a stand-in for this test$'
base="$kept" && fresh
echo 1 | write tools/words.txt && look
is checkers_without_a_test_are_red 1 '^tool tests: there is no tools/tests/test_\*\.sh$'
fresh && echo 2 > lib/other/words.txt && look
is a_change_elsewhere_starts_nothing 0 '^tool tests: 0 files in ' "not run: $listed: needs a program that is not here$" '!: Ran '

fresh && python_test tools/lake/new/deep/tests/test_new.py 'self.assertTrue(True)' && look
is a_new_test_is_found_without_a_new_line 0 'new/deep/tests/test_new.py: Ran 1 test in .*, OK$' "$good: Ran 1 test in " "$reads: Ran 1 test in " \
  '^tool tests: 3 files in ' "!$listed failed" '!stand-in'

for folder in tools/graphask tools/lake; do
  fresh && echo 1 | write "$folder/words.txt" && look
  is a_change_below_each_folder_starts_all 0 "$good: Ran 1 test in " "$reads: Ran 1 test in " '^tool tests: 2 files in '
done

fresh && python_test tools/lake/red/tests/test_red.py 'self.fail("an invented failure")' && look
is a_red_test_makes_the_step_red 1 'red/tests/test_red.py failed \(exit 1\)$' 'an invented failure' "$good: Ran 1 test in "

fresh && echo 'VALUE = 1' | write tools/lake/none/tests/test_none.py && look
is a_file_without_a_test_is_red 1 'none/tests/test_none.py failed \(exit 0\)$'

fresh && python_test tools/lake/none/tests/test_none.py 'self.skipTest("invented")' && look
is a_file_that_skips_all_is_red 1 'none/tests/test_none.py failed \(exit 0\)$' "skipped 'invented'"

fresh && python_test tools/lake/some/tests/test_some.py 'self.skipTest("invented")'
sed -i 's/^    def test_small/    def test_other(self):\n        self.assertTrue(True)\n\n&/' tools/lake/some/tests/test_some.py && look
is a_file_that_skips_one_of_two_is_green 0 'some/tests/test_some.py: Ran 2 tests in .*, OK \(skipped=1\)$'

for file in lib/read/deep/words.txt docs/a.table; do
  fresh && echo 2 > "$file" && look
  is a_change_of_a_file_that_a_test_reads_starts_it 0 "$reads: Ran 1 test in " '^tool tests: 1 files in ' "!$good"
done

fresh && git rm -q docs/a.table && look
is a_word_that_names_no_file_is_red 1 "$reads: '# reads: \*.table' names no file$"

fresh && git rm -q "$reads" && look
is a_folder_without_a_test_is_red 1 '^tool tests: git knows no tests/test_\*\.py or tests/test_\*\.sh below tools/graphask$' "$good: Ran 1 test in "

fresh && echo 'tools/lake/two/tests/test_gone.py  needs much' >> "$list" && look
is each_line_of_the_list_exists 1 'test_gone.py is no test below tools/graphask tools/lake$' "not run: $listed: "

fresh && echo "$good" >> "$list" && look
is a_line_without_a_reason_is_red 1 '^a stand-in for this test$' "$good has no reason or stands twice$"

fresh && echo "$listed  needs more" >> "$list" && look
is a_line_that_stands_twice_is_red 1 "$listed has no reason or stands twice$"

fresh && echo '# nothing' > "$list" && look
is a_test_that_cannot_start_and_is_not_listed_is_red 1 "$listed failed \(exit 1\)$" 'a program is missing'

fresh && mkdir gate && shell_test tools/tests/test_checker.sh 'echo "test_checker: 1 passed, 0 failed"' && sed -i '1a # reads: gate' "$reads"
printf '[submodule "gate"]\n\tpath = gate\n\turl = gate\n\tignore = all\n' > .gitmodules
git update-index --add --cacheinfo 160000,1111111111111111111111111111111111111111,gate && git add -A && git commit -qm "a setting for the submodule"
base="$(git rev-parse HEAD)"
git update-index --cacheinfo 160000,2222222222222222222222222222222222222222,gate && look
is a_moved_submodule_starts_the_checkers_whatever_a_setting_says 0 '^tool tests: tools/tests/test_checker\.sh: test_checker: 1 passed, 0 failed$' "$reads: Ran 1 test in " "!$good: "
fresh && git config --file .gitmodules submodule.gate.url other && look
is a_change_of_gitmodules_starts_the_checkers 0 '^tool tests: tools/tests/test_checker\.sh: test_checker: 1 passed, 0 failed$' "!$good: "

fresh && shell_test tools/lake/shell/tests/test_shell.sh $'echo "test_shell: 2 passed, 0 failed"\necho ""' && look
is a_shell_test_that_passes_is_green 0 'shell/tests/test_shell\.sh: test_shell: 2 passed, 0 failed$'

fresh && shell_test tools/lake/shell/tests/test_shell.sh 'echo "running"' && look
is a_shell_test_without_a_last_line_is_red 1 'shell/tests/test_shell\.sh failed \(exit 0\)$'

fresh && shell_test tools/lake/shell/tests/test_shell.sh 'echo "test_shell: 0 passed, 0 failed"' && look
is a_shell_test_with_zero_passed_is_red 1 'shell/tests/test_shell\.sh failed \(exit 0\)$'

fresh && shell_test tools/lake/shell/tests/test_shell.sh 'echo "test_shell: 1 passed, 1 failed"' && look
is a_shell_test_with_failed_case_and_exit_0_is_red 1 'shell/tests/test_shell\.sh failed \(exit 0\)$'

fresh && shell_test tools/lake/shell/tests/test_shell.sh $'echo "test_shell: 2 passed, 0 failed"\nexit 1' && look
is a_shell_test_with_a_good_line_and_exit_1_is_red 1 'shell/tests/test_shell\.sh failed \(exit 1\)$'

fresh && shell_test tools/lake/shell/tests/test_shell.sh $'echo "test_shell: 2 passed, 0 failed"\necho "trailing text"' && look
is a_shell_test_with_text_after_a_good_line_is_red 1 'shell/tests/test_shell\.sh failed \(exit 0\)$' 'trailing text'

fresh && shell_test tools/lake/shell/tests/test_shell.sh 'echo "test_shell: 0 passed, 3 skipped, 0 failed"' && look
is a_shell_test_that_skips_all_is_red 1 'shell/tests/test_shell\.sh failed \(exit 0\)$'

echo "tool-tests-test: $n looks, $([ "$bad" = 0 ] && echo all right || echo "something is wrong")"
exit "$bad"
