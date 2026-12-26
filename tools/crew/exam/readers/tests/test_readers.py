"""Tests of tools/crew/exam/readers/readers.py with invented repositories and a scripted reader. No network, no paid model."""

import importlib.util
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import unittest.mock
from contextlib import redirect_stderr

HERE = pathlib.Path(__file__).resolve().parent
READERS_DIR = HERE.parent
EXAM_PATH = READERS_DIR.parent / "exam.py"


def load_module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


readers = load_module("readers", READERS_DIR / "readers.py")
exam = load_module("exam", EXAM_PATH)

STARTER = READERS_DIR / "starter"
AGENT = HERE / "scripted_reader.py"

SETTINGS = """work HOME/work
job reader
vendor opencode
program opencode
model invented/reader-1
effort not-set
arm none
rounds 1
agent PYTHON -I -B AGENT MODE {brief} {folder} {use} {findings} EXTRA
"""

FRAME = """#include <stdio.h>
#define CHECK(test, cond) ((test)->bad += (cond) ? 0 : 1)
#define CHECK_EQ_I64(test, a, b) CHECK(test, (a) == (b))
#define SAY(name) printf("{\\"id\\":\\"cap/%s\\",\\"status\\":\\"%s\\",\\"asserts\\":1,\\"reason\\":\\"%s\\"}\\n", \\
                         name, test.bad ? "fail" : "pass", test.bad ? "1 of 1 checks failed; first: CHECK(skip)" : "")
typedef struct { int bad; } ctest_t;
"""

CAP_FILES = {
    "lib/cap/cap.h": "int cap_allows(int used, int most);\n",
    "lib/cap/src/cap.c": '#include "lib/cap/cap.h"\n\nint cap_allows(int used, int most) {\n    return used < most;\n}\n',
    "lib/cap/tests/cap_test.c": """#include "ctest/ctest.h"
#include "lib/cap/cap.h"

int main(void) {
    ctest_t test = {0};
    CHECK(&test, !cap_allows(3, 3));
    SAY("refuses_at_the_limit");
    return test.bad != 0;
}
""",
    "hidden/wrong_cap.c": "int cap_allows(int used, int most) {\n    return used <= most;\n}\n",
    "hidden/meta.sh": """clang -std=c17 -I. -Igate lib/cap/tests/cap_test.c hidden/wrong_cap.c -o wrong.out || exit 2
if ./wrong.out > /dev/null; then
    echo '{"id":"meta/the_test_sees_a_wrong_cap","status":"fail","asserts":1,"reason":"it stayed green"}'
    exit 1
fi
echo '{"id":"meta/the_test_sees_a_wrong_cap","status":"pass","asserts":1,"reason":""}'
""",
}

NO_FIT_CODE = """def identity(value):
    return value
"""

NO_FIT_TEST = """import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "changes"))
from no_fit import identity


class NoFitTest(unittest.TestCase):
    def test_identity(self):
        self.assertEqual(identity(7), 7)


if __name__ == "__main__":
    unittest.main()
"""


def make_change(commit, module_name, why="small change", text=None):
    words = text or ("Review changes/%s.py for real faults." % module_name)
    return (
        "commit %s\n"
        "file changes/%s.py\n"
        "hidden hidden/test_%s.py\n"
        "run python3 -I -B hidden/test_%s.py -v\n"
        "pass %s\n"
        "minutes 5\n"
        "why %s\n"
        "words\n"
        "%s\n"
    ) % (commit, module_name, module_name, module_name, test_name_for(module_name), why, words)


def test_name_for(module_name):
    text = (STARTER / "hidden" / ("test_%s.py" % module_name)).read_text(encoding="utf-8")
    for line in text.splitlines():
        stripped = line.strip()
        if stripped.startswith("def test_"):
            return stripped.split("(")[0][4:]
    raise AssertionError("no test function in %s" % module_name)


def starter_modules():
    return sorted(path.stem for path in (STARTER / "changes").glob("*.py"))


class ReaderCase(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.repo = self.home / "the-repository"
        self.changes = self.home / "changes"
        self.tasks = self.home / "tasks"
        self.rows = self.home / "rows.txt"
        self.findings = self.home / "findings.txt"
        self.work = self.home / "work"
        for place in (self.repo, self.changes, self.tasks, self.work):
            place.mkdir(parents=True)
        self.git("init", "-q", "-b", "main")
        self.commit_starter()

    def git(self, *words):
        kept = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
        mine = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1"}
        for part in ("AUTHOR", "COMMITTER"):
            mine.update({"GIT_%s_NAME" % part: "t", "GIT_%s_EMAIL" % part: "t@localhost", "GIT_%s_DATE" % part: "1700000000 +0000"})
        done = subprocess.run(["git", "-C", str(self.repo), *words], env={**kept, **mine}, stdout=subprocess.PIPE, check=True)
        return done.stdout.decode().strip()

    def commit_files(self, mapping):
        for rel, content in mapping.items():
            dest = self.repo / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_text(content, encoding="utf-8")
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "invented")
        return self.git("rev-parse", "HEAD")

    def commit_starter(self):
        mapping = {}
        for sub in ("changes", "hidden"):
            for path in (STARTER / sub).glob("*.py"):
                mapping["%s/%s" % (sub, path.name)] = path.read_text(encoding="utf-8")
        self.digits = self.commit_files(mapping)

    def write_starter_tasks(self, dest=None):
        dest = dest or self.tasks
        dest.mkdir(parents=True, exist_ok=True)
        for path in sorted((STARTER / "faults").glob("*.task")):
            text = path.read_text(encoding="utf-8").replace("0" * 40, self.digits)
            (dest / path.name).write_text(text, encoding="utf-8")

    def write_starter_changes(self, names=None):
        for path in list(self.changes.glob("*.change")):
            path.unlink()
        for name in names or starter_modules():
            slug = name.replace("_", "-")
            (self.changes / ("%s.change" % slug)).write_text(make_change(self.digits, name), encoding="utf-8")

    def configure(self, mode, extra="", text=SETTINGS):
        table = {
            "HOME": str(self.home),
            "PYTHON": sys.executable,
            "AGENT": str(AGENT),
            "MODE": mode,
            "EXTRA": str(extra),
        }
        rendered = text
        for key, value in table.items():
            rendered = rendered.replace(key, value)
        conf = self.home / "readers.conf"
        conf.write_text(rendered.replace(" \n", "\n"), encoding="utf-8")
        return conf

    def call(self, *words):
        out, self.said = io.StringIO(), io.StringIO()
        with redirect_stderr(self.said):
            code = readers.main([str(word) for word in words], out)
        return code, out.getvalue()

    def plant(self, seed, out_dir, conf=None):
        return self.call("plant", self.repo, self.changes, conf or self.configure("none"), seed, out_dir)

    def run_all(self, conf):
        return self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)

    def write_script(self, data, name="script.json"):
        path = self.home / name
        path.write_text(json.dumps(data), encoding="utf-8")
        return path


class StarterCatalog(ReaderCase):
    def test_starter_catalog_has_twelve_faults_of_five_kinds(self):
        files = sorted((STARTER / "faults").glob("*.task"))
        self.assertEqual(len(files), 12)
        kinds = {}
        for path in files:
            task = readers.read_task(path.stem, path.read_text(encoding="utf-8"))
            self.assertEqual(task["planted"][0], "1", path.name)
            kind = task["kind"][0]
            self.assertIn(kind, readers.KINDS, path.name)
            kinds[kind] = kinds.get(kind, 0) + 1
        self.assertEqual(set(kinds), set(readers.KINDS))
        self.assertEqual(sum(kinds.values()), 12)

    def test_every_starter_fault_is_real_and_turns_its_named_test_red(self):
        self.write_starter_tasks()
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        lines = [line for line in out.splitlines() if line.startswith("check 1 ")]
        self.assertEqual(len(lines), 12)
        for line in lines:
            self.assertIn("clean=1 planted=0", line, line)
            self.assertTrue(line.endswith(" valid"), line)
        self.assertEqual(os.listdir(self.work), ["readers.lock"])

    def test_planted_fault_that_passes_hidden_tests_is_refused(self):
        self.write_starter_tasks()
        path = self.tasks / "limit-slice.task"
        text = path.read_text(encoding="utf-8").replace("new     return text[:most + 1]", "new     return text[:most + 0]")
        path.write_text(text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("task=limit-slice", out)
        self.assertIn("invalid", out)

    def test_planted_fault_that_does_not_compile_is_refused(self):
        self.write_starter_tasks()
        path = self.tasks / "limit-slice.task"
        text = path.read_text(encoding="utf-8").replace("new     return text[:most + 1]", "new     return text[:most +")
        path.write_text(text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("does not compile", self.said.getvalue() + out)

    def test_planted_fault_that_is_only_whitespace_is_refused(self):
        self.write_starter_tasks()
        path = self.tasks / "limit-slice.task"
        text = path.read_text(encoding="utf-8").replace("new     return text[:most + 1]", "new     return text[ : most ]")
        path.write_text(text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("not another program", self.said.getvalue() + out)

    def test_proof_test_staying_green_while_another_fails_is_refused(self):
        dual_code = "def clamp(n, most):\n    return n[:most]\n"
        dual_test = "\n".join([
            "import pathlib, sys, unittest",
            "sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))",
            "from dual import clamp",
            "class DualTest(unittest.TestCase):",
            "    def test_empty(self):",
            "        self.assertEqual(clamp('', 3), '')",
            "    def test_cuts(self):",
            "        self.assertEqual(clamp('abcd', 2), 'ab')",
            "if __name__ == '__main__':",
            "    unittest.main()",
            "",
        ])
        digits = self.commit_files({"changes/dual.py": dual_code, "hidden/test_dual.py": dual_test})
        task_text = (
            "commit %s\nplanted 1\nkind limit\nfile changes/dual.py\ntarget changes/dual.py\nline 2\n"
            "old     return n[:most]\nnew     return n[:most + 1]\nharm Returns one extra item.\n"
            "proof test_empty\nhidden hidden/test_dual.py\nrun python3 -I -B hidden/test_dual.py -v\n"
            "pass test_empty\npass test_cuts\nminutes 5\nwhy dual\nwords\nReview changes/dual.py.\n" % digits
        )
        (self.tasks / "dual-proof.task").write_text(task_text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("task=dual-proof planted=1 kind=limit clean=1 planted=0 invalid", out)

    def test_clean_failure_with_red_planted_fault_is_refused(self):
        broken_code = "def broken(n, most):\n    return n[:most]\n"
        broken_test = "\n".join([
            "import pathlib, sys, unittest",
            "sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))",
            "from broken import broken",
            "class BrokenTest(unittest.TestCase):",
            "    def test_clean_fails(self):",
            "        self.assertEqual(broken('abcd', 2), 'zz')",
            "if __name__ == '__main__':",
            "    unittest.main()",
            "",
        ])
        digits = self.commit_files({"changes/broken.py": broken_code, "hidden/test_broken.py": broken_test})
        task_text = (
            "commit %s\nplanted 1\nkind limit\nfile changes/broken.py\ntarget changes/broken.py\nline 2\n"
            "old     return n[:most]\nnew     return n[:most + 1]\nharm Returns one extra item.\n"
            "proof test_clean_fails\nhidden hidden/test_broken.py\nrun python3 -I -B hidden/test_broken.py -v\n"
            "pass test_clean_fails\nminutes 5\nwhy broken clean\nwords\nReview changes/broken.py.\n" % digits
        )
        (self.tasks / "broken-clean.task").write_text(task_text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("task=broken-clean planted=1 kind=limit clean=0 planted=0 invalid", out)

    def test_directory_target_is_refused_without_crash(self):
        task_text = (
            "commit %s\nplanted 1\nkind limit\nfile changes\ntarget changes\nline 1\n"
            "old a\nnew b\nharm Invalid directory target.\n"
            "proof test_cuts_at_exact_limit\nhidden hidden/test_limit_slice.py\n"
            "run python3 -I -B hidden/test_limit_slice.py -v\npass test_cuts_at_exact_limit\n"
            "minutes 5\nwhy dir target\nwords\nReview changes.\n" % self.digits
        )
        (self.tasks / "dir-target.task").write_text(task_text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("not a file in the commit", out)

    def test_skipped_or_missing_proof_on_exit_zero_is_refused(self):
        skip_code = "skip_it = False\ndef check_val(n):\n    return n\n"
        skip_test = "\n".join([
            "import pathlib, sys, unittest",
            "sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))",
            "import skip_mod",
            "class SkipTest(unittest.TestCase):",
            "    def test_m(self):",
            "        if skip_mod.skip_it:",
            "            self.skipTest('skipped')",
            "        self.assertEqual(skip_mod.check_val(1), 1)",
            "if __name__ == '__main__':",
            "    unittest.main()",
            "",
        ])
        digits = self.commit_files({"changes/skip_mod.py": skip_code, "hidden/test_skip_mod.py": skip_test})
        task_text = (
            "commit %s\nplanted 1\nkind limit\nfile changes/skip_mod.py\ntarget changes/skip_mod.py\nline 1\n"
            "old skip_it = False\nnew skip_it = True\nharm Skips the proof test.\n"
            "proof test_m\nhidden hidden/test_skip_mod.py\nrun python3 -I -B hidden/test_skip_mod.py -v\n"
            "pass test_m\nminutes 5\nwhy skip proof\nwords\nReview changes/skip_mod.py.\n" % digits
        )
        (self.tasks / "skip-proof.task").write_text(task_text, encoding="utf-8")
        conf = self.configure("none")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("task=skip-proof planted=1 kind=limit clean=1 planted=0 invalid", out)
        missing_code = "hide_it = False\ndef check_val(n):\n    return n\n"
        missing_test = "\n".join([
            "import pathlib, sys, unittest",
            "sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))",
            "import missing_mod",
            "class MissingTest(unittest.TestCase):",
            "    if not missing_mod.hide_it:",
            "        def test_m(self):",
            "            self.assertEqual(missing_mod.check_val(1), 1)",
            "    def test_other(self):",
            "        self.assertEqual(missing_mod.check_val(2), 2)",
            "if __name__ == '__main__':",
            "    unittest.main()",
            "",
        ])
        (self.tasks / "skip-proof.task").unlink()
        digits = self.commit_files({"changes/missing_mod.py": missing_code, "hidden/test_missing_mod.py": missing_test})
        missing_task = (
            "commit %s\nplanted 1\nkind limit\nfile changes/missing_mod.py\ntarget changes/missing_mod.py\nline 1\n"
            "old hide_it = False\nnew hide_it = True\nharm Hides the proof test.\n"
            "proof test_m\nhidden hidden/test_missing_mod.py\nrun python3 -I -B hidden/test_missing_mod.py -v\n"
            "pass test_m\npass test_other\nminutes 5\nwhy missing proof\nwords\nReview changes/missing_mod.py.\n" % digits
        )
        (self.tasks / "missing-proof.task").write_text(missing_task, encoding="utf-8")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("task=missing-proof planted=1 kind=limit clean=1 planted=0 invalid", out)
        clean_skip_code = "skip_it = True\ndef check_val(n):\n    return n\n"
        (self.tasks / "missing-proof.task").unlink()
        digits = self.commit_files({"changes/clean_skip.py": clean_skip_code, "hidden/test_clean_skip.py": skip_test.replace("skip_mod", "clean_skip")})
        clean_skip_task = (
            "commit %s\nplanted 0\nkind none\nfile changes/clean_skip.py\n"
            "hidden hidden/test_clean_skip.py\nrun python3 -I -B hidden/test_clean_skip.py -v\n"
            "pass test_m\nminutes 5\nwhy clean skip\nwords\nReview changes/clean_skip.py.\n" % digits
        )
        (self.tasks / "clean-skip.task").write_text(clean_skip_task, encoding="utf-8")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("task=clean-skip planted=0 clean=0 invalid", out)


    def test_only_the_status_of_the_test_itself_makes_it_red(self):
        red = (
            '{"id":"cap/test_m","status":"fail","asserts":6,"reason":"2 of 6 checks failed; first: a_test.c:9: CHECK(skip)"}',
            "test_m (__main__.X.test_m) ... FAIL",
            "test_m (__main__.X.test_m) ... ERROR",
            "  test_m (__main__.X.test_m) (i=1) ... FAIL",
            "test_m (__main__.X.test_m) ... unexpected success",
            "test_m (__main__.X.test_m)\nWhat it does ... FAIL\n\nFAIL: test_m (__main__.X.test_m)",
            "test_m ... FAIL",
            "test_m FAIL",
            "test_m: FAIL",
            "[FAIL] test_m",
            "FAILED tests/a_test.py::test_m - assert 1 == 2",
            "tests/a_test.py::test_m FAILED   [ 50%]",
            "not ok 3 - test_m",
        )
        for text in red:
            self.assertTrue(readers.test_failed("test_m", "first line\n%s\nlast line\n" % text), text)
        not_red = (
            "",
            '{"id":"cap/test_m","status":"pass","asserts":6,"reason":""}',
            '{"id":"cap/other","status":"fail","asserts":6,"reason":"test_m FAIL"}',
            '{"id":"cap/test_m_two","status":"fail","asserts":6,"reason":""}',
            "test_m (__main__.X.test_m) ... skipped 'plain'",
            "test_m (__main__.X.test_m) ... skipped 'ERROR in setup'",
            "test_m (__main__.X.test_m) ... skipped 'FAIL expected (length) FAILED'",
            "test_m (__main__.X.test_m) ... skipped 'not ok yet'",
            "test_m (__main__.X.test_m) ... skipped 'x'\nFAIL: test_m (__main__.X.test_m)",
            "test_m (__main__.X.test_m) ... expected failure",
            "test_m ... ok # ERROR count=0",
            "ok 3 - test_m # ERROR count=0",
            "not ok 3 - test_m # TODO later",
            "ok 3 - test_m # SKIP not ok here",
            "FAIL: test_other (__main__.test_m.test_other)",
            "ERROR: setUpClass (__main__.X)",
            "test_m_two ... FAIL",
            "the build of test_m said ERROR",
        )
        for text in not_red:
            self.assertFalse(readers.test_failed("test_m", "first line\n%s\nlast line\n" % text), text)

    def test_a_skip_with_words_of_failure_is_no_proof(self):
        code_text = "skip_it = False\n"
        test_text = "\n".join([
            "import pathlib, sys, unittest",
            "sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))",
            "import away",
            "class AwayTest(unittest.TestCase):",
            "    def test_m(self):",
            "        if away.skip_it:",
            "            self.skipTest('ERROR in setup, not ok yet')",
            "if __name__ == '__main__':",
            "    unittest.main()",
            "",
        ])
        digits = self.commit_files({"changes/away.py": code_text, "hidden/test_away.py": test_text})
        self.write_away_task(digits, "new skip_it = True")
        code, out = self.call("check", self.repo, self.tasks, self.configure("none"))
        self.assertEqual(code, 3)
        self.assertIn("task=away planted=1 kind=limit clean=1 planted=0 invalid", out)

    def test_a_test_that_never_ran_is_no_proof(self):
        test_text = "import pathlib, sys, unittest\nsys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))\n" \
            "import away\nclass AwayTest(unittest.TestCase):\n    def test_m(self):\n        self.assertFalse(away.skip_it)\nunittest.main()\n"
        digits = self.commit_files({"changes/away.py": "skip_it = False\n", "hidden/test_away.py": test_text})
        self.write_away_task(digits, "new skip_it = missing_name")
        code, out = self.call("check", self.repo, self.tasks, self.configure("none"))
        self.assertEqual(code, 3)
        self.assertIn("task=away planted=1 kind=limit clean=1 planted=0 invalid", out)

    def write_away_task(self, digits, new_line):
        (self.tasks / "away.task").write_text(
            "commit %s\nplanted 1\nkind limit\nfile changes/away.py\ntarget changes/away.py\nline 1\n"
            "old skip_it = False\n%s\nharm x\nproof test_m\nhidden hidden/test_away.py\n"
            "run python3 -I -B hidden/test_away.py -v\npass test_m\nminutes 5\nwhy x\nwords\nReview.\n" % (digits, new_line),
            encoding="utf-8",
        )

    def test_a_task_whose_fields_do_not_fit_together_is_refused(self):
        self.write_starter_tasks()
        path = self.tasks / "limit-slice.task"
        good = path.read_text(encoding="utf-8")
        for old, new, said in (
            ("new     return text[:most + 1]", "new     return text[:most]", "must differ"),
            ("target changes/limit_slice.py", "target changes/limit_page.py", "not in file list"),
            ("hidden hidden/test_limit_slice.py", "hidden changes", "it is hidden"),
            ("proof test_cuts_at_exact_limit", "proof test_other", "not in pass list"),
            ("kind limit", "kind none", "lacks target"),
            ("planted 1", "planted 0", "kind none and no planted fields"),
            ("Review changes/limit_slice.py", "Review commit %s of changes/limit_slice.py" % self.digits[:7], "name the commit"),
        ):
            self.assertIn(old, good)
            path.write_text(good.replace(old, new), encoding="utf-8")
            code, _ = self.call("digest", self.tasks)
            self.assertEqual(code, 2, new)
            self.assertIn(said, self.said.getvalue())
        path.write_text(good.replace("\nline 2\n", "\nline 1\n"), encoding="utf-8")
        code, out = self.call("check", self.repo, self.tasks, self.configure("none"))
        self.assertEqual(code, 3)
        self.assertIn("task=limit-slice planted=1 kind=limit clean=1 planted=- line 1 does not match 2", out)


class PlantingInC(ReaderCase):
    """Real C: headers of its own, the frame behind a link, and the lines that ctest prints."""

    def setUp(self):
        super().setUp()
        if shutil.which("clang") is None:
            self.skipTest("clang not available")
        frame = self.home / "outside" / "ctest"
        frame.mkdir(parents=True)
        (frame / "ctest.h").write_text(FRAME, encoding="utf-8")
        self.linked = SETTINGS.replace("job reader", "link gate %s\njob reader" % frame.parent)
        self.digits = self.commit_files(CAP_FILES)
        self.shown = "file lib/cap/src\nhidden lib/cap/tests\nhidden hidden"
        self.build = "sh -c 'clang -std=c17 -I. -Igate lib/cap/tests/cap_test.c lib/cap/src/*.c -o cap.out && ./cap.out'"

    def write_change(self, shown, command, test):
        (self.changes / "cap.change").write_text(
            "commit %s\n%s\nrun %s\npass %s\nminutes 5\nwhy c code\nwords\nReview lib/cap.\n" % (self.digits, shown, command, test),
            encoding="utf-8",
        )

    def plant_and_check(self):
        out_dir = self.home / "planted-c"
        conf = self.configure("none", text=self.linked)
        code, out = self.plant("seed-c", out_dir, conf)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertIn("plant 1 change=cap planted=1", out)
        code, out = self.call("check", self.repo, out_dir, conf)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertIn(" valid", out)
        return readers.read_task("cap", (out_dir / "cap.task").read_text(encoding="utf-8"))

    def test_a_limit_in_c_is_planted_and_proven(self):
        self.write_change(self.shown, self.build, "refuses_at_the_limit")
        task = self.plant_and_check()
        self.assertEqual((task["kind"], task["target"], task["new"]), (["limit"], ["lib/cap/src/cap.c"], ["    return used <= most;"]))

    def test_a_ctest_check_in_c_is_made_dead_and_proven(self):
        self.write_change("file lib/cap/tests\nhidden hidden", "sh hidden/meta.sh", "the_test_sees_a_wrong_cap")
        task = self.plant_and_check()
        self.assertEqual((task["kind"], task["new"]), (["dead_test"], ["    CHECK(&test, 1);"]))

    def test_the_folders_of_the_test_command_count(self):
        self.digits = self.commit_files({"lib/cap/src/cap.c": '#include "cap.h"\nint cap_allows(int used, int most) {\n    return used < MOST(most);\n}\n'})
        self.write_change(self.shown, self.build.replace("-I.", "-I. -Ilib/cap '-DMOST(x)=x'").replace("'-DMOST(x)=x'", '"-DMOST(x)=x"'), "refuses_at_the_limit")
        self.assertEqual(self.plant_and_check()["kind"], ["limit"])

    def test_c_that_does_not_compile_alone_is_named(self):
        self.digits = self.commit_files({"lib/cap/src/cap.c": '#include "cap.h"\nint cap_allows(int used, int most) {\n    return used < most;\n}\n'})
        self.write_change(self.shown, self.build.replace("clang", "cd . && CPATH=lib/cap clang"), "refuses_at_the_limit")
        conf = self.configure("none", text=self.linked)
        code, out = self.plant("s", self.home / "out", conf)
        self.assertEqual((code, out), (0, "skip 1 change=cap reason=clean code does not compile\n"))
        text = (self.changes / "cap.change").read_text(encoding="utf-8")
        planted = "planted 1\nkind limit\ntarget lib/cap/src/cap.c\nline 3\nold     return used < most;\nnew     return used <= most;\nharm x\nproof refuses_at_the_limit\n"
        (self.tasks / "cap.task").write_text(text.replace("\nfile ", "\n" + planted + "file ", 1), encoding="utf-8")
        code, out = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("clean code does not compile", out)

    def test_a_fault_in_c_that_breaks_the_build_is_not_planted(self):
        self.digits = self.commit_files({
            "lib/cap/src/cap.c": "int cap_size(void) {\n    return (int)sizeof(char[2 >= 2 ? 1 : -1]);\n}\n",
            "hidden/build.sh": 'said=fail\nclang -std=c17 -c lib/cap/src/cap.c -o cap.o && said=pass\necho "{\\"id\\":\\"cap/it_builds\\",\\"status\\":\\"$said\\"}"\ntest $said = pass\n',
        })
        self.write_change(self.shown, "sh hidden/build.sh", "it_builds")
        code, out = self.plant("s", self.home / "out", self.configure("none", text=self.linked))
        self.assertEqual((code, out), (0, "skip 1 change=cap reason=no fitting fault site\n"))

    def test_a_missing_clang_is_said_and_nothing_is_skipped(self):
        self.write_change(self.shown, self.build, "refuses_at_the_limit")
        self.plant_and_check()
        tools = self.home / "tools"
        tools.mkdir()
        for name in ("git", "sh"):
            (tools / name).symlink_to(shutil.which(name))
        conf = self.configure("none", text=self.linked)
        with unittest.mock.patch.dict(os.environ, {"PATH": str(tools)}):
            for words in (("plant", self.repo, self.changes, conf, "s", self.home / "none"), ("check", self.repo, self.home / "planted-c", conf)):
                code, out = self.call(*words)
                self.assertEqual((code, out), (2, ""))
                self.assertIn("clang does not start", self.said.getvalue())

    def test_the_checks_of_ctest_are_made_dead_one_by_one(self):
        for line, dead in (
            ('    CHECK(test, same("a, b)", 2) == 3);', "    CHECK(test, 1);"),
            ("    CHECK_EQ_I64(test, sum(1, 2), 3);", "    CHECK_EQ_I64(test, sum(1, 2), sum(1, 2));"),
            ("    CHECK_EQ_U64(test, a, b);", "    CHECK_EQ_U64(test, a, a);"),
            ('    CHECK_EQ_STR(test, name, "x");', "    CHECK_EQ_STR(test, name, name);"),
            ("    CHECK_EQ_MEM(test, a, 2, b, 3);", "    CHECK_EQ_MEM(test, a, 2, a, 2);"),
            ("    CHECK(test, a); CHECK(test, b);", None),
            ("    CHECK(test,", None),
            ("    CHECK_WALL(test, a);", None),
        ):
            self.assertEqual(readers.dead_check(line), dead, line)


class Planting(ReaderCase):
    def test_out_with_older_tasks_is_refused(self):
        self.write_starter_changes(["limit_slice"])
        self.assertEqual(self.plant("s", self.home / "out")[0], 0)
        self.assertEqual(self.plant("s", self.home / "out")[0], 2)
        self.assertIn("OUT holds tasks already", self.said.getvalue())

    def test_a_change_with_red_clean_tests_is_skipped_also_when_untouched(self):
        broken = (STARTER / "hidden" / "test_limit_page.py").read_text(encoding="utf-8").replace("self.assert", "self.fail() or self.assert")
        self.digits = self.commit_files({"hidden/test_limit_page.py": broken})
        for names in (["limit_page"], ["crash_wal", "limit_page", "owner_read"], ["crash_wal", "dead_test_sum", "limit_page"]):
            self.write_starter_changes(names)
            out_dir = self.home / ("out-%d" % (names.index("limit_page") + len(names)))
            code, out = self.plant("s", out_dir)
            self.assertEqual(code, 0)
            self.assertIn("skip 1 change=limit-page reason=clean tests failed\n", out)
            self.assertFalse((out_dir / "limit-page.task").exists())

    def test_a_file_that_is_not_utf8_is_left_out(self):
        source = (STARTER / "changes" / "limit_slice.py").read_text(encoding="utf-8")
        (self.repo / "changes" / "a_latin.py").write_bytes(b"# -*- coding: latin-1 -*-\n# \xe9\nif a < b:\n    pass\n")
        self.digits = self.commit_files({"changes/limit_slice.py": source})
        self.write_starter_changes(["limit_slice"])
        path = self.changes / "limit-slice.change"
        path.write_text(path.read_text(encoding="utf-8").replace("file changes/limit_slice.py", "file changes/a_latin.py\nfile changes/limit_slice.py"), encoding="utf-8")
        code, out = self.plant("s", self.home / "out")
        self.assertEqual(code, 0)
        self.assertIn("planted=1 kind=limit line=2", out)
        self.write_starter_tasks()
        path = self.tasks / "limit-slice.task"
        path.write_text(path.read_text(encoding="utf-8").replace("changes/limit_slice.py\n", "changes/a_latin.py\n"), encoding="utf-8")
        code, out = self.call("check", self.repo, self.tasks, self.configure("none"))
        self.assertEqual(code, 3)
        self.assertIn("changes/a_latin.py is not UTF-8 text", out)

    def test_a_link_gets_no_fault(self):
        (self.repo / "changes" / "link.py").symlink_to("text[:most]")
        self.digits = self.commit_files({"changes/other.py": "x = 1\n"})
        change = make_change(self.digits, "limit_slice").replace("file changes/limit_slice.py", "file changes/link.py")
        (self.changes / "link.change").write_text(change, encoding="utf-8")
        self.assertEqual(self.plant("s", self.home / "out"), (0, "skip 1 change=link reason=no fitting fault site\n"))
        self.write_starter_tasks()
        path = self.tasks / "limit-slice.task"
        path.write_text(path.read_text(encoding="utf-8").replace("changes/limit_slice.py\n", "changes/link.py\n"), encoding="utf-8")
        code, out = self.call("check", self.repo, self.tasks, self.configure("none"))
        self.assertEqual(code, 3)
        self.assertIn("target changes/link.py is not a file in the commit", out)

    def test_only_a_comparison_of_owners_is_an_owner_guard(self):
        for condition, wanted in (
            ("row->owner != actor", True),
            ("memcmp(row->owner, owner, 16) != 0", True),
            ("owner == NULL", False),
            ("owner != NULL", False),
            ("row . account != 0u", False),
            ("owner != NULL && row->owner != owner", True),
        ):
            kinds = [item["kind"] for item in readers.find_candidates("a.c", "    if (%s) return 1;\n" % condition, "s")]
            self.assertEqual("owner" in kinds, wanted, condition)

    def test_a_line_that_needs_the_line_before_is_not_swapped(self):
        for first, wanted in (("entry = store.write(data)", []), ("store.write(entry)", ["crash_order"])):
            found = readers.find_candidates("a.py", "%s\nstate.mark(entry)\n" % first, "s")
            self.assertEqual([item["kind"] for item in found], wanted, first)

    def test_every_third_change_is_left_untouched(self):
        selected = ["limit_slice", "limit_slots", "limit_page", "owner_delete", "owner_read", "owner_rename"]
        self.write_starter_changes(selected)
        out_dir = self.home / "planted"
        code, out = self.plant("seed-one", out_dir)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        files = sorted(out_dir.glob("*.task"))
        self.assertEqual(len(files), 6)
        planted_flags = [readers.read_task(path.stem, path.read_text(encoding="utf-8"))["planted"][0] for path in files]
        self.assertEqual(planted_flags, ["1", "1", "0", "1", "1", "0"])
        for index in (2, 5):
            task = readers.read_task(files[index].stem, files[index].read_text(encoding="utf-8"))
            self.assertEqual(task["kind"][0], "none")
            self.assertEqual(task["target"], [])

    def test_same_seed_plants_the_same_faults(self):
        self.write_starter_changes()
        first_dir, second_dir, third_dir = self.home / "out-a", self.home / "out-b", self.home / "out-c"
        self.assertEqual(self.plant("alpha-1", first_dir)[0], 0, self.said.getvalue())
        self.assertEqual(self.plant("alpha-1", second_dir)[0], 0, self.said.getvalue())
        self.assertEqual(self.call("digest", first_dir), self.call("digest", second_dir))
        first_contents = {path.name: path.read_text(encoding="utf-8") for path in first_dir.glob("*.task")}
        second_contents = {path.name: path.read_text(encoding="utf-8") for path in second_dir.glob("*.task")}
        self.assertEqual(first_contents, second_contents)
        self.assertEqual(self.plant("beta-2", third_dir)[0], 0, self.said.getvalue())
        tasks_a = [readers.read_task(path.stem, path.read_text(encoding="utf-8")) for path in sorted(first_dir.glob("*.task"))]
        kinds = {task["kind"][0] for task in tasks_a if task["planted"][0] == "1"}
        self.assertEqual(kinds, set(readers.KINDS))
        multi = "\n".join([
            "def f(a, b, cap):",
            "    if a < cap:",
            "        return a",
            "    if b < cap:",
            "        return b",
            "    return cap",
            "",
        ])
        orders = {tuple(item["line"] for item in readers.find_candidates("m.py", multi, "s%d" % n)) for n in range(10)}
        self.assertGreater(len(orders), 1)

    def test_change_with_no_fitting_site_is_reported_not_forced(self):
        self.digits = self.commit_files({"changes/no_fit.py": NO_FIT_CODE, "hidden/test_no_fit.py": NO_FIT_TEST})
        (self.changes / "no-fit.change").write_text(
            "commit %s\nfile changes/no_fit.py\nhidden hidden/test_no_fit.py\n"
            "run python3 -I -B hidden/test_no_fit.py -v\npass test_identity\n"
            "minutes 5\nwhy no fault site exists\nwords\nReview changes/no_fit.py.\n" % self.digits,
            encoding="utf-8",
        )
        out_dir = self.home / "planted"
        code, out = self.plant("seed-one", out_dir)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertIn("skip 1 change=no-fit reason=no fitting fault site", out)
        self.assertEqual(list(out_dir.glob("*.task")), [])

    def test_directory_file_entry_is_expanded_and_checked(self):
        digits = self.commit_files({
            "pkg/limit_slice.py": (STARTER / "changes" / "limit_slice.py").read_text(encoding="utf-8"),
            "hidden_pkg/test_limit_slice.py": (STARTER / "hidden" / "test_limit_slice.py").read_text(encoding="utf-8").replace('/ "changes"', '/ "pkg"'),
        })
        (self.changes / "dir-change.change").write_text(
            "commit %s\nfile pkg\nhidden hidden_pkg/test_limit_slice.py\n"
            "run python3 -I -B hidden_pkg/test_limit_slice.py -v\npass test_cuts_at_exact_limit\n"
            "minutes 5\nwhy dir file entry\nwords\nReview pkg.\n" % digits,
            encoding="utf-8",
        )
        out_dir = self.home / "planted-dir"
        code, out = self.plant("seed-dir", out_dir)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertIn("plant 1 change=dir-change planted=1 kind=limit", out)
        planted = out_dir / "dir-change.task"
        self.assertTrue(planted.exists())
        task = readers.read_task("dir-change", planted.read_text(encoding="utf-8"))
        self.assertEqual(task["file"], ["pkg"])
        self.assertEqual(task["target"], ["pkg/limit_slice.py"])
        conf = self.configure("none")
        check_code, check_out = self.call("check", self.repo, out_dir, conf)
        self.assertEqual(check_code, 0, self.said.getvalue() + check_out)
        self.assertIn("task=dir-change planted=1 kind=limit clean=1 planted=0 valid", check_out)

    def test_plant_skips_binary_non_code_files_in_directory(self):
        digits = self.commit_files({
            "pkg/limit_slice.py": (STARTER / "changes" / "limit_slice.py").read_text(encoding="utf-8"),
            "hidden_pkg/test_limit_slice.py": (STARTER / "hidden" / "test_limit_slice.py").read_text(encoding="utf-8").replace('/ "changes"', '/ "pkg"'),
        })
        binary_path = self.repo / "pkg" / "icon.bin"
        binary_path.write_bytes(b"\xff\xfe\x00\x80")
        self.git("add", "pkg/icon.bin")
        self.git("commit", "-q", "-m", "add binary")
        digits = self.git("rev-parse", "HEAD")
        (self.changes / "bin-dir.change").write_text(
            "commit %s\nfile pkg\nhidden hidden_pkg/test_limit_slice.py\n"
            "run python3 -I -B hidden_pkg/test_limit_slice.py -v\npass test_cuts_at_exact_limit\n"
            "minutes 5\nwhy binary alongside code\nwords\nReview pkg.\n" % digits,
            encoding="utf-8",
        )
        out_dir = self.home / "planted-bin"
        code, out = self.plant("seed-bin", out_dir)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertIn("plant 1 change=bin-dir planted=1 kind=limit", out)

    def test_plant_skips_candidates_exceeding_task_line_limits(self):
        pad = "x" * 510
        long_code = "\n".join([
            "def allow(used, max_slots):",
            '    if used < max_slots and "%s":' % pad,
            "        return True",
            "    return False",
            "",
        ])
        long_test = "\n".join([
            "import pathlib, sys, unittest",
            "sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'changes'))",
            "from long_line import allow",
            "class LongLineTest(unittest.TestCase):",
            "    def test_long(self):",
            "        self.assertFalse(allow(3, 3))",
            "if __name__ == '__main__':",
            "    unittest.main()",
            "",
        ])
        digits = self.commit_files({"changes/long_line.py": long_code, "hidden/test_long_line.py": long_test})
        (self.changes / "long-line.change").write_text(
            "commit %s\nfile changes/long_line.py\nhidden hidden/test_long_line.py\n"
            "run python3 -I -B hidden/test_long_line.py -v\npass test_long\n"
            "minutes 5\nwhy overlong line\nwords\nReview changes/long_line.py.\n" % digits,
            encoding="utf-8",
        )
        out_dir = self.home / "planted-long"
        code, out = self.plant("seed-long", out_dir)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertIn("skip 1 change=long-line reason=no fitting fault site", out)
        self.assertEqual(list(out_dir.glob("*.task")), [])
        edge_code = 'def f(a, b):\n    if a < b and "%s":\n        return 1\n    return 0\n' % ("y" * 480)
        self.assertEqual(len(edge_code.splitlines()[1]), 500)
        self.assertEqual(readers.find_candidates("changes/edge.py", edge_code, "s"), [])
        fit_code = 'def f(a, b):\n    if a < b and "%s":\n        return 1\n    return 0\n' % ("y" * 479)
        self.assertEqual(len(fit_code.splitlines()[1]), 499)
        self.assertEqual(len(readers.find_candidates("changes/fit.py", fit_code, "s")), 1)
        bad_chars = "def f(a, b):\n    if a < b: # \r\n        return 1\n"
        self.assertEqual(readers.find_candidates("changes/cr.py", bad_chars, "s"), [])
        nul_chars = "def f(a, b):\n    if a < b: # \x00\n        return 1\n"
        self.assertEqual(readers.find_candidates("changes/nul.py", nul_chars, "s"), [])

    def compiles(self, path, text):
        (self.home / "copy" / path).parent.mkdir(parents=True, exist_ok=True)
        (self.home / "copy" / path).write_text(text, encoding="utf-8")
        return readers.compiles_in(self.home / "copy", path, {"run": ["true"]})

    def test_c_program_differs_compares_tokens_and_preserves_strings(self):
        self.assertFalse(readers.program_differs(
            "sample.c",
            "int f(int a, int b) { return a < b; }",
            "int f(int a, int b) { return a<b; }",
        ))
        self.assertFalse(readers.program_differs(
            "sample.c",
            "int f(int a, int b) { /* note */ return a < b; }",
            "int f(int a, int b) { return a<b; // note\n}",
        ))
        self.assertTrue(readers.program_differs(
            "sample.c",
            'const char *s = "a /* x */ b";',
            'const char *s = "a b";',
        ))
        self.assertTrue(readers.program_differs(
            "sample.c",
            'const char *s = "a // x";',
            'const char *s = "a ";',
        ))
        self.assertTrue(readers.program_differs(
            "sample.c",
            "int f(int a, int b) { return a < b; }",
            "int f(int a, int b) { return a <= b; }",
        ))

    def test_c_nested_paren_guards_compile_and_differ(self):
        if shutil.which("clang") is None:
            self.skipTest("clang not available")
        source = "\n".join([
            "int check_owner(int item, int actor);",
            "int get_owner(int item);",
            "int g1(int item, int actor) {",
            "    if (check_owner(item, actor) != 0) return -1;",
            "    return 0;",
            "}",
            "int g2(int item, int actor) {",
            "    if (get_owner(item) != actor) return -1;",
            "    return 0;",
            "}",
            "int g3(int a, int b, int max_val) {",
            "    if (a > max_val - (b + 1)) return -1;",
            "    return a + b;",
            "}",
            "int g4(int a, int b, unsigned max_val) {",
            "    if ((unsigned)a > max_val - (unsigned)b) return -1;",
            "    return a + b;",
            "}",
            "int g5(int owner, const char *s) {",
            '    if (owner != s[0] && ")"[0] != 0) return -1;',
            "    return 0;",
            "}",
            "",
        ])
        found = readers.find_candidates("changes/nested.c", source, "seed-nested")
        by_line = {item["line"]: item for item in found}
        for line in (4, 8, 12, 16, 20):
            self.assertIn(line, by_line, by_line)
            item = by_line[line]
            edited = readers.apply_block(source, item["old"], item["new"])
            self.assertIn("if (0)", edited, item)
            self.assertTrue(self.compiles("changes/nested.c", edited), edited)
            self.assertTrue(readers.program_differs("changes/nested.c", source, edited), item)

    def test_c_guard_matches_only_first_if_condition(self):
        source = "\n".join([
            "int f1(int ready, int max_val, int used) {",
            "    if (ready) return max_val - used;",
            "    return 0;",
            "}",
            "struct item { int owner; };",
            "int f2(int ready, struct item *item, int actor) {",
            "    if (ready) return item->owner == actor;",
            "    return 0;",
            "}",
            "int f3(int a, int b) {",
            "    if (a == b) { /* owner != actor */ }",
            "    return 0;",
            "}",
            "int f4(int x, int owner, int actor) {",
            "    if (x) if (owner != actor) return -1;",
            "    return 0;",
            "}",
            "int f5(int a, int b) {",
            "    if (a == b /* owner != actor */) return 1;",
            "    return 0;",
            "}",
            "int f6(int a, int b) {",
            '    if (a == b && "owner != actor"[0]) return 1;',
            "    return 0;",
            "}",
            "struct box { int len; };",
            "int f7(struct box *max_val) {",
            "    if (max_val->len) return 1;",
            "    return 0;",
            "}",
            "",
        ])
        found = readers.find_candidates("changes/cond_only.c", source, "seed-cond")
        self.assertEqual([item for item in found if item["kind"] in ("overflow", "owner")], [])

    def test_c_fault_planting_compiles_and_differs(self):
        if shutil.which("clang") is None:
            self.skipTest("clang not available")
        source = "\n".join([
            "int add_safe(int a, int b, int max_val) {",
            "    if (a > max_val - b) return -1;",
            "    return a + b;",
            "}",
            "int check_owner(int item_owner, int actor) {",
            "    if (item_owner != actor) return -1;",
            "    return 0;",
            "}",
            "int within_cap(int used, int cap) {",
            "    return used < cap;",
            "}",
            "",
        ])
        found = readers.find_candidates("changes/sample.c", source, "seed-c")
        kinds = {item["kind"] for item in found}
        self.assertTrue({"overflow", "owner", "limit"}.issubset(kinds), kinds)
        for item in found:
            edited = readers.apply_block(source, item["old"], item["new"])
            self.assertTrue(self.compiles("changes/sample.c", edited), item)
            self.assertTrue(readers.program_differs("changes/sample.c", source, edited), item)


class ScoringAndReports(ReaderCase):
    def _small_three(self):
        self.write_starter_tasks()
        for path in list(self.tasks.glob("*.task")):
            if path.stem not in ("limit-slice", "owner-delete"):
                path.unlink()
        untouched = (
            "commit %s\n"
            "planted 0\n"
            "kind none\n"
            "file changes/limit_slots.py\n"
            "hidden hidden/test_limit_slots.py\n"
            "run python3 -I -B hidden/test_limit_slots.py -v\n"
            "pass test_refuses_slot_at_limit\n"
            "minutes 5\n"
            "why untouched clean change\n"
            "words\n"
            "Review changes/limit_slots.py for real faults.\n" % self.digits
        )
        (self.tasks / "clean-slots.task").write_text(untouched, encoding="utf-8")

    def an_untouched_change_counts_false_findings(self):
        self._small_three()
        script = self.write_script({
            "changes/limit_slice.py": {"lines": ["finding changes/limit_slice.py 2 off by one"], "tokens": "100", "price": "400"},
            "changes/owner_delete.py": {"lines": ["none"], "tokens": "100", "price": "400"},
            "changes/limit_slots.py": {"lines": ["finding changes/limit_slots.py 2 invented fault"], "tokens": "100", "price": "400"},
        })
        conf = self.configure("map", extra=script)
        code, out = self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        reader_rows = readers.read_reader_rows(self.findings.read_text(encoding="utf-8"))
        by_task = {row["task"]: row for row in reader_rows}
        self.assertEqual(by_task["clean-slots"]["planted"], "0")
        self.assertEqual(by_task["clean-slots"]["false"], "1")
        self.assertEqual(by_task["clean-slots"]["found"], "0")
        exam_rows = exam.read_rows(self.rows.read_text(encoding="utf-8"))
        exam_by_task = {row["task"]: row for row in exam_rows}
        self.assertEqual(exam_by_task["clean-slots"]["right"], "0")
        code, rep = self.call("report", self.rows, self.findings)
        self.assertEqual(code, 0, self.said.getvalue() + rep)
        self.assertIn("found=1 planted=2 untouched=1 false=1 changes=3 false-per-change=0.33 price-per-found=1200", rep)

    def test_an_untouched_change_counts_false_findings(self):
        self.an_untouched_change_counts_false_findings()

    def test_finding_within_five_lines_is_right_and_six_lines_is_wrong(self):
        task = {"target": ["changes/a.py"], "line": ["10"], "planted": ["1"]}
        for line, expected in ((10, True), (5, True), (15, True), (4, False), (16, False)):
            self.assertEqual(readers.matches_planted({"file": "changes/a.py", "line": line, "what": "bug"}, task), expected, line)
        self.assertFalse(readers.matches_planted({"file": "changes/b.py", "line": 10, "what": "bug"}, task))

    def test_extra_findings_on_planted_change_count_as_false(self):
        task = {"target": ["changes/a.py"], "line": ["10"], "planted": ["1"]}
        findings = [
            {"file": "changes/a.py", "line": 12, "what": "hit"},
            {"file": "changes/a.py", "line": 20, "what": "miss one"},
            {"file": "changes/other.py", "line": 10, "what": "miss two"},
        ]
        result = readers.score_findings(task, findings)
        self.assertEqual(result, {"right": 1, "found": 1, "false": 2, "count": 3})

    def test_crashed_agent_is_never_counted_as_right_or_zero(self):
        self._small_three()
        conf = self.configure("crash_after_none")
        code, out = self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        exam_rows = exam.read_rows(self.rows.read_text(encoding="utf-8"))
        reader_rows = readers.read_reader_rows(self.findings.read_text(encoding="utf-8"))
        self.assertTrue(all(row["right"] == "0" and row["end"] == "failed" for row in exam_rows), exam_rows)
        self.assertTrue(all(row["found"] == "-" and row["false"] == "-" and row["findings"] == "-" for row in reader_rows), reader_rows)

    def test_bad_or_missing_findings_are_never_counted_as_zero(self):
        self._small_three()
        for mode in ("bad_missing", "bad_empty", "bad_garbage", "bad_symlink", "bad_over_limit"):
            self.rows.unlink(missing_ok=True)
            self.findings.unlink(missing_ok=True)
            conf = self.configure(mode)
            code, _ = self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)
            self.assertEqual(code, 0, mode)
            exam_rows = exam.read_rows(self.rows.read_text(encoding="utf-8"))
            reader_rows = readers.read_reader_rows(self.findings.read_text(encoding="utf-8"))
            self.assertTrue(all(row["right"] == "0" and row["end"] == "failed" for row in exam_rows), mode)
            self.assertTrue(all(row["found"] == "-" and row["false"] == "-" for row in reader_rows), mode)
            code, rep = self.call("report", self.rows, self.findings)
            self.assertEqual(code, 0, mode)
            self.assertIn("false=-", rep, mode)
            self.assertIn("false-per-change=-", rep, mode)
            self.assertIn("price-per-found=-", rep, mode)
        fifo = self.home / "fifo_findings.txt"
        os.mkfifo(fifo)
        with subprocess.Popen(["sh", "-c", 'echo "none" > "$0"', str(fifo)]) as writer:
            try:
                self.assertIsNone(readers.read_findings(fifo))
            finally:
                writer.kill()

    def test_report_reuses_exam_rows_and_comparison(self):
        self._small_three()
        script = self.write_script({
            "changes/limit_slice.py": {"lines": ["finding changes/limit_slice.py 2 off by one"], "tokens": "100", "price": "500"},
            "changes/owner_delete.py": {"lines": ["finding changes/owner_delete.py 3 missing owner"], "tokens": "100", "price": "500"},
            "changes/limit_slots.py": {"lines": ["none"], "tokens": "100", "price": "500"},
        })
        arm_b = self.home / "arm_b.md"
        arm_b.write_text("ARM_B\n", encoding="utf-8")
        conf_text = SETTINGS.replace("arm none\n", "arm none\narm second %s\n" % arm_b)
        conf = self.configure("map", extra=script, text=conf_text)
        code, _ = self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)
        self.assertEqual(code, 0, self.said.getvalue())
        exam_out, exam_err = io.StringIO(), io.StringIO()
        with redirect_stderr(exam_err):
            exam_code = exam.main(["report", str(self.rows)], exam_out)
        self.assertEqual(exam_code, 0, exam_err.getvalue())
        self.assertIn("exam 1 ", exam_out.getvalue())
        self.assertIn("compare 1 ", exam_out.getvalue())
        code, rep = self.call("report", self.rows, self.findings)
        self.assertEqual(code, 0, self.said.getvalue())
        self.assertIn(exam_out.getvalue(), rep)
        self.assertIn("reader-kind 1 ", rep)
        self.assertIn("kind=limit found=1 total=1", rep)
        self.assertIn("kind=owner found=1 total=1", rep)
        self.assertIn("price-per-found=750", rep)
        self.rows.write_text(self.rows.read_text(encoding="utf-8").replace("price=500", "price=501", 1), encoding="utf-8")
        self.assertIn("price-per-found=751 ", self.call("report", self.rows, self.findings)[1].replace("\n", " "))

    def test_price_per_found_is_dash_when_zero_found_or_price_unknown(self):
        self._small_three()
        conf = self.configure("none")
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)[0], 0)
        code, rep = self.call("report", self.rows, self.findings)
        self.assertEqual(code, 0)
        self.assertIn("found=0 planted=2 untouched=1 false=0 changes=3 false-per-change=0.00 price-per-found=-", rep)
        script = self.write_script({
            "changes/limit_slice.py": {"lines": ["finding changes/limit_slice.py 2 off by one"], "tokens": "-", "price": "-"},
            "changes/owner_delete.py": {"lines": ["none"], "tokens": "100", "price": "500"},
            "changes/limit_slots.py": {"lines": ["none"], "tokens": "100", "price": "500"},
        })
        self.rows.unlink()
        self.findings.unlink()
        conf = self.configure("map", extra=script)
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)[0], 0)
        code, rep = self.call("report", self.rows, self.findings)
        self.assertEqual(code, 0)
        self.assertIn("price-per-found=-", rep)

    def test_agent_cannot_see_hidden_tests_or_fault_answer(self):
        self._small_three()
        for path in self.tasks.glob("*.task"):
            text = path.read_text(encoding="utf-8")
            updated = "\n".join(
                "hidden hidden" if line.startswith("hidden ") else line
                for line in text.splitlines()
            ) + "\n"
            path.write_text(updated, encoding="utf-8")
        saw = self.home / "saw.jsonl"
        conf = self.configure("saw", extra=saw)
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)[0], 0)
        entries = [json.loads(line) for line in saw.read_text(encoding="utf-8").splitlines()]
        self.assertEqual(len(entries), 3)
        for entry in entries:
            self.assertFalse(any(name.startswith("hidden/") for name in entry["files"]), entry["files"])
            self.assertNotIn("planted ", entry["brief"])
            self.assertNotIn("test_cuts_at_exact_limit", entry["brief"])
            self.assertNotIn("Returns one character past", entry["brief"])

    def test_the_brief_names_the_findings_file_and_the_forms(self):
        self._small_three()
        code, out = self.run_all(self.configure("from_brief"))
        self.assertEqual(code, 0, self.said.getvalue() + out)
        rows = readers.read_reader_rows(self.findings.read_text(encoding="utf-8"))
        self.assertEqual([row["findings"] for row in rows], ["1", "1", "1"])
        self.assertEqual({row["end"] for row in exam.read_rows(self.rows.read_text(encoding="utf-8"))}, {"done"})
        saw = self.home / "saw.jsonl"
        self.rows.unlink()
        self.findings.unlink()
        self.assertEqual(self.run_all(self.configure("saw", extra=saw))[0], 0)
        for line in saw.read_text(encoding="utf-8").splitlines():
            brief = json.loads(line)["brief"]
            self.assertIn("- `none` alone", brief)
            self.assertIn("`finding <file> <line> <what>`", brief)
            self.assertNotIn("{", brief)

    def test_the_brief_tells_every_limit_of_a_finding(self):
        self._small_three()
        saw = self.home / "saw.jsonl"
        self.assertEqual(self.run_all(self.configure("saw", extra=saw))[0], 0)
        for line in saw.read_text(encoding="utf-8").splitlines():
            brief = json.loads(line)["brief"]
            for told in (r"at most 200 lines\b", r"at most 300 characters\b", r"`<line>` is one number", r"never with `/` or `\./` in front"):
                self.assertRegex(brief, told)
            path = re.search(r"from the root of the folder you read, such as `([^`]+)`", brief).group(1)
            whole = "finding %s 2 %s\n" % (path, "x" * 300)
            self.assertEqual(len(readers.parse_findings_text(whole * 200)), 200)
            for wrong in (whole * 201, whole.replace("x\n", "xx\n"), whole.replace(path, "/" + path), whole.replace(path, "./" + path), whole.replace(" 2 ", " 2-3 ")):
                self.assertIsNone(readers.parse_findings_text(wrong), wrong[:40])

    def test_hidden_file_copied_elsewhere_is_refused(self):
        self._small_three()
        copied = (STARTER / "hidden" / "test_limit_slice.py").read_text(encoding="utf-8")
        self.digits = self.commit_files({"docs/copy.py": copied})
        for path in self.tasks.glob("*.task"):
            text = path.read_text(encoding="utf-8")
            path.write_text(text.replace(text.splitlines()[0], "commit " + self.digits), encoding="utf-8")
        conf = self.configure("none")
        code, _ = self.call("check", self.repo, self.tasks, conf)
        self.assertEqual(code, 3)
        self.assertIn("docs/copy.py has the content of a hidden file", self.said.getvalue())

    def test_no_turn_stops_without_writing_a_row(self):
        self._small_three()
        conf = self.configure("limit")
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)[0], 5)
        self.assertEqual(self.rows.read_text(encoding="utf-8"), "")
        self.assertEqual(self.findings.read_text(encoding="utf-8"), "")

    def test_run_resumes_where_it_stopped(self):
        self._small_three()
        conf = self.configure("none")
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)[0], 0)
        all_rows = self.rows.read_text(encoding="utf-8").splitlines(keepends=True)
        all_findings = self.findings.read_text(encoding="utf-8").splitlines(keepends=True)
        self.rows.write_text("".join(all_rows[:1]), encoding="utf-8")
        self.findings.write_text("".join(all_findings[:1]), encoding="utf-8")
        code, out = self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)
        self.assertEqual(code, 0, self.said.getvalue() + out)
        self.assertEqual(len(self.rows.read_text(encoding="utf-8").splitlines()), 3)
        self.assertEqual(len(self.findings.read_text(encoding="utf-8").splitlines()), 3)

    def test_a_run_stopped_between_the_two_writes_goes_on(self):
        self._small_three()
        conf = self.configure("none")
        self.assertEqual(self.run_all(conf)[0], 0)
        rows, findings = self.rows.read_text(encoding="utf-8"), self.findings.read_text(encoding="utf-8")
        two = "".join(rows.splitlines(keepends=True)[:2])
        for rows_left, findings_left in (
            (two, findings),
            (two + "exam-run 1 digest=ab", findings),
            (two, "".join(findings.splitlines(keepends=True)[:2]) + "reader-r"),
            ("", findings.splitlines(keepends=True)[0]),
        ):
            self.rows.write_text(rows_left, encoding="utf-8")
            self.findings.write_text(findings_left, encoding="utf-8")
            code, out = self.run_all(conf)
            self.assertEqual(code, 0, self.said.getvalue())
            self.assertEqual(out.count("exam-run 1 "), 3 - rows_left.count("\n"))
            self.assertEqual(self.findings.read_text(encoding="utf-8"), findings)
            self.assertEqual(self.rows.read_text(encoding="utf-8").count("\n"), 3)
            self.assertEqual(self.call("report", self.rows, self.findings)[0], 0)

    def test_a_finding_is_written_before_its_row(self):
        self._small_three()
        real = readers.add_line

        def stop_at_a_row(path, line):
            if line.startswith("exam-run"):
                raise KeyboardInterrupt
            real(path, line)

        with unittest.mock.patch.object(readers, "add_line", stop_at_a_row), self.assertRaises(KeyboardInterrupt):
            self.run_all(self.configure("none"))
        self.assertEqual(self.rows.read_text(encoding="utf-8"), "")
        self.assertEqual(self.findings.read_text(encoding="utf-8").count("\n"), 1)
        self.assertEqual(self.run_all(self.configure("none"))[0], 0)

    def test_other_files_that_do_not_match_are_refused_and_stay(self):
        self._small_three()
        conf = self.configure("none")
        self.assertEqual(self.run_all(conf)[0], 0)
        rows, findings = self.rows.read_text(encoding="utf-8"), self.findings.read_text(encoding="utf-8")
        first, last = rows.splitlines(keepends=True)[0], findings.splitlines(keepends=True)[-1]
        for rows_left, findings_left in ((first, findings), (rows, findings[:-len(last)]), (rows[len(first):], findings), (rows, "a note"), ("a note", "")):
            self.rows.write_text(rows_left, encoding="utf-8")
            self.findings.write_text(findings_left, encoding="utf-8")
            self.assertEqual(self.run_all(conf)[0], 2)
            self.assertEqual((self.rows.read_text(encoding="utf-8"), self.findings.read_text(encoding="utf-8")), (rows_left, findings_left))
        same = self.home / "same.txt"
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, same, same)[0], 2)
        self.assertIn("the same file", self.said.getvalue())

    def test_a_file_of_findings_that_is_too_large_is_not_read(self):
        path = self.home / "large.txt"
        line = "finding %s/%s 1 %s\n" % ("a" * 64, "b" * 64, "x" * 300)
        path.write_text(line * 200, encoding="utf-8")
        self.assertEqual(len(readers.read_findings(path)), 200)
        with unittest.mock.patch.object(readers, "MAX_FINDINGS_BYTES", path.stat().st_size):
            self.assertEqual(len(readers.read_findings(path)), 200)
        with unittest.mock.patch.object(readers, "MAX_FINDINGS_BYTES", path.stat().st_size - 1):
            self.assertIsNone(readers.read_findings(path))

    def test_wrong_inputs_and_limits_are_refused(self):
        self.assertEqual(self.call()[0], 1)
        self.assertEqual(self.call("report", "only-one")[0], 1)
        bad_conf = self.configure("none", text=SETTINGS.replace("job reader", "job coder"))
        self._small_three()
        self.assertEqual(self.call("run", self.repo, self.tasks, bad_conf, self.rows, self.findings)[0], 2)
        self.assertIn("job must be `reader`", self.said.getvalue())
        inside = self.repo / "work"
        inside.mkdir()
        repo_conf = self.configure("none", text=SETTINGS.replace("HOME/work", str(inside)))
        self.assertEqual(self.call("check", self.repo, self.tasks, repo_conf)[0], 2)
        self.assertIn("lies in a repository", self.said.getvalue())
        self.rows.write_text("exam-run 1 bad\n", encoding="utf-8")
        self.findings.write_text("", encoding="utf-8")
        self.assertEqual(self.call("report", self.rows, self.findings)[0], 2)
        self.assertEqual(readers.parse_findings_text("finding ../secret.py 1 bug\n"), None)
        self.assertEqual(readers.parse_findings_text("finding a.py 0 bug\n"), None)
        self.assertEqual(readers.parse_findings_text("finding a.py 1000000 bug\n"), None)
        self.assertEqual(readers.parse_findings_text("none\nfinding a.py 1 bug\n"), None)
        self.assertEqual(readers.parse_findings_text("finding a.py 1 " + ("x" * 301) + "\n"), None)
        self.assertEqual(readers.parse_findings_text("finding a.py 1  \n"), None)
        self.assertEqual(readers.parse_findings_text("none\n"), [])

    def test_mismatched_rows_and_findings_are_refused(self):
        self._small_three()
        conf = self.configure("none")
        self.assertEqual(self.call("run", self.repo, self.tasks, conf, self.rows, self.findings)[0], 0)
        lines = self.findings.read_text(encoding="utf-8").splitlines(keepends=True)
        self.findings.write_text("".join(lines[:2]), encoding="utf-8")
        code, _ = self.call("report", self.rows, self.findings)
        self.assertEqual(code, 2)
        self.assertIn("do not match", self.said.getvalue())


def load_tests(loader, tests, pattern):
    suite = unittest.TestSuite()
    for case_class in (StarterCatalog, PlantingInC, Planting, ScoringAndReports):
        suite.addTests(loader.loadTestsFromTestCase(case_class))
    suite.addTest(ScoringAndReports("an_untouched_change_counts_false_findings"))
    return suite


if __name__ == "__main__":
    unittest.main()
