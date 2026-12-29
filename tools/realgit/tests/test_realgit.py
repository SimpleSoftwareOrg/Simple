"""Tests of tools/realgit/run.sh over repositories that the tests make themselves, with the real git and a stand-in for the build."""

import os
import pathlib
import re
import shutil
import subprocess
import tempfile
import time
import unittest

RUN = pathlib.Path(__file__).resolve().parent.parent / "run.sh"
BASH, GIT = shutil.which("bash"), shutil.which("git")
SECONDS = re.compile(r" \([0-9]+\.[0-9]{3} s\)")
GREEN = "#!/usr/bin/env bash\ntrue\n"


def is_alive(number):
    try:
        os.kill(number, 0)
    except ProcessLookupError:
        return False
    return True


class Place(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.tree, self.scratch, self.marks = (self.home / name for name in ("tree", "scratch", "marks"))
        for path in (self.tree, self.scratch, self.marks):
            path.mkdir()
        self.git("init", "-q")
        self.build = self.home / "build.sh"
        self.build.write_text('echo "$@" >> %s/built\nexit 1\n' % self.marks)

    def git(self, *words):
        kept = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
        subprocess.run([GIT, "-C", str(self.tree), *words], check=True, env={**kept, "GIT_CONFIG_GLOBAL": "/dev/null"})

    def put(self, name, text=GREEN, known=True):
        path = self.tree / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        if known:
            self.git("add", "--", name)

    def run_all(self, folder=None, base=None, **more):
        """Exit code and lines of a run, without the times."""
        surroundings = {"PATH": os.environ["PATH"], "RUNNER_TEMP": str(self.scratch), "REALGIT_BUILD": str(self.build), **more}
        done = subprocess.run([BASH, str(RUN), *([base] if base else [])], cwd=folder or self.tree, env=surroundings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.assertEqual(os.listdir(self.scratch), [])
        return done.returncode, SECONDS.sub("", done.stdout.decode()).splitlines()

    def assert_run(self, code, *lines, **more):
        """The run ends with this code and says these lines, before the last one, which counts."""
        found, said = self.run_all(**more)
        self.assertEqual((found, said[:-1]), (code, list(lines)))
        return said[-1]

    def pids(self, count):
        numbers = [int(word) for word in (self.marks / "pids").read_text().split()]
        self.assertEqual(len(numbers), count)
        return numbers


class Finding(Place):
    def test_a_new_test_is_found_without_a_new_line(self):
        self.put("one/tests/real_git.sh")
        self.put("tests/real_git.sh")
        for name in ("one/real_git.sh", "one/tests/deep/real_git.sh", "one/tests/real_git.sh.old", "one/mytests/real_git.sh"):
            self.put(name, "exit 1\n")
        self.put("two/tests/real_git.sh", known=False)
        first = ["realgit: green one/tests/real_git.sh", "realgit: green tests/real_git.sh"]
        self.assertIn("realgit: 2 tests, 0 red, git version ", self.assert_run(0, *first))
        self.git("add", "--", "two/tests/real_git.sh")
        last = self.assert_run(0, *first, "realgit: green two/tests/real_git.sh")
        self.assertIn("realgit: 3 tests, 0 red, git version ", last)
        self.assertFalse((self.marks / "built").exists())

    def test_without_a_test_the_step_is_red(self):
        self.put("one/tests/other.sh")
        self.assertEqual(self.run_all(), (1, ["realgit: red: git knows no tests/real_git.sh here"]))

    def test_without_git_the_step_is_red(self):
        self.put("one/tests/real_git.sh")
        empty = self.home / "empty"
        empty.mkdir()
        self.assertEqual(self.run_all(PATH=str(empty)), (1, ["realgit: red: there is no git in the search path"]))

    def test_a_git_that_is_too_old_is_red(self):
        self.put("one/tests/real_git.sh")
        tools = self.home / "tools"
        tools.mkdir()
        for version, code in (("1.99.0", 1), ("2.9.5", 1), ("2.44.9", 1), ("2.45.0", 0), ("2.100.1", 0), ("3.0.0", 0)):
            (tools / "git").write_text('#!/bin/sh\n[ "$1" != version ] || { echo "git version %s"; exit 0; }\nexec %s "$@"\n' % (version, GIT))
            (tools / "git").chmod(0o755)
            with self.subTest(version=version):
                found, said = self.run_all(PATH="%s:%s" % (tools, os.environ["PATH"]))
                self.assertEqual(found, code)
                self.assertEqual(said[-1] == "realgit: red: git version %s is older than 2.45" % version, code == 1)


class Judging(Place):
    def test_a_red_test_makes_the_step_red(self):
        self.put("one/tests/real_git.sh", "echo first\necho second >&2\nexit 3\n")
        last = self.assert_run(1, "realgit: red one/tests/real_git.sh: ended with 3", "  | first", "  | second")
        self.assertIn("realgit: 1 tests, 1 red, ", last)

    def test_the_second_test_runs_when_the_first_is_red(self):
        self.put("one/tests/real_git.sh", "exit 1\n")
        self.put("two/tests/real_git.sh")
        last = self.assert_run(1, "realgit: red one/tests/real_git.sh: ended with 1", "realgit: green two/tests/real_git.sh")
        self.assertIn("realgit: 2 tests, 1 red, ", last)

    def test_a_test_that_says_skipped_is_red(self):
        self.put("one/tests/real_git.sh", "echo 'OK (Skipped=1)'\n")
        self.put("two/tests/real_git.sh", "echo no_skipped_file is here\n")
        self.assert_run(1, "realgit: red one/tests/real_git.sh: it says that something was skipped", "  | OK (Skipped=1)",
                        "realgit: green two/tests/real_git.sh")

    def test_a_test_gets_a_clean_environment(self):
        self.put("one/tests/real_git.sh",
                 'set -e\nenv | cut -d= -f1 | sort | tr "\\n" " " > %s/names\n'
                 '[ -z "$(ls -A "$HOME")" ]\n[ -z "$(ls -A "$TMPDIR")" ]\n[ "$HOME" != "$TMPDIR" ]\npwd > %s/pwd\n'
                 % (self.marks, self.marks))
        self.assert_run(0, "realgit: green one/tests/real_git.sh", GIT_DIR="/nowhere", GIT_AUTHOR_NAME="x", GITHUB_TOKEN="invented", GITHUB_ENV="/nowhere")
        names = set((self.marks / "names").read_text().split()) - {"PWD", "SHLVL", "_", "OLDPWD"}
        self.assertEqual(names, {"GIT_CONFIG_GLOBAL", "GIT_CONFIG_NOSYSTEM", "GIT_TERMINAL_PROMPT", "HOME", "LC_ALL", "PATH", "TMPDIR"})
        self.assertRegex((self.marks / "pwd").read_text().strip(), "^%s/realgit[.][A-Za-z0-9]+/1/tree$" % re.escape(os.path.realpath(self.scratch)))

    def test_a_red_test_shows_only_the_last_100_lines(self):
        self.put("one/tests/real_git.sh", "seq 1 101\nexit 1\n")
        expected = ["realgit: red one/tests/real_git.sh: ended with 1"] + ["  | %d" % n for n in range(2, 102)]
        last = self.assert_run(1, *expected)
        self.assertIn("realgit: 1 tests, 1 red, ", last)


class Ending(Place):
    SLEEPERS = ("sleep 300 &\necho $! >> %s/pids\nsetsid sleep 300 &\necho $! >> %s/pids\n"
                "(env -i %s sleep 300 & echo $! >> %s/pids)\n")

    def sleepers(self):
        return self.SLEEPERS % (self.marks, self.marks, shutil.which("setsid"), self.marks)

    def test_a_test_that_hangs_ends(self):
        self.put("one/tests/real_git.sh", self.sleepers() + "wait\n")
        self.put("two/tests/real_git.sh")
        begun = time.monotonic()
        last = self.assert_run(1, "realgit: red one/tests/real_git.sh: did not end within 3 s", "realgit: green two/tests/real_git.sh",
                               REALGIT_ONE_SECONDS="3")
        self.assertIn("realgit: 2 tests, 1 red, ", last)
        self.assertLess(time.monotonic() - begun, 100)
        self.assertEqual([number for number in self.pids(3) if is_alive(number)], [])

    def test_what_a_green_test_leaves_behind_ends(self):
        self.put("one/tests/real_git.sh", self.sleepers())
        self.assert_run(0, "realgit: green one/tests/real_git.sh")
        self.assertEqual([number for number in self.pids(3) if is_alive(number)], [])

    def test_the_time_for_all_ends(self):
        self.put("one/tests/real_git.sh", "sleep 300\n")
        self.put("two/tests/real_git.sh")
        last = self.assert_run(1, "realgit: red one/tests/real_git.sh: did not end within 1 s",
                               "realgit: red two/tests/real_git.sh: not run, the 1 s for all are over", REALGIT_ALL_SECONDS="1",
                               REALGIT_JOBS="1")
        self.assertIn("realgit: 2 tests, 2 red, ", last)

    def test_a_file_over_the_limit_ends_the_test_red(self):
        script = 'import os\nwith open(os.environ["TMPDIR"] + "/big", "wb") as f:\n    f.seek(256 << 20)\n    f.write(b"x")\n'
        self.put("one/tests/real_git.sh", "%s -c '%s'\n" % (shutil.which("python3"), script))
        found, said = self.run_all()
        self.assertEqual(found, 1)
        self.assertTrue(said[0].startswith("realgit: red one/tests/real_git.sh: ended with "), said)


class Programs(Place):
    def program_for(self, name):
        path = self.home / ("program %s" % name.rsplit(":", 1)[1])
        path.write_text("made up %s\n" % name)
        return path

    def builds(self, *names, code=0):
        lines = "".join('echo "simple%s %s"\n' % (name, self.program_for(name)) for name in names)
        self.build.write_text('echo "$@" >> %s/built\n%sexit %d\n' % (self.marks, lines, code))

    def test_a_test_gets_the_paths_of_its_programs(self):
        self.builds("//tools/x:x", "//tools/y:y")
        first = self.home / "program x"
        second = self.home / "program y"
        self.put("one/tests/real_git.sh", '#!/usr/bin/env bash\n# needs: //tools/x:x //tools/y:y\n[ "$#/$1/$2" = "2/%s/%s" ]\n' % (first, second))
        self.put("two/tests/real_git.sh", '# needs: //tools/x:x\n[ "$#/$1" = "1/%s" ]\n' % first)
        found, said = self.run_all()
        self.assertEqual((found, said[1:3]), (0, ["realgit: green one/tests/real_git.sh", "realgit: green two/tests/real_git.sh"]))
        self.assertRegex(said[0], r"^realgit: 2 programs, built in [0-9]+ s$")
        self.assertEqual((self.marks / "built").read_text(), "//tools/x:x //tools/y:y\n")

    def test_the_time_of_the_build_does_not_count(self):
        target = self.program_for("//tools/x:x")
        self.build.write_text('sleep 2\necho "simple//tools/x:x %s"\nexit 0\n' % target)
        self.put("one/tests/real_git.sh", "# needs: //tools/x:x\ntrue\n")
        found, said = self.run_all(REALGIT_ALL_SECONDS="1")
        self.assertEqual((found, said[1]), (0, "realgit: green one/tests/real_git.sh"))
        self.assertRegex(said[0], r"^realgit: 1 programs, built in [0-9]+ s$")

    def test_a_program_that_was_not_built_makes_its_test_red(self):
        self.builds("//tools/x:x", code=3)
        self.put("one/tests/real_git.sh", "# needs: //tools/y:y\n")
        self.put("two/tests/real_git.sh", "# needs: //tools/x:x\n")
        found, said = self.run_all()
        self.assertEqual((found, said[0]), (1, "realgit: red: the build ended with 3"))
        self.assertEqual(said[2:4], ["realgit: red one/tests/real_git.sh: //tools/y:y was not built", "realgit: green two/tests/real_git.sh"])
        self.assertIn("realgit: 2 tests, 2 red, ", said[4])

    def test_a_wrong_line_of_programs_is_red(self):
        many = " ".join("//tools/x:x%d" % number for number in range(17))
        for text in ("# needs: tools/x:x\n", "# needs:\n", "# needs: //tools/x:x,\n", "# needs: %s\n" % many, "true\n# needs: //tools/x:x\n",
                     "#!/usr/bin/env bash\n\n# needs: //tools/x:x\n"):
            self.put("one/tests/real_git.sh", text)
            with self.subTest(text=text):
                found, said = self.run_all()
                self.assertEqual(found, 1)
                self.assertIn('realgit: red one/tests/real_git.sh: it cannot be read, or a line "# needs:" in it is wrong', said)


class Reading(Place):
    """What a test says it reads is all that is there when it runs."""

    def test_a_test_without_a_word_sees_only_its_own_folder(self):
        self.put("a/one/tool", "x")
        self.put("a/one/deep/more", "x")
        self.put("a/other/tool", "x")
        self.put("a/one/tests/real_git.sh", "find . -path ./.git -prune -o -type f -print | sort > %s/seen\ngit ls-files > %s/known\n" % (self.marks, self.marks))
        self.assert_run(0, "realgit: green a/one/tests/real_git.sh")
        self.assertEqual((self.marks / "seen").read_text().split(), ["./a/one/deep/more", "./a/one/tests/real_git.sh", "./a/one/tool"])
        self.assertEqual((self.marks / "known").read_text().split(), ["a/one/deep/more", "a/one/tests/real_git.sh", "a/one/tool"])

    def test_a_test_sees_what_it_names_and_what_a_table_names(self):
        for name in ("a/tool", "b/one", "b/two", "c/three", "c/four"):
            self.put(name, "x")
        self.put("b/table.tsv", "# c/four\nc/three\tmore words\n")
        self.put("a/tests/real_git.sh", "# reads: a/to* b/one\n# reads-list: b/table.tsv\nfind . -path ./.git -prune -o -type f -print | sort > %s/seen\n" % self.marks)
        self.assert_run(0, "realgit: green a/tests/real_git.sh")
        self.assertEqual((self.marks / "seen").read_text().split(), ["./a/tests/real_git.sh", "./a/tool", "./b/one", "./b/table.tsv", "./c/three"])

    def test_a_file_that_nobody_named_is_missing(self):
        self.put("b/one", "x")
        self.put("a/tests/real_git.sh", "grep -q x b/one\n")
        found, said = self.run_all()
        self.assertEqual((found, said[0]), (1, "realgit: red a/tests/real_git.sh: ended with 2"))

    def test_a_wrong_line_of_what_is_read_is_red(self):
        for text, reason in (("# reads: gone/file\n", "what it reads cannot be laid out"), ("# reads: :!a\n", 'a line "# reads:" in it is wrong'),
                             ("# reads:\n", 'a line "# reads:" in it is wrong'), ("true\n# reads: a\n", 'a line "# reads:" in it is wrong'),
                             ("# reads-list: gone/table\n", 'a line "# reads:" in it is wrong')):
            self.put("a/tests/real_git.sh", text)
            with self.subTest(text=text):
                found, said = self.run_all()
                self.assertEqual((found, [line for line in said if line.startswith("realgit: red ")]), (1, ["realgit: red a/tests/real_git.sh: " + reason]))

    def test_the_tests_run_side_by_side(self):
        for name in ("one", "two"):
            self.put(name + "/tests/real_git.sh", "touch %s/%s\nfor _ in $(seq 200); do [ ! -e %s/one ] || [ ! -e %s/two ] || exit 0; sleep 0.1; done\nexit 1\n"
                     % (self.marks, name, self.marks, self.marks))
        self.assert_run(0, "realgit: green one/tests/real_git.sh", "realgit: green two/tests/real_git.sh")


class Choosing(Place):
    """With a commit to compare with, only the tests run whose answer could differ."""

    ONE, TWO = "one/tests/real_git.sh", "two/tests/real_git.sh"

    def setUp(self):
        super().setUp()
        self.changed = self.home / "changed.sh"
        self.changed.write_text("exit 9\n")
        self.put(self.ONE)
        self.put(self.TWO, "# needs: //lib/y:y\n# reads: two/tests shared\n")
        for name in ("one/tool", "shared/words", "lib/y/y.c", "docs/a.md", "tools/realgit/run.sh", ".github/ci/image.sh", ".buckconfig"):
            self.put(name, "x")
        self.commit()
        self.git("tag", "base")

    def commit(self):
        self.git("add", "-A")
        self.git("-c", "user.name=t", "-c", "user.email=t@example.invalid", "commit", "-q", "--allow-empty", "-m", "x")

    def ran(self, *changed, answer="", code=0, base="base"):
        """Which tests ran after a commit that changes these files, when Buck2 says that these programs differ."""
        self.git("reset", "-q", "--hard", "base")
        for name in changed:
            self.put(name, (self.tree / name).read_text() + "# more\n")
        self.commit()
        self.changed.write_text('echo "$@" > %s/asked\nprintf "%s"\nexit %d\n' % (self.marks, answer, code))
        program = self.home / "y"
        program.write_text("x")
        self.build.write_text('echo "simple//lib/y:y %s"\n' % program)
        found, said = self.run_all(base=base, REALGIT_CHANGED=str(self.changed))
        self.assertEqual(found, 0, said)
        left = [line.split()[3].rstrip(":") for line in said if line.startswith("realgit: not run ")]
        green = [line.split()[2] for line in said if line.startswith("realgit: green ")]
        self.assertEqual(sorted(left + green), [self.ONE, self.TWO])
        self.assertIn("realgit: 2 tests, 0 red, " + ("%d not run, " % len(left) if left else "git version "), said[-1])
        return green

    def test_a_change_elsewhere_runs_nothing(self):
        self.assertEqual(self.ran("docs/a.md"), [])
        self.assertEqual((self.marks / "asked").read_text(), "base //lib/y:y\n")

    def test_a_change_of_what_a_test_reads_runs_it_alone(self):
        self.assertEqual(self.ran("one/tool"), [self.ONE])
        self.assertEqual(self.ran(self.ONE), [self.ONE])
        self.assertEqual(self.ran("shared/words"), [self.TWO])

    def test_a_changed_program_runs_the_tests_that_need_it(self):
        self.assertEqual(self.ran("lib/y/y.c", answer="//lib/y:y\\n"), [self.TWO])

    def test_when_buck2_cannot_tell_each_test_with_a_program_runs(self):
        self.assertEqual(self.ran("docs/a.md", code=1), [self.TWO])

    def test_a_change_of_the_step_or_of_what_it_builds_with_runs_all(self):
        for name in ("tools/realgit/run.sh", ".github/ci/image.sh", ".buckconfig"):
            with self.subTest(name=name):
                self.assertEqual(self.ran(name), [self.ONE, self.TWO])

    def test_when_git_cannot_tell_all_run(self):
        self.assertEqual(self.ran("docs/a.md", base="0" * 40), [self.ONE, self.TWO])

    def test_a_deleted_file_runs_its_test(self):
        self.git("rm", "-q", "one/tool")
        self.commit()
        found, said = self.run_all(base="base", REALGIT_CHANGED=str(self.changed), REALGIT_BUILD="/nonexistent")
        self.assertIn("realgit: green " + self.ONE, said)


if __name__ == "__main__":
    unittest.main()
