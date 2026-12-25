"""Tests of tools/crew/index/crew_index.py on invented trees."""

import contextlib
import importlib.util
import io
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
PROGRAM = HERE.parents[1] / "crew_index.py"
SPEC = importlib.util.spec_from_file_location("crew_index", PROGRAM)
crew_index = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(crew_index)

SMALL = {
    "lib/base/core/BUCK": "",
    "lib/fmt/alpha/BUCK": 'deps = ["//lib/base/core:core"]\n',
    "lib/fmt/alpha/README.md": "# lib/fmt/alpha\n\nReads one row of a table. Pure.\n",
    "lib/fmt/beta/BUCK": 'deps = ["//lib/fmt/alpha:alpha"]\nvisibility = ["//apps/club/..."]\n',
    "lib/fmt/beta/README.md": "# beta: rows\n\nWrites one row\nof a table. Pure.\n",
    "lib/ds/gamma/BUCK": 'deps = ["//lib/base/core:core"]\n',
    "lib/ds/gamma/README.md": "# gamma\n\nKeeps the rows in their order.\n",
    "systems/door/README.md": "# door\n\nThe door and its tickets at work.\n",
    "systems/door/entry/gate/BUCK": 'deps = ["//lib/fmt/beta:beta"]\n',
    "systems/door/entry/gate/README.md": "# gate\n\nLets each ticket in only once.\n",
    "systems/bar/till/BUCK": "",
    "apps/club/app/README.md": "# app\n\nPuts the systems of the club together.\n",
}
TWO = {"lib/base/arena/BUCK": "", "lib/base/core/BUCK": ""}
BETA = (
    "lib/fmt/beta: Writes one row of a table\n"
    "lib/fmt/alpha: Reads one row of a table\n"
    "systems/door/entry/gate: Lets each ticket in only once\n"
    "lib/base/core\n"
    "lib/ds/gamma: Keeps the rows in their order\n"
    "systems/bar\n"
    "systems/door: The door and its tickets at work\n"
)


@contextlib.contextmanager
def tree(files):
    with tempfile.TemporaryDirectory() as root:
        for path, text in files.items():
            place = pathlib.Path(root, path)
            place.parent.mkdir(parents=True, exist_ok=True)
            place.write_text(text, encoding="utf-8")
        yield root


def run(*arguments):
    out = io.StringIO()
    with contextlib.redirect_stderr(io.StringIO()):
        code = crew_index.main(list(arguments), out)
    return code, out.getvalue()


def many(count):
    text = "# title\n\nThis invented module keeps one more row of a very long table for tests.\n"
    return {"%s/m%04d/README.md" % ("lib/fmt" if number % 2 else "systems/big/part", number): text for number in range(count)}


class CrewIndex(unittest.TestCase):
    def test_the_modules_of_the_task_come_first(self):
        with tree(SMALL) as root:
            self.assertEqual(run(root, "lib/fmt/beta"), (0, BETA))
            self.assertEqual(run(root, "lib/fmt/beta/tests/"), (0, BETA))

    def test_a_new_folder_gets_its_own_tier_first(self):
        with tree(SMALL) as root:
            lines = run(root, "lib/ds/new")[1].splitlines()
        self.assertEqual([line.split(":")[0] for line in lines],
                         ["lib/ds/gamma", "lib/base/core", "lib/fmt/alpha", "lib/fmt/beta", "systems/bar", "systems/door"])

    def test_the_system_of_the_task_is_not_another_one(self):
        with tree(SMALL) as root:
            lines = run(root, "systems/door/entry/gate")[1].splitlines()
        self.assertEqual([line.split(":")[0] for line in lines],
                         ["systems/door/entry/gate", "lib/fmt/beta", "lib/base/core", "lib/fmt/alpha", "lib/ds/gamma", "systems/bar"])

    def test_no_module_stands_there_twice(self):
        files = {"lib/fmt/alpha/BUCK": "", "systems/bar/BUCK": 'deps = ["//lib/fmt/alpha:alpha"]\n', "systems/door/BUCK": ""}
        with tree(files) as root:
            self.assertEqual(run(root, "lib/fmt/alpha"), (0, "lib/fmt/alpha\nsystems/bar\nsystems/door\n"))
            self.assertEqual(run(root, "systems"), (0, "systems/bar\nsystems/door\nlib/fmt/alpha\n"))

    def test_only_the_nearest_module_above_is_the_task(self):
        with tree({"lib/fmt/alpha/BUCK": "", "lib/fmt/alpha/part/BUCK": "", "lib/base/core/BUCK": ""}) as root:
            self.assertEqual(run(root, "lib/fmt/alpha/part/new"), (0, "lib/fmt/alpha/part\nlib/fmt/alpha\nlib/base/core\n"))

    def test_an_unknown_tier_comes_after_the_known_ones(self):
        with tree({"lib/another/one/BUCK": "", "lib/draw/line/BUCK": "", "lib/base/core/BUCK": ""}) as root:
            self.assertEqual(run(root, "apps/new"), (0, "lib/base/core\nlib/draw/line\nlib/another/one\n"))

    def test_the_program_writes_utf_8_everywhere(self):
        with tree({"lib/base/core/README.md": "Keeps \u00e4 row of bytes.\n"}) as root:
            command = [sys.executable, "-I", "-B", "-X", "utf8=0", str(PROGRAM), root, "lib/base/core"]
            done = subprocess.run(command, capture_output=True, env={"LC_ALL": "C"}, check=True)
        self.assertEqual(done.stdout, "lib/base/core: Keeps \u00e4 row of bytes\n".encode())

    def test_never_over_8_kib(self):
        with tree(many(2000)) as root:
            code, text = run(root, "lib/fmt/m0001")
        lines = text.splitlines(keepends=True)
        self.assertEqual(code, 0)
        self.assertLessEqual(len(text.encode()), 8192)
        self.assertEqual((len(text.encode()), len(lines)), (8097, 118))
        self.assertEqual(lines[-1], "884 more are not listed. Look in lib/ and systems/, each folder has a README.md.\n")
        self.assertTrue(all(line.endswith("\n") for line in lines))

    def test_each_group_has_its_share(self):
        files = many(400)
        files["lib/base/core/BUCK"] = ""
        files.update({"systems/s%03d/part/BUCK" % number: 'deps = ["//lib/base/core:core"]\n' for number in range(300)})
        with tree(files) as root:
            text = run(root, "lib/base/core")[1]
        lines = text.splitlines(keepends=True)
        near = [line for line in lines if "/part\n" in line or line == "lib/base/core\n"]
        library = [line for line in lines if line.startswith("lib/fmt/")]
        systems = [line for line in lines if line.startswith("systems/") and line.count("/") == 1]
        self.assertEqual((len(near), len(library), len(systems)), (170, 49, 118))
        self.assertEqual(lines[-1], "465 more are not listed. Look in lib/ and systems/, each folder has a README.md.\n")
        self.assertLessEqual(len(text.encode()), 8192)

    def test_apps_and_tools_count_only_as_neighbours(self):
        uses = 'deps = ["//lib/base/core:core"]\n'
        files = {"lib/base/core/BUCK": "", "apps/alone/BUCK": "", "tools/alone/BUCK": ""}
        files.update({"apps/invented/part%03d/BUCK" % number: uses for number in range(150)})
        files.update({"tools/invented/part%03d/BUCK" % number: uses for number in range(100)})
        with tree(files) as root:
            lines = run(root, "lib/base/core")[1].splitlines()
        self.assertEqual(lines[:-1], ["lib/base/core"] + ["apps/invented/part%03d" % number for number in range(139)])
        self.assertEqual(lines[-1], "111 more are not listed. Look in lib/ and systems/, each folder has a README.md.")

    def test_the_same_bytes_twice(self):
        with tree(SMALL) as root:
            forward = crew_index.map_text(root, ["lib/fmt/beta"], lambda path: sorted(os.listdir(path)))
            backward = crew_index.map_text(root, ["lib/fmt/beta"], lambda path: sorted(os.listdir(path), reverse=True))
        self.assertEqual(forward, BETA)
        self.assertEqual(backward, BETA)
        with tree(TWO) as root:
            forward = crew_index.missing_text(root, lambda path: sorted(os.listdir(path)))
            backward = crew_index.missing_text(root, lambda path: sorted(os.listdir(path), reverse=True))
        self.assertEqual(forward, "lib/base/arena\nlib/base/core\n")
        self.assertEqual(backward, "lib/base/arena\nlib/base/core\n")

    def test_first_sentences(self):
        cases = {
            "# a\n\nReads one row of a table. Then more.\n": "Reads one row of a table",
            "# a\n\n## Goal\n\nReads one row\nof a table\n\nMore.\n": "Reads one row of a table",
            "Reads one row of a table! More.\n": "Reads one row of a table",
            "# a\n\nReads `one.row` of [a table](x.md). `b` too.\n": "Reads one.row of a table",
            "# a\n\nReads rows, e.g. Those of a table, one by one.\n": "Reads rows, e.g. Those of a table, one by one",
            "# a\n\nReads version 1.2 of the form.\n": "Reads version 1.2 of the form",
            "# a\n\nThere are three of them:\n- one\n": "There are three of them",
            "# a\n\nReads one\u200b row\x07 of a table.\n": "Reads one row of a table",
            "# a\n\nA pure module. It reads.\n": "",
            "# a\n\n| a | b | c | d |\n": "",
            "# a\n\n- one two three four\n": "",
            "# a\n\n```\none two three four\n```\n": "",
            "# a\n": "",
            "": "",
        }
        for text, wanted in cases.items():
            self.assertEqual(crew_index.first_sentence(text), wanted, text)

    def test_a_sentence_is_cut_at_a_word(self):
        cut = crew_index.cut_at_word
        self.assertEqual(cut("one two three", 13), "one two three")
        self.assertEqual(cut("one two three", 12), "one two ...")
        self.assertEqual(cut("one two three", 11), "one two ...")
        self.assertEqual(cut("one two three", 10), "one ...")
        self.assertEqual(cut("one, two three", 9), "one ...")
        self.assertEqual(cut("one two three", 6), "")
        self.assertEqual(cut("\u00e4\u00e4\u00e4 two", 10), "\u00e4\u00e4\u00e4 two")
        self.assertEqual(cut("\u00e4\u00e4\u00e4 twos", 10), "\u00e4\u00e4\u00e4 ...")

    def test_missing_names_what_has_no_sentence(self):
        with tree(SMALL) as root:
            self.assertEqual(run("--missing", root), (0, "lib/base/core\nsystems/bar/till\n"))

    def test_links_and_strange_names_are_left_out(self):
        with tree(SMALL) as root:
            os.symlink(os.path.join(root, "lib"), os.path.join(root, "lib/fmt/round"))
            os.mkdir(os.path.join(root, "lib/fmt/a\nb"))
            pathlib.Path(root, "lib/fmt/a\nb/README.md").write_text("Says something about a table.\n")
            os.mkdir(os.path.join(root, "lib/fmt/.git"))
            pathlib.Path(root, "lib/fmt/.git/README.md").write_text("Says something about a table.\n")
            os.mkdir(os.path.join(root, "lib/fmt/beta/tests"))
            pathlib.Path(root, "lib/fmt/beta/tests/README.md").write_text("Says something about a table.\n")
            os.symlink(os.path.join(root, "lib/fmt/beta/README.md"), os.path.join(root, "lib/base/core/README.md"))
            self.assertEqual(run(root, "lib/fmt/beta"), (0, BETA))

    def test_wrong_calls(self):
        with tree(SMALL) as root:
            for arguments in ((), (root,), ("--missing",), ("--missing", root, "lib"), (root, "/lib/fmt"), (root, "../lib"), (root, ".")):
                self.assertEqual(run(*arguments), (1, ""), arguments)
        with tree({"src/a.c": ""}) as root:
            self.assertEqual(run(root, "lib/fmt"), (2, ""))


if __name__ == "__main__":
    unittest.main()
