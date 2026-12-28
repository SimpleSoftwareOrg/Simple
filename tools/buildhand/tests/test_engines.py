#!/usr/bin/env python3
"""The engines of buildhand: Buck2 with a pretended program, what one program of the tree came to, and the Python tests of folders."""

import json
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

# an engine with an invented place for the figures of its box, and as little room as the test wants
START = "import runpy, sys; sys.path.insert(0, sys.argv[1]); import hand; hand.CGROUP = sys.argv[2]; hand.LEAST_ROOM = int(sys.argv[3]); sys.argv = sys.argv[4:]; runpy.run_path(sys.argv[0], run_name='__main__')"
HERE = pathlib.Path(__file__).resolve().parent
ENGINES = HERE.parent / "engines"
RIGHT = {"id": "one/works", "status": "pass"}
LATE = {"id": "one/works", "status": "fail", "reason": "timeout after 10 s"}
WRONG = {"id": "one/works", "status": "fail", "reason": "want 3, got 4"}


RUN = '[ $# = 4 ] || exit 9\ncp "$PLAN/one" "$2"\necho "the report" > "$3"\n'


def results(*rows, total=None):
    passed = sum(row["status"] == "pass" for row in rows)
    return "".join(json.dumps(row) + "\n" for row in [*rows, {"summary": {"total": len(rows) if total is None else total, "passed": passed}}])


class EnginesTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="buildhand-engines-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        (self.room / "buck-out").mkdir()
        (self.room / "cgroup").mkdir()
        (self.room / "home").mkdir()
        self.least = 0
        self.rows = {}
        self.plan(said="", code="0", worked="", runs="", others="", starts="{}")

    def plan(self, **files):
        for name, text in files.items():
            (self.room / name).write_text(text, encoding="utf-8")

    def target(self, name, success="SUCCESS", needed=True):
        """A target of the report. One that ends with _results or _fuzz runs a program."""
        outputs = {"needed": ["file"]} if needed and success == "SUCCESS" else {}
        self.rows[f"small//lib/a:{name}"] = {"success": success, "outputs": outputs, "configured": {"here": {}}}

    def engine(self, name, *words):
        ran = subprocess.run([sys.executable, "-B", "-c", START, str(ENGINES), str(self.room / "cgroup"), str(self.least), str(ENGINES / f"{name}.py"), *words], cwd=self.room, capture_output=True, text=True, timeout=60,
                             env={**os.environ, "PLAN": str(self.room), "HOME": str(self.room / "home"), "TMPDIR": str(self.room / "cgroup")}, check=False)
        self.assertEqual((ran.returncode, ran.stderr), (int("left .buckconfig" in ran.stdout), ""))
        said = [line.split("\t")[1:] for line in ran.stdout.splitlines() if line.startswith("hand\t")]
        return [row for row in said if row[0] not in ("peak", "held")]

    def events(self, *actions):
        """The log of the pretended Buck2: kind and category of what it ran."""
        rows = [{"Event": {"data": {"SpanEnd": {"data": {"ActionExecution": {"kind": kind, "name": {"category": category}}}}}}} for kind, category in actions]
        self.plan(events="not an action\n" + "".join(json.dumps(row) + "\n" for row in rows))

    def buck2(self, *names, mode="release", warm=False, report=True, actions=(("Run", "compile"), ("Write", "write")), kind="ctest_results"):
        """Asks for the names, with programs for all targets of the plan that run one."""
        self.events(*actions)
        runs = [target for target in self.rows if target.endswith(("_results", "_fuzz"))]
        starts = {}
        for target in runs:
            starts[f"(target: `{target} (x)`, id: `1`)"] = {"category": "write", "identifier": "run.sh", "contents": f"run {target}"}
            starts[f"(target: `{target} (x)`, id: `2`)"] = {"category": kind, "cmd": f"[/bin/sh, buck-out/run.sh, buck-out/{target.split(':')[1]}, results.jsonl, tools/symbolizer]"}
            (self.room / "buck-out" / target.split(":")[1]).write_text(self.text, encoding="utf-8")
        self.plan(runs="".join(f"{target}\n" for target in runs), others="".join(f"{target}\n" for target in self.rows if target not in runs), starts=self.starts or json.dumps(starts))
        (self.room / "report").write_text(json.dumps({"results": {target: row for target, row in self.rows.items() if target != self.left}}) if report else "", encoding="utf-8")
        return self.engine("buck2", mode, "--buck2", str(HERE / "buck2.sh"), "--config", "file", "--platform", "for_{mode}", "--only", "compile,link", *(["--warm"] if warm else []), "--", *(names or ["//lib/a:"]))

    starts, text, left = "", "program", ""

    def named(self, said):
        """The programs that an engine named, without their numbers."""
        return [[*row[1:3], *row[4:5]] for row in said if row[0] == "test"]

    def test_it_builds_what_a_test_needs_and_names_the_program(self):
        self.target("one_results")
        self.target("one")
        said = self.buck2()
        stamp = said[0][3]
        self.assertEqual(said, [["test", "//lib/a:", "//lib/a:one_results", stamp, "ctest_results", f"buck-out/hand/{stamp}.sh", "buck-out/one_results", "tools/symbolizer"], ["ran", "//lib/a:"], ["end"]])
        self.assertEqual((self.room / f"buck-out/hand/{stamp}.sh").read_text(encoding="utf-8"), "run small//lib/a:one_results")
        calls = (self.room / "calls").read_text(encoding="utf-8")
        self.assertIn("--target-platforms for_release", calls)
        self.assertIn("--skip-incompatible-targets", calls)
        self.assertEqual((self.room / "asked-for").read_text(encoding="utf-8"), "//lib/a:one_results[needed]\n//lib/a:one\n")
        self.assertEqual(self.buck2()[0][3], stamp)
        self.text = "another"
        self.assertNotEqual(self.buck2()[0][3], stamp)
        self.assertEqual(self.buck2(kind="other")[-1], ["fault", "Buck2 does not tell how //lib/a:one_results starts"])

    def test_a_target_that_the_report_leaves_out_is_a_machine_fault(self):
        for left in ("one_results", "one"):
            self.rows = {}
            for name in ("one_results", "one", "two_results", "two"):
                self.target(name)
            self.left = f"small//lib/a:{left}"
            self.assertEqual(self.buck2()[-1], ["fault", f"Buck2 says nothing about //lib/a:{left}"])
        self.target("two", success="FAIL")
        self.plan(code="3", said="[time] Action failed: small//lib/a:two (x) (compile)\n[time] a.c:3: error: no member\n")
        self.assertEqual(self.buck2()[-2:], [["red", "//lib/a:two", "a.c:3: error: no member"], ["end"]])

    def test_nothing_ran_in_a_warm_box_is_stored(self):
        self.target("one_results")
        self.assertEqual(self.buck2(warm=True)[1:], [["stored", "//lib/a:"], ["end"]])
        self.plan(worked=json.dumps({"identity": "small//lib/a:one_results (x)", "reproducer": {"executor": "Local"}}) + "\n")
        self.assertEqual(self.buck2(warm=True)[1:], [["ran", "//lib/a:"], ["end"]])

    def test_an_action_that_nobody_knows_is_a_machine_fault(self):
        self.target("one_results")
        for actions, last in (((("Run", "link"), ("Copy", "any")), "end"), ((("Run", "compile"), ("Run", "genrule")), "fault"), ((("Other", "write"),), "fault"), ((("Run", "ctest_results"),), "fault")):
            self.assertEqual(self.buck2(actions=actions)[-1][0], last)
        self.assertEqual(self.buck2(actions=())[-1], ["end"])
        self.plan(worked=json.dumps({"identity": "small//lib/a:one (x)", "reproducer": {"executor": "Local"}}) + "\n")
        self.assertEqual(self.buck2(actions=()), [["fault", "the log of Buck2 names no action"]])
        self.events = lambda *_: self.plan(events='{"tiny" "ActionExecution"\n')
        self.assertIn("the log of Buck2 cannot be read", self.buck2()[0][1])

    def test_a_program_without_the_word_that_it_may_run_is_red(self):
        self.target("one_results", needed=False)
        self.assertEqual(self.buck2(), [["ran", "//lib/a:"], ["red", "//lib/a:one_results", "nothing says that its program may run"], ["end"]])

    def program(self, kind="ctest_results", text=RUN, **files):
        self.plan(script=text, **files)
        said = self.engine("program", kind, "script", "x", "y")
        return said

    def test_a_test_tells_its_reds_and_how_many_there_were(self):
        self.assertEqual(self.program(one=results(RIGHT, {**RIGHT, "id": "one/more"})), [["count", "2"], ["end"]])
        self.assertEqual(self.program(one=results(RIGHT, {**WRONG, "id": "one/more"})), [["red", "one/more", "fail want 3, got 4"], ["count", "2"], ["end"]])
        self.assertEqual(self.program(text="echo cannot start; exit 3"), [["red", "", "it could not run: cannot start"], ["end"]])
        self.plan(oom="oom 1\noom_kill 1\n")
        self.assertEqual(self.program(text='cp "$PLAN/oom" "$PLAN/cgroup/memory.events"; exit 1')[-1], ["fault", "the memory of the box ran out"])

    def test_results_that_are_not_whole_are_red(self):
        for text in (results(RIGHT, total=2), json.dumps(RIGHT) + "\n", "", results(), "5\n", "[]\n", results(RIGHT, RIGHT), results({"status": "pass"}), results(RIGHT) * 2):
            said = self.program(one=text)
            self.assertEqual((len(said), said[0][0], said[1]), (2, "red", ["end"]), text)
            self.assertIn("unreadable results", said[0][2])

    def test_only_a_test_that_ran_out_of_time_is_late(self):
        red = ["red", "one/works", "fail timeout after 10 s"]
        more = {**RIGHT, "id": "one/more"}
        self.assertEqual(self.program(one=results(LATE, more)), [["late"], red, ["count", "2"], ["end"]])
        for other in ({**WRONG, "id": "one/more"}, {**more, "status": "fail"}):
            said = self.program(one=results(LATE, other))
            self.assertEqual((said[0], [row[0] for row in said]), (red, ["red", "red", "count", "end"]))

    def test_a_fuzz_run_needs_its_verdict(self):
        run = '[ $# = 5 ] || exit 9\necho "input 7" > "$2"\ncp "$PLAN/one" "$4"\n'
        self.assertEqual(self.program("fuzz_run", run, one="pass\n"), [["count", "1"], ["end"]])
        self.assertEqual(self.program("fuzz_run", run, one="crash"), [["red", "", "crash"], ["end"]])
        self.assertEqual(self.program("fuzz_run", "exit 0"), [["red", "", "no verdict, it ended with 0"], ["end"]])
        self.assertEqual(self.program("fuzz_run", f"{run}exit 3", one="pass"), [["red", "", "pass"], ["end"]])

    def test_settings_in_the_home_of_the_box_are_a_machine_fault(self):
        self.target("one_results")
        for name in (".buckconfig.local", ".buckconfig.d"):
            (self.room / "home" / name).symlink_to("nowhere")
            self.assertEqual(self.buck2(), [["fault", f"a program left {name} in the home of the box, and Buck2 would read it"]])
            self.assertFalse((self.room / "calls").exists())
            (self.room / "home" / name).unlink()

    def test_what_does_not_build_is_red_with_its_first_error(self):
        self.target("one", success="FAIL")
        self.target("one_results", success="FAIL")
        self.plan(code="3", said="[time] Action failed: small//lib/a:one (x) (compile)\nnote\n[time] a.c:3: error: no member\n[time] a.c:4: error: second\n")
        self.assertEqual(self.buck2(), [["red", "//lib/a:one", "a.c:3: error: no member"], ["gap", "release: no test ran"], ["end"]])

    def test_a_package_that_does_not_load_is_red(self):
        self.target("one_results")
        self.plan(code="3", said="error: Parse error\n")
        self.assertEqual([row if row[0] != "test" else row[:2] for row in self.buck2("//lib/a:", "//lib/b:")], [["test", "//lib/a:"], ["ran", "//lib/a:"], ["red", "//lib/b:", "error: Parse error"], ["end"]])

    def test_an_end_without_results_is_red_only_when_it_gives_the_same_reason_again(self):
        self.target("one_results")
        deep = "Error running analysis\nCaused by:\n    0: looking up x\n    1: package `lib/x` does not exist\n"
        for report in (True, False):
            self.plan(code="3", said=deep)
            self.assertEqual(self.buck2(report=report)[-2:], [["red", "//lib/a:", "package `lib/x` does not exist"], ["end"]])
            for said, again in (("", ""), (deep, "BUILD SUCCEEDED\n"), (deep, deep.replace("lib/x", "lib/y")), ("h2 protocol error: error reading\n",) * 2):
                self.plan(code="3", said=said, next=again)
                self.assertEqual(self.buck2(report=report)[-1][0], "fault")

    def test_a_box_that_ran_out_is_no_red(self):
        self.target("one", success="FAIL")
        self.plan(code="3", said="Action failed: small//lib/a:one (x) (compile)\n", died="oom 3\noom_kill 3\n")
        self.assertEqual(self.buck2()[-1], ["fault", "the memory of the box ran out"])
        (self.room / "died").unlink()
        (self.room / "cgroup/memory.events").unlink()
        self.assertEqual(self.buck2()[-1], ["end"])
        self.least = 1 << 60
        self.assertEqual(self.buck2()[-1], ["fault", "the disk of the box ran out"])

    def test_words_of_the_source_are_no_words_of_the_machine(self):
        self.target("one", success="FAIL")
        said = "Action failed: small//lib/a:one (x) (compile)\n[time] a.c:3: error: no member\n[time]     3 | say(\"Broken pipe\");\n   4 | \"Connection refused\"\n"
        self.plan(code="3", said=said)
        self.assertEqual(self.buck2()[-1], ["end"])
        self.plan(said=said + "[time] Broken pipe\n")
        self.assertEqual(self.buck2()[-1][0], "fault")

    def test_buck2_sees_no_git(self):
        self.target("one_results")
        self.buck2()
        self.assertEqual((self.room / "gitdir").read_text(encoding="utf-8"), "/nonexistent\n")

    def test_what_is_not_for_here_is_named(self):
        self.target("one_results")
        for name in ("a:one_facts_results", "b:one", "b:one_results"):
            self.rows[f"small//lib/{name}"] = {"success": "SUCCESS", "outputs": {}, "configured": {}}
        said = self.buck2("//lib/a:", "//lib/b:")
        self.assertEqual((self.named(said), said[1:]), ([["//lib/a:", "//lib/a:one_results", "ctest_results"]], [["gap", "nothing for this platform in 1 names, first //lib/b:"], ["ran", "//lib/a:"], ["ran", "//lib/b:"], ["end"]]))

    def test_a_question_for_fuzz_targets_that_fails_is_red_only_when_it_fails_the_same_way_again(self):
        for said, again, last in (("error: no such package\n",) * 2 + (["end"],), ("error: no such package\n", "error: other\n", None), ("Command failed: daemon went away\n",) * 2 + (None,)):
            self.plan(asked=said, next=again)
            rows = self.buck2(mode="fuzz")
            self.assertEqual(rows, [["red", "//lib/a:", "error: no such package"], last] if last else [["fault", "the build ended with 1 and named no reason"]])

    def test_a_house_rule_tells_its_exit_code_or_why_that_says_nothing(self):
        for script, last in (("echo fine", ["exit", "0"]), ("echo bad; exit 1", ["exit", "1"]), ("exit 7", ["exit", "7"]), ("echo Broken pipe", ["exit", "0"]),
                             ("echo OSError: No space left on device; exit 1", ["fault", "the machine failed: No space left on device"]), ("kill -9 $$", ["fault", "ended by signal 9"])):
            self.assertEqual(self.engine("check", "buck-out", "sh", "-c", script), [last])
        self.assertEqual(self.engine("check", "buck-out", "sh", "-c", f"echo 'oom_kill 1' > {self.room}/cgroup/memory.events; exit 1"), [["fault", "the memory of the box ran out"]])

    def test_a_machine_that_failed_is_no_red(self):
        self.target("one", success="FAIL")
        for words in ("unable to execute command: Killed", "write: No space left on device", "Could not resolve host", "No certs or cert errors", "Buck daemon event bus encountered an error"):
            self.plan(code="3", said=f"Action failed: small//lib/a:one (x)\nerror: {words}\n")
            self.assertEqual(self.buck2()[-1][0], "fault")

    def test_names_without_a_fuzz_run_have_nothing_to_do(self):
        self.assertEqual(self.buck2("//lib/a:", "//lib/b:", mode="fuzz"), [["ran", "//lib/a:"], ["ran", "//lib/b:"], ["end"]])
        self.target("one_fuzz")
        said = self.buck2("//lib/a:", "//lib/b:", mode="fuzz", kind="fuzz_run")
        self.assertEqual((self.named(said), said[0], said[2:]), ([["//lib/a:", "//lib/a:one_fuzz", "fuzz_run"]], ["ran", "//lib/b:"], [["ran", "//lib/a:"], ["end"]]))

    def test_the_tests_of_a_folder_are_named_and_not_run(self):
        for path in ("good/tests/test_it.py", "good/tests/test_more.py", "none/tests/other.py"):
            (self.room / path).parent.mkdir(parents=True, exist_ok=True)
            (self.room / path).write_text("raise SystemExit(3)\n", encoding="utf-8")
        self.plan(missing="# reasons\ngood/tests/test_it.py  needs a program\n")
        both = [["test", "script:good", f"good/tests/{name}", "", "file", f"good/tests/{name}"] for name in ("test_it.py", "test_more.py")]
        gap = ["gap", "good/tests/test_it.py cannot run here: needs a program"]
        self.assertEqual(self.engine("scripts", "release", "--", "script:good"), [*both, ["ran", "script:good"], ["end"]])
        self.assertEqual(self.engine("scripts", "release", "--not-here", "gone", "--", "script:good"), [*both, ["ran", "script:good"], ["end"]])
        self.assertEqual(self.engine("scripts", "release", "--not-here", "missing", "--", "script:good"), [gap, both[1], ["ran", "script:good"], ["end"]])
        (self.room / "good/tests/test_more.py").unlink()
        self.assertEqual(self.engine("scripts", "release", "--not-here", "missing", "--", "script:good"), [gap, ["end"]])
        self.assertEqual(self.engine("scripts", "san", "--", "script:good"), [["ran", "script:good"], ["end"]])
        for mode in ("release", "san"):
            self.assertEqual(self.engine("scripts", mode, "--", "script:none"), [["red", "script:none", "it has no such test"], ["end"]])

    def test_a_python_test_is_judged_by_what_it_says(self):
        good = "import unittest\nclass T(unittest.TestCase):\n    def test_x(self): pass\nunittest.main()\n"
        skip = "@unittest.skip('no')\n    def test_"
        texts = {"good": good, "beside": f"import helper\n{good}", "empty": "print('fine')\n", "bad": good.replace("pass", "self.fail('want 3')"), "skips": good.replace("def test_", skip),
                 "part": good.replace("pass", f"pass\n    {skip}y(self): pass"), "ends": good.replace("unittest.main()", "unittest.main(exit=False)\nraise SystemExit(3)")}
        self.plan(**{"helper.py": ""}, **{f"{name}.py": text for name, text in texts.items()})
        fine = [["count", "1"], ["end"]]
        for name, said in (("good", fine), ("beside", fine), ("empty", [["red", "", "no test ran"], ["end"]]), ("skips", [["gap", "cannot run here: skipped 'no'"], ["end"]]),
                           ("part", [["gap", "1 tests did not run, first skipped 'no'"], ["count", "2"], ["end"]])):
            self.assertEqual(self.engine("program", "file", f"{name}.py"), said, name)
        for name, words in (("bad", "test_x (__main__.T.test_x)"), ("ends", "ended with 3")):
            said = self.engine("program", "file", f"{name}.py")
            self.assertEqual((said[0][0], said[1:]), ("red", [["end"]]))
            self.assertIn(words, said[0][2])

    def test_a_skipped_python_test_is_seen_whatever_it_wrote_before(self):
        good = "import sys, unittest\nclass T(unittest.TestCase):\n    def test_x(self): pass\nunittest.main()\n"
        skip = good.replace("pass", "pass\n    def test_y(self):\n        WRITE\n        self.skipTest('no')")
        writes = {"nothing": "pass", "line": "sys.stderr.write('a line\\n')", "open": "sys.stderr.write('no line end')", "lines": "sys.stderr.write('one\\ntwo\\nthree\\n')", "out": "print('a line')"}
        texts = {**{name: skip.replace("WRITE", write) for name, write in writes.items()}, "alone": skip.replace("test_x(self): pass", "help(self): pass").replace("WRITE", writes["line"]),
                 "both": skip.replace("WRITE", writes["line"]).replace("pass\n", "pass\n    @unittest.expectedFailure\n    def test_z(self): self.fail()\n"),
                 "word": good.replace("pass", "sys.stderr.write('skipped\\n... skipped it\\n')"), "said": good.replace("pass", "print('... skipped it')")}
        self.plan(**{f"{name}.py": text for name, text in texts.items()})
        ends = {"alone": [["gap", "cannot run here: skipped 'no'"], ["end"]], "both": [["gap", "1 tests did not run, first skipped 'no'"], ["count", "3"], ["end"]],
                **dict.fromkeys(("word", "said"), [["count", "1"], ["end"]])}
        for name in texts:
            self.assertEqual(self.engine("program", "file", f"{name}.py"), ends.get(name, [["gap", "1 tests did not run, first skipped 'no'"], ["count", "2"], ["end"]]), name)

    def test_a_python_test_that_is_not_done_in_time_is_late(self):
        self.plan(**{"slow.py": "import time\ntime.sleep(60)\n"})
        start = "import runpy, sys; sys.path.insert(0, sys.argv[1]); import program; program.SECONDS = 1; program.file(program.hand.Watch(program.OUT), 'slow.py')"
        ran = subprocess.run([sys.executable, "-c", start, str(ENGINES)], cwd=self.room, capture_output=True, text=True, check=False)
        self.assertEqual([line for line in ran.stdout.splitlines() if not line.startswith(("hand\tpeak", "hand\theld"))], ["hand\tlate", "hand\tred\t\tnot done after 1 s", "hand\tend"], ran.stderr)


if __name__ == "__main__":
    unittest.main()
