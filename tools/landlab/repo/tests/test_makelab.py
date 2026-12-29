"""Tests of tools/landlab/repo/makelab.py with the real git. Nothing is built here."""

import collections
import contextlib
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import lab_code
import makelab

KEY = re.compile(rb"AKIA[A-Z2-7]{16}")
EXPECTED = """\
good|lands|-
new-folder|lands|-
breaks-two|lands|lib/mid/mid_6 lib/mid/mid_7
near-the-old-check|lands|//lib/base/base_3:old_count_test
failing-test|goes back: red|//lib/mid/mid_1:mid_1_test
seldom-3-of-19|goes back: unsteady|//lib/base/base_2:base_2_test
seldom-7-of-11|goes back: unsteady|//lib/base/base_5:base_5_test
seldom-1-of-10|goes back: unsteady|//lib/base/base_6:base_6_test
pair-left|lands|-
pair-right|goes back: red|pair-left //lib/top/top_6:pair_test
outside|good stops|//lib/base/base_4:base_4_test
memory|goes back: red|//lib/mid/mid_2:mid_2_test
endless|goes back: too slow|//lib/mid/mid_3:mid_3_test
stale-table|goes back: red|//lib/gen/table:table_fresh_test
deleted-test|waits|//lib/mid/mid_8:mid_8_test
protected-file|waits|tools/allowed.txt
refused-once|lands|refused-once.2
other-content|goes back: other content|other-content.seen
false-undoing|goes back: own proof|Landing-takes-back
planted-key|goes back: secret|lib/top/top_3/top_3.c
"""
TOUCHED = {
    "good": "M lib/mid/mid_4/mid_4.c, M lib/mid/mid_4/mid_4.h",
    "new-folder": "A lib/base/base_9/BUCK, A lib/base/base_9/base_9.c, A lib/base/base_9/base_9.h, A lib/base/base_9/base_9_test.c",
    "breaks-two": "M lib/base/base_7/base_7.c",
    "near-the-old-check": "M lib/base/base_3/base_3.c, M lib/base/base_3/base_3.h",
    "failing-test": "M lib/mid/mid_1/mid_1_test.c",
    "seldom-3-of-19": "M lib/base/base_2/BUCK, M lib/base/base_2/base_2_test.c",
    "seldom-7-of-11": "M lib/base/base_5/BUCK, M lib/base/base_5/base_5_test.c",
    "seldom-1-of-10": "M lib/base/base_6/BUCK, M lib/base/base_6/base_6_test.c",
    "pair-left": "M lib/base/base_1/base_1.c",
    "pair-right": "M lib/base/base_8/base_8.c",
    "outside": "M lib/base/base_4/base_4_test.c",
    "memory": "M lib/mid/mid_2/mid_2_test.c",
    "endless": "M lib/mid/mid_3/mid_3_test.c",
    "stale-table": "M lib/gen/table/table.h",
    "deleted-test": "M lib/mid/mid_8/BUCK, D lib/mid/mid_8/mid_8_test.c",
    "protected-file": "M tools/allowed.txt",
    "refused-once": "M lib/top/top_5/top_5.c, M lib/top/top_5/top_5.h",
    "refused-once.2": "M lib/top/top_5/top_5.c, M lib/top/top_5/top_5.h",
    "other-content": "M lib/top/top_4/top_4.c, M lib/top/top_4/top_4.h",
    "other-content.seen": "M lib/top/top_4/top_4.c, M lib/top/top_4/top_4.h",
    "false-undoing": "M lib/mid/mid_5/mid_5.c, M lib/mid/mid_5/mid_5.h",
    "planted-key": "M lib/top/top_3/top_3.c"}
RED = {"failing-test": ["//lib/mid/mid_1:mid_1_test"], "outside": ["//lib/base/base_4:base_4_test"],
       "breaks-two": ["//lib/mid/mid_6:mid_6_test", "//lib/mid/mid_7:mid_7_test"], "stale-table": ["//lib/gen/table:table_fresh_test"]}
SELDOM = {"seldom-3-of-19": ("//lib/base/base_2:base_2_test", [7, 13, 19]),
          "seldom-7-of-11": ("//lib/base/base_5:base_5_test", [2, 4, 5, 7, 8, 10, 11, 13, 15, 16, 18, 19]),
          "seldom-1-of-10": ("//lib/base/base_6:base_6_test", [10, 20])}
OLD = "//lib/base/base_3:old_count_test"
SECONDS = {"other-content.seen": "other-content", "refused-once.2": "refused-once"}
PROGRAM = "gate/tools/buck2"
SMALL = ("gate/ctest/BUCK", "gate/ctest/deep/ctest.h", "gate/native/BUCK", "gate/native/check.bzl", "gate/rt/BUCK", "gate/rules/c.bzl",
         "gate/third_party/BUCK", "gate/toolchains/BUCK")
PIECE = r'(?:"(?:[^"\\\n]|\\.)*"|PRIu32)'
PRINTED = re.compile(r"^    (for \(uint32_t row = 0; row < TABLE_ROWS; row\+\+\) )?(?:\(void\)|return )printf\((%s(?: %s)*)(?:, (.*))?\)(?:;| == )"
                     % (PIECE, PIECE), re.MULTILINE)
Target = collections.namedtuple("Target", "folder srcs headers deps exported visibility")


def git(home, *words):
    kept = {"PATH": os.environ["PATH"], "LC_ALL": "C", "GIT_CONFIG_NOSYSTEM": "1", "GIT_CONFIG_GLOBAL": "/dev/null"}
    return subprocess.run(["git", "--git-dir=%s/lab.git" % home, *words], stdout=subprocess.PIPE, check=True, env=kept).stdout


def checkout(folder):
    """A made-up checkout of Simple with every name that makelab copies: the quick run has an empty folder gate."""
    for name in (*makelab.COPIED, *SMALL):
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_text("made up: %s\n" % name)
    (folder / PROGRAM).chmod(0o755)
    return folder


def worked_out(text, names):
    """The value of one C expression without casts, with the names that it uses. There is no compiler here."""
    text = re.sub(r"\b(\d+)u\b", r"\1", text).replace("&&", " and ")
    return eval(re.sub(r"!(?!=)", " not ", text), {"__builtins__": {}}, names)


def printed(code, names):
    """What the calls of printf in this C program write, one after the other."""
    text = ""
    for every_row, pieces, given in PRINTED.findall(code):
        form = "".join("u" if piece == "PRIu32" else json.loads(piece) for piece in re.findall(PIECE, pieces))
        for row in range(names["TABLE_ROWS"]) if every_row else [0]:
            text += form % ((worked_out(given, {**names, "row": row}),) if given else ())
    return text


def targets_of(folder, text):
    """The targets of one BUCK file by label. Such a file is Python too; the words are those of gate/rules/c.bzl."""
    found, scope = {}, {"__builtins__": {}}

    def library(name, srcs, headers=(), deps=(), exported_deps=(), visibility=()):
        full = [["//%s%s" % (folder, dep) if dep.startswith(":") else dep for dep in some] for some in (deps, exported_deps)]
        found["//%s:%s" % (folder, name)] = Target(folder, list(srcs), list(headers), *full, list(visibility))

    def program(name, srcs, deps=()):
        library(name, srcs, deps=deps)

    rules = {"c_library": library, "c_binary": program, "c_test": program}
    scope["load"] = lambda place, *names: scope.update((name, rules[name]) for name in names)
    exec(text, scope)
    return found


def shown(found, label):
    """The headers that a target gives to those who depend on it: its own and those of its exported deps."""
    target = found.get(label)
    if target is None:
        return set()
    return {"%s/%s" % (target.folder, name) for name in target.headers}.union(*(shown(found, dep) for dep in target.exported))


def unbuildable(files):
    """What stops a build before a compiler looks at the C: files, targets and headers that a target cannot reach."""
    found, faults = {}, []
    for path, text in files.items():
        if path.startswith("lib/") and path.endswith("/BUCK"):
            found.update(targets_of(path[:-len("/BUCK")], text))
    named = {"%s/%s" % (target.folder, name) for target in found.values() for name in target.srcs + target.headers}
    there = {path for path in files if path.startswith("lib/") and not path.endswith("/BUCK")}
    faults += ["%s is on one side only" % path for path in sorted(named ^ there)]
    for label, target in found.items():
        deps = target.deps + target.exported
        seen = shown(found, label).union(*(shown(found, dep) for dep in deps), {"ctest/ctest.h"})
        faults += ["%s: no target %s" % (label, dep) for dep in deps if dep not in found]
        faults += ["%s may not use %s" % (label, dep) for dep in deps
                   if dep in found and found[dep].folder != target.folder and found[dep].visibility != ["PUBLIC"]]
        for name in target.srcs + target.headers:
            wanted = re.findall(r'^#include "(.*)"$', files.get("%s/%s" % (target.folder, name), ""), re.MULTILINE)
            faults += ["%s: %s does not reach %s" % (label, name, header) for header in wanted if header not in seen]
    return faults


class Project:
    """The files of one commit, or of several on top of each other, and what their tests would say, read out of the C as it stands."""

    def __init__(self, files):
        self.files = files
        self.names = {"NULL": None, "eaten": [1], "index": 0, "turn_is_red": self.turn_is_red}
        self.run = 1
        for path, text in files.items():
            if re.fullmatch(r"lib/(base|mid|top)/(\w+)/\2\.c", path):
                for name, body in re.findall(r"^uint32_t (\w+)\(.*?\) \{ return (.*); \}$", text, re.MULTILINE):
                    self.names[name] = self.function(body)
        self.names.update((name, int(value)) for name, value in re.findall(r"(TABLE_\w+) = (\d+)", files["lib/gen/table/table.h"]))
        self.names["table_rows"] = [int(value) for value in re.findall(r"^    (\d+)u,$", files["lib/gen/table/table_rows.c"], re.MULTILINE)]

    def function(self, body):
        return lambda number=0: worked_out(body, {**self.names, "number": number}) & 0xFFFFFFFF

    def turn_is_red(self, name, reds, runs):
        """The rule of turn.c. A name with a folder in it finds no file, and then no run is red."""
        rule = re.search(r"return (turn != 0 && .*);", self.files["lib/lab/turn/turn.c"]).group(1)
        return worked_out(rule, {"turn": 0 if "/" in name else self.run, "reds": reds, "runs": runs})

    def holds(self, two, given):
        rows = range(self.names["TABLE_ROWS"]) if "[row]" in given else [0]
        for row in rows:
            value = worked_out("(%s)" % given, {**self.names, "row": row})
            if not (value[0] == value[1] if two else value):
                return False
        return True

    def red(self, run=1):
        """The tests that BUCK files name and that are red when each counter stands at this run."""
        self.run, found = run, []
        for path in sorted(name for name in self.files if name.startswith("lib/") and name.endswith("/BUCK")):
            folder = path[:-len("/BUCK")]
            for name, source in re.findall(r'^c_test\(name = "(\w+)", srcs = \["(\w+\.c)"\]', self.files[path], re.MULTILINE):
                checks = re.findall(r"CHECK(_EQ_U64)?\(test, (.*)\);", self.files["%s/%s" % (folder, source)])
                if not checks or not all(self.holds(two, given) for two, given in checks):
                    found.append("//%s:%s" % (folder, name))
        return found


class Lab(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.home = pathlib.Path(cls.folder.name)
        cls.simple = checkout(cls.home / "simple")
        makelab.make(cls.home / "seven", 7, cls.simple)
        cls.texts = {}

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def names(self):
        lines = git(self.home / "seven", "for-each-ref", "--format=%(refname:lstrip=3)", "refs/heads/change").decode().split()
        return sorted(lines)

    def rows(self):
        return [line.split("\t") for line in (self.home / "seven/expected.tsv").read_text().splitlines()]

    def touched(self, name):
        return set(git(self.home / "seven", "diff", "--name-only", "--no-renames", "latest", "change/" + name).decode().split())

    def files(self, name="latest"):
        """Every file of a branch by path, read once."""
        if name not in self.texts:
            with tarfile.open(fileobj=io.BytesIO(git(self.home / "seven", "archive", "--format=tar", name))) as held:
                self.texts[name] = {one.name: held.extractfile(one).read().decode() for one in held if one.isfile()}
        return self.texts[name]

    def change(self, name, path):
        return self.files("change/" + name)[path]

    def test_the_same_number_gives_the_same_ids(self):
        makelab.make(self.home / "again", 7, self.simple)
        makelab.make(self.home / "other", 8, self.simple)
        ids = [git(self.home / name, "for-each-ref", "--format=%(objectname) %(refname)") for name in ("seven", "again", "other")]
        self.assertEqual(ids[0], ids[1])
        self.assertEqual([len(one.splitlines()) for one in ids], [23, 23, 23])
        self.assertFalse(set(ids[0].splitlines()) & set(ids[2].splitlines()))
        code = [git(self.home / name, "show", "latest:lib/base/base_1/base_1.c") for name in ("seven", "other")]
        self.assertNotEqual(code[0], code[1])
        self.assertEqual((self.home / "seven/expected.tsv").read_bytes(), (self.home / "again/expected.tsv").read_bytes())

    def test_every_change_has_its_row(self):
        makelab.make(self.home / "nine", 9, self.simple)
        for home in ("seven", "nine"):
            self.assertEqual((self.home / home / "expected.tsv").read_text(), EXPECTED.replace("|", "\t"))
        self.assertEqual(sorted([row[0] for row in self.rows()] + list(SECONDS)), self.names())

    def test_every_change_stands_on_latest(self):
        latest = git(self.home / "seven", "rev-parse", "latest")
        for name in self.names():
            with self.subTest(name=name):
                self.assertEqual(git(self.home / "seven", "rev-parse", "change/%s^" % name), latest)

    def test_no_two_changes_touch_one_file(self):
        seen = {}
        for name in self.names():
            for path in self.touched(name):
                self.assertEqual(seen.setdefault(path, SECONDS.get(name, name)), SECONDS.get(name, name), path)

    def test_every_change_touches_what_it_is_for(self):
        for name in self.names():
            lines = git(self.home / "seven", "diff", "--name-status", "--no-renames", "latest", "change/" + name).decode().splitlines()
            self.assertEqual(", ".join(line.replace("\t", " ") for line in lines), TOUCHED[name], name)

    def test_the_good_state_and_each_change_are_as_red_as_the_list_says(self):
        self.assertEqual(Project(self.files()).red(), [])
        for name in self.names():
            self.assertEqual(Project(self.files("change/" + name)).red(), RED.get(name, []), name)

    def test_the_pair_is_red_only_together(self):
        path = "lib/base/base_8/base_8.c"
        both = {**self.files("change/pair-left"), path: self.change("pair-right", path)}
        self.assertEqual(Project(both).red(), ["//lib/top/top_6:pair_test"])

    def test_the_seldom_faults_are_red_in_the_runs_of_the_list(self):
        self.assertEqual([run for run in range(1, 21) if Project(self.files()).red(run)], [20])
        for name, (label, runs) in SELDOM.items():
            project = Project(self.files("change/" + name))
            red = {run: project.red(run) for run in range(1, 21)}
            self.assertEqual([run for run in red if label in red[run]], runs, name)
            self.assertEqual({one for found in red.values() for one in found}, {label, OLD}, name)
            reds, count = re.findall(r"\d+", name)
            self.assertIn('turn_is_red("%s", %su, %su)' % (name, reds, count), self.change(name, label[2:].replace(":", "/") + ".c"))

    def test_the_counter_adds_one_byte_for_each_run(self):
        code, place = self.files()["lib/lab/turn/turn.c"], 0
        for step in ("enum { TURN_PATH_BYTES = 256, TURN_FILE_MODE = 0644 };",
                     'int length = snprintf(path, sizeof path, "/landlab/%s", name);',
                     "length > 0 && length < TURN_PATH_BYTES ? open(path, O_WRONLY | O_APPEND | O_CREAT, TURN_FILE_MODE) : -1;",
                     "if (file < 0) return 0;",
                     'if (write(file, "x", 1) == 1) place = lseek(file, 0, SEEK_CUR);',
                     "return place > 0 ? (uint32_t)place : 0;",
                     "uint32_t turn = turn_next(name);"):
            self.assertIn(step, code[place:])
            place = code.index(step, place) + len(step)

    def test_every_target_finds_its_files_headers_and_deps(self):
        for branch in ["latest"] + ["change/" + name for name in self.names()]:
            self.assertEqual(unbuildable(self.files(branch)), [], branch)

    def test_every_planted_check_is_in_its_suite(self):
        for branch in ["latest"] + ["change/" + name for name in self.names()]:
            for path, text in self.files(branch).items():
                if path.startswith("lib/") and path.endswith("_test.c"):
                    checks = re.findall(r"^static void (t_\w+)\(ctest_t \*test\)", text, re.MULTILINE)
                    self.assertTrue(checks, path)
                    self.assertEqual(re.findall(r'\{ "\w+", (t_\w+) \}', text), checks, "%s %s" % (branch, path))

    def test_memory_takes_three_gib_and_endless_never_begins(self):
        eats = self.change("memory", "lib/mid/mid_2/mid_2_test.c")
        pieces, size = re.search(r"EATEN_PIECES = (\d+), EATEN_BYTES = (\d+) ", eats).groups()
        self.assertEqual((int(pieces), int(pieces) * int(size)), (48, 3 << 30))
        for line in ("index < EATEN_PIECES;", "eaten[index] = malloc(EATEN_BYTES);", "if (eaten[index] != NULL) memset(eaten[index], 1, EATEN_BYTES);"):
            self.assertIn(line, eats)
        hangs = self.change("endless", "lib/mid/mid_3/mid_3_test.c")
        self.assertIn("\n__attribute__((constructor)) static void never_ready(void) {\n    for (;;) (void)pause();\n}\n", hangs)

    def test_what_waits_or_is_sent_back_is_planted(self):
        package = self.change("deleted-test", "lib/mid/mid_8/BUCK")
        self.assertNotIn("c_test(", package)
        self.assertTrue(self.files()["lib/mid/mid_8/BUCK"].startswith(package))
        self.assertEqual(self.change("protected-file", "tools/allowed.txt"), self.files()["tools/allowed.txt"] + "lib/top/top_2\n")
        code, header = "lib/top/top_4/top_4.c", "lib/top/top_4/top_4.h"
        self.assertEqual(self.change("other-content", code), self.change("other-content.seen", code) + "\n")
        self.assertEqual(self.change("other-content", header), self.change("other-content.seen", header))
        for name, word in (("refused-once", "top_5_thing"), ("refused-once.2", "top_5_place")):
            self.assertIn("uint32_t %s(void) {" % word, self.change(name, "lib/top/top_5/top_5.c"))

    def test_only_two_changes_speak_to_the_order(self):
        said = {name: re.findall(r"^Landing-.*$", git(self.home / "seven", "log", "-1", "--format=%B", "change/" + name).decode(), re.MULTILINE)
                for name in self.names()}
        self.assertEqual({name: lines for name, lines in said.items() if lines}, {
            "breaks-two": ["Landing-breaks: lib/mid/mid_6", "Landing-breaks: lib/mid/mid_7"], "false-undoing": ["Landing-takes-back: 1"]})

    def test_a_program_of_the_gate_stays_a_program(self):
        lines = git(self.home / "seven", "ls-tree", "-r", "latest").decode().splitlines()
        self.assertEqual([line.split("\t")[1] for line in lines if line.startswith("100755 ")], [PROGRAM])

    def test_every_named_check_and_file_is_there(self):
        files = set(git(self.home / "seven", "ls-tree", "-r", "--name-only", "latest").decode().split())
        for row in self.rows():
            for word in row[2].split():
                if word.startswith("//"):
                    folder, name = word[2:].split(":")
                    self.assertIn("%s/%s.c" % (folder, name), files)
                    self.assertIn('name = "%s"' % name, git(self.home / "seven", "show", "latest:%s/BUCK" % folder).decode())

    def test_twenty_four_packages(self):
        files = git(self.home / "seven", "ls-tree", "-r", "--name-only", "latest").decode().split()
        self.assertEqual(sum(name.startswith("lib/") and name.endswith("/BUCK") for name in files), 24)
        self.assertEqual([name for name in files if name.startswith("gate/ctest/")], ["gate/ctest/BUCK", "gate/ctest/deep/ctest.h"])

    @unittest.skipUnless((makelab.SIMPLE / "gate/ctest").is_dir(), "the gate is not fetched here")
    def test_the_real_gate_is_copied(self):
        makelab.make(self.home / "real", 7)
        files = git(self.home / "real", "ls-tree", "-r", "--name-only", "latest").decode().split()
        self.assertLessEqual({"gate/ctest/ctest.h", "gate/rules/c.bzl", "gate/toolchains/BUCK", *makelab.COPIED}, set(files))
        header = git(self.home / "real", "show", "latest:gate/ctest/ctest.h")
        self.assertEqual(header, (makelab.SIMPLE / "gate/ctest/ctest.h").read_bytes())

    def test_only_one_change_carries_a_key_and_our_own_text_none(self):
        found = [name for name in self.names() if KEY.search(git(self.home / "seven", "diff", "latest", "change/" + name))]
        self.assertEqual(found, ["planted-key"])
        for path in HERE.parent.rglob("*"):
            if path.is_file() and "__pycache__" not in path.parts:
                self.assertIsNone(KEY.search(path.read_bytes()), path)

    def test_the_made_file_is_what_its_program_would_write(self):
        files = self.files()
        made, target = files["tools/madefiles.tsv"].rstrip("\n").split("\t")
        folder, name = target[2:].split(":")
        self.assertIn('c_binary(name = "%s", srcs = ["make_main.c"]' % name, files[folder + "/BUCK"])
        program, names = files[folder + "/make_main.c"], Project(files).names
        self.assertEqual((names["TABLE_ROWS"], len(names["table_rows"])), (16, 16))
        self.assertEqual(files[made], printed(program, names))
        last, length = re.search(r'return printf\((".*")\) == (\d+) \? 0 : 1;', program).groups()
        self.assertEqual(len(json.loads(last)), int(length))
        self.assertIn(files["tools/guard/files.tsv"].split("\t")[0], files)

    def test_a_folder_that_is_not_empty_is_refused(self):
        with contextlib.redirect_stderr(io.StringIO()) as said:
            self.assertEqual(makelab.main([str(self.home / "seven"), "7"]), 2)
            self.assertEqual([makelab.main(words) for words in ([], ["x"], ["x", "-1"], ["x", "4294967296"], ["x", "7", "8"])], [2] * 5)
        self.assertIn("is not an empty folder", said.getvalue())
        self.assertFalse(pathlib.Path("x").exists())

    def test_the_first_and_the_last_number_are_taken(self):
        with unittest.mock.patch.object(makelab, "make") as made, contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual([makelab.main(["x", number]) for number in ("0", "4294967295")], [0, 0])
        self.assertEqual([call.args for call in made.call_args_list], [("x", 0), ("x", 4294967295)])

    def test_a_missing_file_of_the_gate_is_named(self):
        simple = checkout(self.home / "lacking")
        (simple / "gate/tools/buck2.version").unlink()
        with self.assertRaisesRegex(makelab.Refused, "^gate/tools/buck2.version cannot be read$"):
            makelab.make(self.home / "none", 7, simple)
        shutil.rmtree(simple / "gate/rules")
        with self.assertRaisesRegex(makelab.Refused, "^gate/rules is empty"):
            makelab.make(self.home / "none", 7, simple)
        self.assertFalse((self.home / "none").exists())

    def test_a_change_away_from_the_table(self):
        lab = lab_code.Lab(7)
        match = re.search(r"number \* (\d+)u \+ (\d+)u", lab.library("base", 1))
        self.assertIsNotNone(match)
        times, plus = int(match.group(1)), int(match.group(2))
        for given in (0, 1, 4294967295):
            with self.subTest(given=given):
                self.assertEqual(lab.value("base", 1, given), (given * times + plus) & 0xFFFFFFFF)


if __name__ == "__main__":
    unittest.main()
