"""Tests of tools/crew/exam/exam.py with an invented repository, two sample tasks and a scripted agent. Nothing real, no network."""

import importlib.util
import io
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time
import unittest
from contextlib import redirect_stderr

HERE = pathlib.Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("exam", HERE.parent / "exam.py")
exam = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(exam)

TEST = """import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
from %s import %s


class Small(unittest.TestCase):
    def test_%s(self):
        self.assertEqual(%s)


if __name__ == "__main__":
    unittest.main()
"""
FILES = {
    "README.md": "invented\n",
    "lib/add/README.md": "add(one, two) gives the sum of two numbers.\n",
    "lib/add/add.py": "def add(one, two):\n    return one + two\n",
    "lib/add/tests/test_add.py": TEST % ("add", "add", "adds_two_numbers", "add(2, 3), 5"),
    "lib/cut/cut.py": "def cut(text, most):\n    return text[:most]\n",
    "lib/cut/tests/test_cut.py": TEST % ("cut", "cut", "cuts_at_the_limit", 'cut("abcd", 3), "abc"'),
}
WRITE_ADD = """# invented: a small library from its README
commit COMMIT
take lib/add
keep lib/add/README.md
hidden lib/add/tests
may lib/add
run python3 -I -B lib/add/tests/test_add.py -v
pass test_adds_two_numbers
minutes 1
level easy
why one function of one line
words
Write lib/add/add.py as lib/add/README.md says.
"""
REPAIR_CUT = """# invented: a line that is one off
commit COMMIT
break lib/cut/cut.py
old     return text[:most]
new     return text[:most + 1]
hidden lib/cut/tests
may lib/cut
run python3 -I -B lib/cut/tests/test_cut.py -v
pass test_cuts_at_the_limit
minutes 1
level easy
why the fault stands in the only line
words
cut gives one letter too many. Repair it.
"""
SETTINGS = """work HOME/work
job coder
vendor opencode
program opencode
model invented/model-1
effort not-set
arm none
rounds 1
agent PYTHON -I -B AGENT MODE {brief} {folder} {use} HOME/saw.txt
"""
CHECKED = "check 1 task=repair-cut real=1 empty=0 valid\ncheck 1 task=write-add real=1 empty=0 valid\n"
VERDICTS = (
    (0, 0, "too few"), (0, 5, "too few"), (0, 6, "better"), (6, 0, "worse"), (1, 7, "too few"), (1, 8, "better"), (2, 9, "too few"),
    (2, 10, "better"), (3, 11, "too few"), (3, 12, "better"), (9, 21, "better"), (10, 20, "too few"), (15, 15, "too few"),
    (0, 30, "better"), (30, 0, "worse"), (21, 9, "worse"),
)
SAME = "digest=%s job=coder vendor=opencode program=opencode model=invented/model-1 effort=not-set" % ("a" * 64)


def row(task, arm, right, of=30, tokens="10", turn=1, same=SAME, rounds=1):
    return "exam-run 1 %s arm=%s task=%s round=%d rounds=%d of=%d right=%d end=done seconds=2 tokens=%s price=5\n" % (
        same, arm, task, turn, rounds, of, right, tokens)


class Case(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.repository, self.tasks, self.rows = self.home / "the-repository", self.home / "tasks", self.home / "rows.txt"
        for place in (self.repository, self.tasks / "one", self.home / "work"):
            place.mkdir(parents=True)
        self.git("init", "-q", "-b", "main")
        self.commit({"old.txt": "HISTORYMARK\n"})
        (self.repository / "old.txt").unlink()
        self.digits = self.commit(FILES)
        self.task("write-add", WRITE_ADD)
        self.task("repair-cut", REPAIR_CUT)
        self.configure("right")

    def git(self, *words):
        kept = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
        mine = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1"}
        for part in ("AUTHOR", "COMMITTER"):
            mine.update({"GIT_%s_NAME" % part: "t", "GIT_%s_EMAIL" % part: "t@localhost", "GIT_%s_DATE" % part: "1700000000 +0000"})
        done = subprocess.run(["git", "-C", str(self.repository), *words], env={**kept, **mine}, stdout=subprocess.PIPE, check=True)
        return done.stdout.decode().strip()

    def commit(self, files):
        for name, text in files.items():
            (self.repository / name).parent.mkdir(parents=True, exist_ok=True)
            (self.repository / name).write_text(text, encoding="utf-8")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "invented")
        return self.git("rev-parse", "HEAD")

    def task(self, name, text):
        (self.tasks / "one" / (name + ".task")).write_text(text.replace("COMMIT", self.digits), encoding="utf-8")

    def configure(self, mode, text=SETTINGS):
        words = {"HOME": self.home, "PYTHON": sys.executable, "AGENT": HERE / "scripted_agent.py", "MODE": mode}
        for word, value in words.items():
            text = text.replace(word, str(value))
        (self.home / "exam.conf").write_text(text, encoding="utf-8")

    def call(self, *words):
        out, self.said = io.StringIO(), io.StringIO()
        with redirect_stderr(self.said):
            code = exam.main([str(word) for word in words], out)
        return code, out.getvalue()

    def check(self):
        return self.call("check", self.repository, self.tasks, self.home / "exam.conf")

    def go(self, mode=None, text=SETTINGS):
        if mode:
            self.configure(mode, text)
        return self.call("run", self.repository, self.tasks, self.home / "exam.conf", self.rows)

    def short_rows(self):
        """Arm, task, right, end, tokens and price of each row."""
        found = re.findall(r" arm=(\S+) task=(\S+) .* right=(\d) end=(\S+) seconds=\d+ tokens=(\S+) price=(\S+)\n", self.rows.read_text())
        return [" ".join(fields) for fields in found]


class Tasks(Case):
    def test_the_real_commit_passes_and_the_empty_answer_fails(self):
        self.assertEqual(self.check(), (0, CHECKED))
        self.assertEqual(os.listdir(self.home / "work"), ["exam.lock"])

    def test_the_agent_cannot_see_the_tests(self):
        self.assertEqual(self.go("wrong")[0], 0)
        clean = "repositories 0, old words 0, ways 0"
        self.assertEqual((self.home / "saw.txt").read_text().splitlines(), [
            "README.md lib/add/README.md lib/add/add.py lib/add/tests/test_add.py lib/cut/cut.py", clean,
            "README.md lib/add/README.md lib/cut/cut.py lib/cut/tests/test_cut.py", clean])

    def test_a_task_that_is_solved_already_is_invalid_and_no_agent_starts(self):
        text = REPAIR_CUT.replace("    return text[:most]\n", "def cut(text, most):\n")
        text = text.replace("    return text[:most + 1]", "def cut(text, most=9):")
        self.task("repair-cut", text)
        self.assertEqual(self.check(), (3, CHECKED.replace("empty=0 valid", "empty=1 invalid", 1)))
        self.assertEqual(self.go("right")[0], 3)
        self.assertFalse((self.home / "saw.txt").exists())
        self.assertEqual(self.rows.read_text(), "")

    def test_a_real_commit_that_does_not_pass_is_invalid(self):
        self.task("write-add", WRITE_ADD.replace("pass test_adds_two_numbers", "pass test_adds_two_numbers\npass test_nobody_wrote"))
        self.assertEqual(self.check(), (3, CHECKED.replace("write-add real=1 empty=0 valid", "write-add real=0 empty=0 invalid")))
        self.assertIn("1 of 2 tasks are invalid", self.said.getvalue())

    def test_a_task_must_fit_its_commit(self):
        for old, new, said in (("take lib/add\n", "take lib/gone\n", "`take lib/gone` is not in the commit"),
                               ("commit COMMIT", "commit " + "1" * 40, "write-add: the commit cannot be read")):
            self.task("write-add", WRITE_ADD.replace(old, new))
            self.assertEqual(self.check()[0], 4 if "read" in said else 3)
            self.assertIn(said, self.said.getvalue())
        self.task("write-add", WRITE_ADD)
        self.task("repair-cut", REPAIR_CUT.replace("old     return text", "old   return text"))
        self.assertEqual(self.check()[0], 3)
        self.assertIn("repair-cut: the old line stands 0 times in lib/cut/cut.py", self.said.getvalue())

    def test_a_hidden_file_that_stands_elsewhere_is_named(self):
        self.digits = self.commit({"docs/copy.py": FILES["lib/add/tests/test_add.py"], "lib/add/tests/__init__.py": "", "docs/all.txt": ""})
        self.task("write-add", WRITE_ADD)
        self.assertEqual(self.check()[0], 3)
        self.assertIn("write-add: docs/copy.py has the content of a hidden file", self.said.getvalue())

    def test_the_agent_gets_no_task_of_an_exam(self):
        self.digits = self.commit({"exams/other.task": "invented\n"})
        self.task("write-add", WRITE_ADD)
        self.assertEqual(self.go("wrong")[0], 0)
        self.assertNotIn("other.task", (self.home / "saw.txt").read_text())

    def test_a_changed_task_gives_another_digest(self):
        self.digits = "0" * 40
        self.task("write-add", WRITE_ADD)
        self.task("repair-cut", REPAIR_CUT)
        first = self.call("digest", self.tasks)
        self.assertEqual(first, (0, "481061d7a90ba5a3017f213498afe096538873d0aa92dbc83cc29d84499b1dfb\n"))
        (self.tasks / "one").rename(self.tasks / "two")
        self.assertEqual(self.call("digest", self.tasks), first)
        path = self.tasks / "two" / "write-add.task"
        path.write_text(path.read_text().replace("says.", "says!"))
        self.assertNotEqual(self.call("digest", self.tasks), first)
        path.write_text(path.read_text().replace("says!", "says."))
        self.assertEqual(self.call("digest", self.tasks), first)
        path.rename(path.with_name("write-sum.task"))
        self.assertNotEqual(self.call("digest", self.tasks), first)

    def test_wrong_tasks_are_refused_with_their_line(self):
        for old, new, said in (("minutes 1", "minutes 0", "write-add line 9 is wrong"), ("may lib/add", "may ../add", "write-add line 6 is wrong"),
                               ("level easy", "colour red", "write-add line 10 is wrong"),
                               ("run python3", "run sh -c 'python3", "write-add line 7 is wrong"),
                               ("run python3 -I -B lib/add/tests/test_add.py -v", "run    ", "write-add line 7 is wrong"),
                               ("minutes 1\n", "", "1 to 1 lines `minutes` are wanted, 0 are there"),
                               ("take lib/add\n", "", "`take`, or `break` with `old` and `new`, is missing"),
                               ("take lib/add\n", "take lib/add\nbreak lib/cut/cut.py\n", "`take`, or `break` with `old` and `new`, is missing"),
                               ("Write lib", "In COMMIT write lib", "the words of the task are missing or name the commit")):
            self.task("write-add", WRITE_ADD.replace(old, new, 1))
            self.assertEqual(self.call("digest", self.tasks), (2, ""), new)
            self.assertIn(said, self.said.getvalue())


class Runs(Case):
    def test_right_and_wrong_answers_become_rows(self):
        code, out = self.go("right")
        self.assertEqual((code, out), (0, CHECKED + self.rows.read_text()))
        self.assertEqual(self.short_rows(), ["none repair-cut 1 done 1200 3400", "none write-add 1 done 1200 3400"])
        self.assertRegex(out, r"\nexam-run 1 digest=[0-9a-f]{64} job=coder vendor=opencode program=opencode model=invented/model-1 effort=not-set "
                              r"arm=none task=write-add round=1 rounds=1 of=2 right=1 end=done seconds=\d+ tokens=1200 price=3400\n$")
        self.rows.unlink()
        self.go("wrong")
        self.assertEqual(self.short_rows(), ["none repair-cut 0 done 1200 3400", "none write-add 0 done 1200 3400"])

    def test_an_agent_that_changes_the_tests_is_not_right(self):
        self.assertEqual(self.go("cheat")[0], 0)
        self.assertEqual([fields.split()[2] for fields in self.short_rows()], ["0", "0"])
        answer, place = self.home / "answer", self.home / "place"
        (answer / "lib/add/tests").mkdir(parents=True)
        for name in ("lib/add/tests/extra.py", "elsewhere.py"):
            (answer / name).write_text("", encoding="utf-8")
        place.mkdir()
        exam.bring(answer, place, {"may": ["lib/add"], "hidden": ["lib/add/tests"]})
        self.assertEqual([path.name for path in place.rglob("*")], ["lib", "add"])

    def test_a_link_of_the_agent_is_not_followed(self):
        outside, answer, place = self.home / "outside", self.home / "answer", self.home / "place"
        for folder in (outside / "sub", answer / "lib/foo", place):
            folder.mkdir(parents=True)
        name = "lib/foo/tests/test_foo.py"
        (outside / "test_foo.py").write_text("not ours\n", encoding="utf-8")
        (outside / "sub/real.py").write_text("not ours\n", encoding="utf-8")
        (answer / "lib/foo/tests").symlink_to(outside)
        for may, hidden in ((["lib/foo"], name), (["lib/foo", name], "lib/foo/other.py")):
            exam.bring(answer, place, {"may": may, "hidden": [hidden]})
            self.assertEqual((outside / "test_foo.py").read_text(), "not ours\n", may)
            self.assertFalse((place / "lib/foo/tests").is_symlink(), may)
            self.assertFalse((place / name).exists(), may)
        for may in ("lib/foo/tests/sub", "lib/foo/tests"):
            exam.bring(answer, place, {"may": [may], "hidden": ["lib/foo/other.py"]})
            self.assertFalse((place / may).exists(), may)
            self.assertFalse((place / may).is_symlink(), may)
        exam.remove(place / "lib/foo/tests")
        (place / "lib/foo/tests").symlink_to(outside)
        files = {name: ("100644", self.git("rev-parse", "HEAD:lib/add/tests/test_add.py"))}
        exam.put_tests(self.repository, {"hidden": [name]}, files, place)
        self.assertEqual((outside / "test_foo.py").read_text(), "not ours\n")
        self.assertEqual((place / name).read_text(), FILES["lib/add/tests/test_add.py"])

    def test_a_link_inside_an_allowed_folder_is_no_answer(self):
        self.assertEqual(self.go("link")[0], 0)
        self.assertEqual(self.short_rows(), ["none repair-cut 0 done 1200 3400", "none write-add 0 done 1200 3400"])
        outside, answer, place = self.home / "outside", self.home / "answer", self.home / "place"
        for folder in (outside, answer / "lib/foo/deep", place):
            folder.mkdir(parents=True)
        for name in (outside / "kept.py", answer / "lib/foo/deep/kept.py"):
            name.write_text("kept\n", encoding="utf-8")
        for name, target in (("deep/file.py", outside / "kept.py"), ("folder", outside), ("near.py", "deep/kept.py"), ("nowhere.py", "nobody.py")):
            (answer / "lib/foo" / name).symlink_to(target)
        exam.bring(answer, place, {"may": ["lib/foo"], "hidden": ["lib/foo/tests"]})
        self.assertEqual(sorted(path.relative_to(place).as_posix() for path in place.rglob("*")),
                         ["lib", "lib/foo", "lib/foo/deep", "lib/foo/deep/kept.py"])
        self.assertEqual((outside / "kept.py").read_text(), "kept\n")

    def test_the_folder_around_the_copy_is_no_way_out(self):
        outside = self.home / "outside.txt"
        outside.write_text("tokens=7 price=8\n", encoding="utf-8")
        for script in ("cd .. && mv copy old && ln -s %s copy" % self.repository, "ln -s %s ../tests.txt" % outside,
                       "ln -s %s ../judged.index" % outside, "mkdir ../judged", "ln -s %s ../use.txt" % outside, "chmod 000 .."):
            self.rows.unlink(missing_ok=True)
            (self.home / "agent.sh").write_text(script + "\n", encoding="utf-8")
            self.assertEqual(self.go("right", SETTINGS.split("agent PYTHON")[0] + "agent sh HOME/agent.sh\n")[0], 0, script)
            self.assertEqual(self.short_rows(), ["none repair-cut 0 done - -", "none write-add 0 done - -"], script)
            self.assertEqual(outside.read_text(encoding="utf-8", errors="replace"), "tokens=7 price=8\n", script)
            self.assertEqual(os.listdir(self.home / "work"), ["exam.lock"], script)

    def test_an_agent_command_that_cannot_be_split_is_refused_before_any_work(self):
        for command in ("agent sh -c 'PYTHON", "agent    "):
            self.configure("right", SETTINGS.split("agent PYTHON")[0] + command + "\n")
            self.assertEqual(self.go(), (2, ""), command)
            self.assertIn("the configuration, line 9 is wrong", self.said.getvalue())
            self.assertFalse(self.rows.exists())

    def test_an_arm_puts_its_text_in_front_of_the_words(self):
        (self.home / "map.md").write_text("HINT\n", encoding="utf-8")
        self.assertEqual(self.go("hint", SETTINGS.replace("arm none\n", "arm none\narm map HOME/map.md\n"))[0], 0)
        self.assertEqual([" ".join(fields.split()[:3]) for fields in self.short_rows()],
                         ["none repair-cut 0", "map repair-cut 1", "map write-add 1", "none write-add 0"])

    def test_a_run_goes_on_where_it_stopped(self):
        self.assertEqual(self.go("limit")[0], 5)
        self.assertEqual(self.rows.read_text(), "")
        self.go("right")
        whole = self.rows.read_text()
        self.rows.write_text(whole.splitlines(keepends=True)[0], encoding="utf-8")
        (self.home / "saw.txt").unlink()
        self.assertEqual(self.go("right")[0], 0)
        self.assertEqual(len((self.home / "saw.txt").read_text().splitlines()), 2)
        self.assertEqual(len(self.short_rows()), 2)
        self.assertEqual(self.go("right"), (0, ""))

    def test_the_arms_take_turns(self):
        tasks = [{"name": "a"}, {"name": "b"}]
        order = [(turn, task["name"], arm) for turn, task, arm in exam.plan(tasks, {"arms": {"none": "", "map": ""}, "rounds": ["2"]})]
        self.assertEqual(order, [(1, "a", "none"), (1, "a", "map"), (1, "b", "map"), (1, "b", "none"),
                                 (2, "a", "none"), (2, "a", "map"), (2, "b", "map"), (2, "b", "none")])

    def test_the_work_folder_may_not_lie_in_a_repository(self):
        inside = self.repository / "work"
        inside.mkdir()
        self.configure("right", SETTINGS.replace("HOME/work", str(inside)))
        self.assertEqual(self.check()[0], 2)
        self.assertIn("lies in a repository", self.said.getvalue())

    def test_what_a_program_left_behind_ends_with_it(self):
        mark = self.home / "late"
        script = "(sleep 1; echo late > '%s') & sleep %d"
        for wait, seconds, wanted in ((0, 9, 0), (30, 0.3, None)):
            began = time.monotonic()
            code, _ = exam.call(["/bin/sh", "-c", script % (mark, wait)], self.home, seconds, self.home / "said.txt", exam.closed())
            self.assertEqual(code, wanted)
            self.assertLess(time.monotonic() - began, 10)
        time.sleep(1.2)
        self.assertFalse(mark.exists())

    def test_a_skipped_or_missing_test_is_not_passed(self):
        for output, wanted in (("test_a ... ok", True), ("lib/x_test/test_a pass", True), ("test_ab ... ok", False), ("my_test_a ... ok", False),
                               ("", False), ("test_a ... skipped 'no tool'", False), ("test_a ... ok\nSKIP test_a", False)):
            self.assertEqual(exam.passed("test_a", output), wanted, output)

    def test_a_file_that_cannot_be_read_or_written_has_its_code(self):
        self.assertEqual(self.call("report", self.home / "nobody.txt"), (2, ""))
        self.assertIn("nobody.txt cannot be read", self.said.getvalue())
        self.rows = self.home / "nobody" / "rows.txt"
        self.assertEqual(self.go("right"), (4, ""))

    def test_not_known_is_not_zero(self):
        path = self.home / "use.txt"
        self.assertEqual(exam.used(path), ("-", "-"))
        for text, wanted in (("tokens=0 price=-\n", ("0", "-")), ("tokens=007 price=1", ("-", "-")), ("tokens=5", ("-", "-")),
                             ("tokens=5 price=6\nx", ("-", "-"))):
            path.write_text(text, encoding="utf-8")
            self.assertEqual(exam.used(path), wanted, text)
        path.unlink()
        os.mkfifo(path)
        with subprocess.Popen(["sh", "-c", 'echo "tokens=5 price=6" > "$0"', str(path)]) as writer:
            try:
                self.assertEqual(exam.used(path), ("-", "-"))
            finally:
                writer.kill()


class Reports(Case):
    def report(self, text):
        self.rows.write_text(text, encoding="utf-8")
        return self.call("report", self.rows)

    def test_thirty_against_thirty(self):
        for first_only, second_only, wanted in VERDICTS:
            self.assertEqual(exam.verdict(first_only, second_only), wanted, (first_only, second_only))
        text = "".join(row("t%d" % place, "none", place < 15) + row("t%d" % place, "map", place < 21) for place in range(30))
        self.assertEqual(self.report(text), (0, "".join((
            "exam 1 %s arm=none right=15 asked=30 seconds=60 tokens=300 price=150\n" % SAME,
            "exam 1 %s arm=map right=21 asked=30 seconds=60 tokens=300 price=150\n" % SAME,
            "compare 1 %s first=none second=map pairs=30 both=15 first-only=0 second-only=6 neither=9: better\n" % SAME))))
        text = "".join(row("t%d" % place, "none", place < 15) + row("t%d" % place, "map", place > 8) for place in range(30))
        self.assertIn(" pairs=30 both=6 first-only=9 second-only=15 neither=0: too few\n", self.report(text)[1])

    def test_other_exams_are_never_mixed(self):
        other = SAME.replace("a" * 64, "b" * 64)
        code, out = self.report(row("t1", "none", 1, 1) + row("t1", "map", 1, 1, same=other))
        self.assertEqual((code, out.count("exam 1 "), out.count("compare")), (0, 2, 0))

    def test_an_exam_that_is_not_finished_gives_no_row(self):
        code, out = self.report(row("t1", "none", 1, 2) + row("t1", "map", 1, 2) + row("t2", "map", 0, 2, "-"))
        self.assertEqual((code, out), (0, "".join((
            "not finished %s arm=none: 1 of 2\n" % SAME,
            "exam 1 %s arm=map right=1 asked=2 seconds=4 tokens=- price=10\n" % SAME,
            "compare 1 %s first=none second=map pairs=1 both=1 first-only=0 second-only=0 neither=0: too few\n" % SAME))))

    def test_a_round_that_nobody_began_is_missed(self):
        first = row("t1", "none", 1, 2, rounds=2) + row("t2", "none", 0, 2, rounds=2)
        self.assertEqual(self.report(first), (0, "not finished %s arm=none: 2 of 4\n" % SAME))
        second = row("t1", "none", 1, 2, turn=2, rounds=2) + row("t2", "none", 1, 2, turn=2, rounds=2)
        self.assertEqual(self.report(first + second), (0, "exam 1 %s arm=none right=3 asked=4 seconds=8 tokens=40 price=20\n" % SAME))
        self.assertEqual(self.report(first.replace("rounds=2", "rounds=1") + second)[1].count("right=3 asked=4 "), 1)
        self.assertEqual(self.report(row("t1", "none", 1, 1) + row("t1", "map", 1, 1, rounds=2)), (0, "".join((
            "not finished %s arm=none: 1 of 2\n" % SAME, "not finished %s arm=map: 1 of 2\n" % SAME,
            "compare 1 %s first=none second=map pairs=1 both=1 first-only=0 second-only=0 neither=0: too few\n" % SAME))))

    def test_wrong_rows_are_refused_with_their_line(self):
        good = row("t1", "none", 1)
        for text, said in ((good + good, "line 2 stands there twice"), (good + good.replace("right=1", "right=2"), "line 2 is wrong"),
                           (good.replace(" of=30", ""), "line 1 is wrong"), (good.replace("round=1", "round=2"), "line 1 is wrong"),
                           (good.replace("exam-run 1", "exam-run 2"), "line 1 is wrong"),
                           (good + "\n", "line 2 is wrong"), (good[:-1], "the last line is not whole")):
            self.assertEqual(self.report(text), (2, ""), said)
            self.assertIn(said, self.said.getvalue())
        self.assertEqual(self.report(""), (0, ""))

    def test_a_wrong_call_is_refused(self):
        for words in ((), ("digest",), ("report", "a", "b"), ("learn", "a")):
            self.assertEqual(self.call(*words), (1, ""), words)
            self.assertIn("exam.py digest TASKS", self.said.getvalue())


if __name__ == "__main__":
    unittest.main()
