#!/usr/bin/env python3
"""The engines of buildhand: Buck2 with a pretended program, and the Python tests of folders."""

import hashlib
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
        self.plan(said="", code="0", worked="", fuzz="")

    def plan(self, **files):
        for name, text in files.items():
            (self.room / name).write_text(text, encoding="utf-8")

    def target(self, name, file=None, text="", success="SUCCESS"):
        """A target of the report, with an output of its own."""
        outputs = {}
        if file:
            path = pathlib.Path("buck-out/v2/art/lib/a") / f"__{name}__" / file
            (self.room / path).parent.mkdir(parents=True, exist_ok=True)
            (self.room / path).write_text(text, encoding="utf-8")
            outputs = {"DEFAULT": [str(path)]}
        self.rows[f"small//lib/a:{name}"] = {"success": success, "outputs": outputs, "configured": {"here": {}}}

    def engine(self, name, *words):
        ran = subprocess.run([sys.executable, "-B", "-c", START, str(ENGINES), str(self.room / "cgroup"), str(self.least), str(ENGINES / f"{name}.py"), *words], cwd=self.room, capture_output=True, text=True, timeout=60,
                             env={**os.environ, "PLAN": str(self.room), "HOME": str(self.room / "home")}, check=False)
        self.assertEqual((ran.returncode, ran.stderr), (int("left .buckconfig" in ran.stdout), ""))
        said = [line.split("\t")[1:] for line in ran.stdout.splitlines() if line.startswith("hand\t")]
        return [row for row in said if row[0] not in ("peak", "held")]

    def events(self, **other):
        """The log of the pretended Buck2: the digests of what lies there now, unless the test knows it better."""
        lines = ["not an action\n"]
        for target in self.rows:
            files = (self.room / "buck-out/v2/art/lib/a" / f"__{target.split(':')[1]}__").glob("*")
            digests = [hashlib.sha256(path.read_bytes()).hexdigest()[:8] for path in files if path.is_file()]
            package, name = target.split(":")
            action = {"key": {"owner": {"TargetLabel": {"label": {"package": package, "name": name}}}}, "outputs": [{"tiny_digest": word} for word in other.get(name, digests)]}
            lines.append(json.dumps({"Event": {"data": {"SpanEnd": {"data": {"ActionExecution": action}}}}}) + "\n")
        (self.room / "events").write_text("".join(lines), encoding="utf-8")

    def buck2(self, *names, mode="release", warm=False, report=True, log=None):
        self.events(**(log or {}))
        (self.room / "report").write_text(json.dumps({"results": self.rows}) if report else "", encoding="utf-8")
        return self.engine("buck2", mode, "--buck2", str(HERE / "buck2.sh"), "--config", "file", "--platform", "for_{mode}", *(["--warm"] if warm else []), "--", *(names or ["//lib/a:"]))

    def test_green_ran_in_a_new_box_and_is_stored_when_nothing_ran_in_a_warm_one(self):
        self.target("one_results", "results.jsonl", results(RIGHT))
        self.assertEqual(self.buck2(), [["ran", "//lib/a:"], ["end"]])
        self.assertIn("--target-platforms for_release", (self.room / "calls").read_text(encoding="utf-8"))
        self.assertEqual(self.buck2(warm=True), [["stored", "//lib/a:"], ["end"]])
        self.plan(worked=json.dumps({"identity": "small//lib/a:one_results (x)", "reproducer": {"executor": "Local"}}) + "\n")
        self.assertEqual(self.buck2(warm=True), [["ran", "//lib/a:"], ["end"]])

    def test_a_test_that_fails_is_red_though_the_build_is_fine(self):
        self.target("one_results", "results.jsonl", results(WRONG))
        self.assertEqual(self.buck2()[1:], [["red", "//lib/a:one_results one/works", "fail want 3, got 4"], ["end"]])

    def test_results_that_are_not_whole_are_red(self):
        for text in (results(RIGHT, total=2), json.dumps(RIGHT) + "\n", "", results()):
            self.target("one_results", "results.jsonl", text)
            self.assertIn("unreadable results", self.buck2()[1][2])

    def test_only_a_test_that_ran_out_of_time_runs_again(self):
        self.target("one_results", "results.jsonl", results(LATE))
        self.plan(again=results(RIGHT))
        script = self.room / "buck-out/v2/art/lib/a/__one_results__/run.sh"
        script.write_text('cp "$PLAN/again" "$2"\n', encoding="utf-8")
        tools = self.room / "buck-out/v2/art/toolchains/x/__llvm__/tree/bin"
        tools.mkdir(parents=True)
        (tools / "llvm-symbolizer").touch()
        self.assertEqual(self.buck2(), [["gap", "//lib/a:one_results ran out of time and was run again"], ["ran", "//lib/a:"], ["end"]])
        for again in (results(LATE), results(WRONG), results({**RIGHT, "id": "one/other"}), "half"):
            self.plan(again=again)
            self.assertEqual(self.buck2()[2][0], "red")
        self.plan(again=results(RIGHT))
        self.target("one_results", "results.jsonl", results(WRONG))
        self.assertEqual(self.buck2()[1][0], "red")

    def test_a_result_that_another_program_changed_is_a_machine_fault(self):
        self.target("one_results", "results.jsonl", results(RIGHT))
        self.assertEqual(self.buck2(log={"one_results": ["00000000"]}), [["fault", "the result of //lib/a:one_results is not the one that its program wrote"]])
        self.assertEqual(self.buck2()[-1], ["end"])
        self.rows, rows = {}, self.rows
        self.events()
        said = (self.room / "events").read_text(encoding="utf-8")
        self.rows = rows
        self.events = lambda **_: (self.room / "events").write_text(said, encoding="utf-8")
        self.assertEqual(self.buck2(warm=True), [["stored", "//lib/a:"], ["end"]])
        self.target("one_results", "results.jsonl", results(RIGHT, {**RIGHT, "id": "one/more"}))
        self.assertEqual(self.buck2(warm=True)[-1][0], "fault")
        (self.room / "buck-out/hand-release.json").unlink()
        self.assertEqual(self.buck2()[0], ["gap", "1 results could not be compared with the log of Buck2, first //lib/a:one_results"])
        said = '{"tiny_digest" "ActionExecution"'
        self.assertIn("the log of Buck2 cannot be read", self.buck2()[-1][1])

    def test_settings_in_the_home_of_the_box_are_a_machine_fault(self):
        self.target("one_results", "results.jsonl", results(RIGHT))
        for name in (".buckconfig.local", ".buckconfig.d"):
            (self.room / "home" / name).symlink_to("nowhere")
            self.assertEqual(self.buck2(), [["fault", f"a program left {name} in the home of the box, and Buck2 would read it"]])
            self.assertFalse((self.room / "calls").exists())
            (self.room / "home" / name).unlink()

    def test_a_verdict_of_a_fuzz_run_is_compared_too(self):
        self.plan(fuzz="small//lib/a:one_fuzz\n")
        self.target("one_fuzz", "report.txt", "fuzz: input 7\n")
        (self.room / "buck-out/v2/art/lib/a/__one_fuzz__/verdict").write_text("pass", encoding="utf-8")
        self.assertEqual(self.buck2(mode="fuzz")[-1], ["end"])
        digest = hashlib.sha256(b"fuzz: input 7\n").hexdigest()[:8]
        self.assertEqual(self.buck2(mode="fuzz", log={"one_fuzz": [digest]})[-1], ["fault", "the result of //lib/a:one_fuzz is not the one that its program wrote"])

    def test_what_does_not_build_is_red_with_its_first_error(self):
        self.target("one", success="FAIL")
        self.target("one_results", success="FAIL")
        self.plan(code="3", said="[time] Action failed: small//lib/a:one (x) (compile)\nnote\n[time] a.c:3: error: no member\n[time] a.c:4: error: second\n")
        self.assertEqual(self.buck2(), [["red", "//lib/a:one", "a.c:3: error: no member"], ["gap", "release: no test ran"], ["end"]])

    def test_a_package_that_does_not_load_is_red(self):
        self.target("one_results", "results.jsonl", results(RIGHT))
        self.plan(code="3", said="error: Parse error\n")
        self.assertEqual(self.buck2("//lib/a:", "//lib/b:"), [["ran", "//lib/a:"], ["red", "//lib/b:", "error: Parse error"], ["end"]])

    def test_an_end_without_results_is_red_only_when_it_gives_the_same_reason_again(self):
        self.target("one_results", "results.jsonl", results(RIGHT))
        deep = "Error running analysis\nCaused by:\n    0: looking up x\n    1: package `lib/x` does not exist\n"
        for report in (True, False):
            self.plan(code="3", said=deep)
            self.assertEqual(self.buck2(report=report)[-2:], [["red", "//lib/a:", "package `lib/x` does not exist"], ["end"]])
            for said, again in (("", ""), (deep, "BUILD SUCCEEDED\n"), (deep, deep.replace("lib/x", "lib/y")), ("h2 protocol error: error reading\n",) * 2):
                self.plan(code="3", said=said, next=again)
                self.assertEqual(self.buck2(report=report)[-1][0], "fault")

    def test_a_box_that_ran_out_is_no_red(self):
        """Buck2 ends with 0 when only a test failed, so the reds have to be looked at too."""
        self.target("one_results", "results.jsonl", results(WRONG))
        for code in ("0", "3"):
            self.plan(code=code, died="oom 3\noom_kill 3\n")
            self.assertEqual(self.buck2()[-1], ["fault", "the memory of the box ran out"])
            (self.room / "died").unlink()
            (self.room / "cgroup/memory.events").unlink()
            self.assertEqual(self.buck2()[-1], ["end"])
            self.least = 1 << 60
            self.assertEqual(self.buck2()[-1], ["fault", "the disk of the box ran out"])
            self.least = 0

    def test_words_of_the_source_are_no_words_of_the_machine(self):
        self.target("one", success="FAIL")
        said = "Action failed: small//lib/a:one (x) (compile)\n[time] a.c:3: error: no member\n[time]     3 | say(\"Broken pipe\");\n   4 | \"Connection refused\"\n"
        self.plan(code="3", said=said)
        self.assertEqual(self.buck2()[-1], ["end"])
        self.plan(said=said + "[time] Broken pipe\n")
        self.assertEqual(self.buck2()[-1][0], "fault")

    def test_buck2_sees_no_git(self):
        self.target("one_results", "results.jsonl", results(RIGHT))
        self.buck2()
        self.assertEqual((self.room / "gitdir").read_text(encoding="utf-8"), "/nonexistent\n")

    def test_a_test_without_results_is_red_and_what_is_not_for_here_is_named(self):
        self.target("one_results")
        self.assertIn(["red", "//lib/a:one_results", "no results.jsonl"], self.buck2())
        self.target("one_results", "results.jsonl", results(RIGHT))
        for name in ("a:one_facts_results", "b:one", "b:one_results"):
            self.rows[f"small//lib/{name}"] = {"success": "SUCCESS", "outputs": {}, "configured": {}}
        self.assertEqual(self.buck2("//lib/a:", "//lib/b:"), [["gap", "nothing for this platform in 1 names, first //lib/b:"], ["ran", "//lib/a:"], ["ran", "//lib/b:"], ["end"]])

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

    def test_fuzz_runs_need_a_verdict_and_other_names_have_nothing_to_do(self):
        self.plan(fuzz="small//lib/a:one_fuzz\n")
        for verdict, last in (("pass", ["end"]), ("crash", ["red", "//lib/a:one_fuzz", "crash"]), (None, ["red", "//lib/a:one_fuzz", "no verdict"])):
            self.target("one_fuzz", "report.txt", "fuzz: input 7\n")
            if verdict:
                (self.room / "buck-out/v2/art/lib/a/__one_fuzz__/verdict").write_text(verdict, encoding="utf-8")
            else:
                (self.room / "buck-out/v2/art/lib/a/__one_fuzz__/verdict").unlink()
            said = self.buck2("//lib/a:", "//lib/b:", mode="fuzz")
            self.assertEqual(said[:2], [["ran", "//lib/b:"], ["ran", "//lib/a:"]])
            self.assertIn(last, said)

    def test_scripts_run_and_what_cannot_run_here_is_told(self):
        texts = {"good": "import unittest\nclass T(unittest.TestCase):\n    def test_x(self): pass\nunittest.main()\n", "empty": "print('fine')\n"}
        texts["skips"] = texts["good"].replace("def test_x(self): pass", "@unittest.skip('no')\n    def test_x(self): pass")
        texts["beside"] = "import helper\n" + texts["good"]
        texts["part"] = texts["good"].replace("def test_x(self): pass", "def test_x(self): pass\n    @unittest.skip('no')\n    def test_y(self): pass")
        texts["ends"] = texts["good"].replace("unittest.main()", "unittest.main(exit=False)\nraise SystemExit(3)")
        texts["bad"] = texts["good"].replace("pass", "self.fail('want 3')")
        for name, text in texts.items():
            (self.room / name / "tests").mkdir(parents=True)
            (self.room / name / "tests/test_it.py").write_text(text, encoding="utf-8")
        (self.room / "beside/tests/helper.py").touch()
        self.plan(missing="# reasons\nempty/tests/test_it.py  needs a program\n")
        self.assertEqual(self.engine("scripts", "release", "--", "script:good", "script:beside"), [["ran", "script:good"], ["ran", "script:beside"], ["end"]])
        said = self.engine("scripts", "release", "--", "script:bad", "script:empty")
        self.assertEqual([row[:2] for row in said if row[0] == "red"], [["red", "script:bad test_it.py"], ["red", "script:empty test_it.py"]])
        self.assertEqual(self.engine("scripts", "release", "--", "script:skips"), [["gap", "skips/tests/test_it.py cannot run here: skipped 'no'"], ["end"]])
        self.assertEqual(self.engine("scripts", "release", "--not-here", "missing", "--", "script:empty"), [["gap", "empty/tests/test_it.py cannot run here: needs a program"], ["end"]])
        self.assertEqual(self.engine("scripts", "release", "--not-here", "gone", "--", "script:good"), [["ran", "script:good"], ["end"]])
        self.assertEqual(self.engine("scripts", "release", "--", "script:part"), [["gap", "part/tests/test_it.py: 1 tests did not run, first skipped 'no'"], ["ran", "script:part"], ["end"]])
        self.assertEqual(self.engine("scripts", "release", "--", "script:ends")[0][:2], ["red", "script:ends test_it.py"])
        for mode in ("release", "san"):
            self.assertEqual(self.engine("scripts", mode, "--", "script:does/not/exist"), [["red", "script:does/not/exist", "it has no such test"], ["end"]])
        self.assertEqual(self.engine("scripts", "san", "--", "script:bad"), [["ran", "script:bad"], ["end"]])


if __name__ == "__main__":
    unittest.main()
