"""Run in the tree: python3 -B -m unittest discover -s tools/design/stub/tests"""

import contextlib
import io
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import check_stub  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, "../../../.."))
CHECKERS = ("evborders.py", "evlimits.py", "evlock.py", "evscopes.toml")
CTEST = """#ifndef CTEST_CTEST_H
#define CTEST_CTEST_H
#define CHECK(test, condition) ctest_check(test, condition)
#define CHECK_EQ_U64(test, left, right) ctest_check(test, (left) == (right))
#define CTEST_SUITE(name, ...) ctest_suite(name, __VA_ARGS__)
#endif
"""
BOOK = "door.entry.book (book.design)"
ENTRY = "door.entry (entry.design)"
DOOR = "door (door.design)"


def example():
    """The files of tests/designstub_example.txt, which the C tests hold equal to what designstub writes."""
    with open(os.path.join(HERE, "designstub_example.txt"), encoding="utf-8") as handle:
        sections = handle.read().split("=== ")[1:]
    return dict(section.split("\n", 1) for section in sections)


class CheckStub(unittest.TestCase):
    """Runs on a small tree with the real checks, so that a test copies little. The gate folder is a link beside it."""

    def setUp(self):
        self.holder = tempfile.TemporaryDirectory()
        self.addCleanup(self.holder.cleanup)
        self.out = os.path.join(self.holder.name, "out")
        self.tree = os.path.join(self.holder.name, "tree")
        self.scratch = os.path.join(self.holder.name, "scratch")
        os.makedirs(self.scratch)
        os.makedirs(os.path.join(self.tree, "tools"))
        os.makedirs(os.path.join(self.holder.name, "gate/ctest"))
        for name in CHECKERS:
            shutil.copyfile(os.path.join(ROOT, "tools", name), os.path.join(self.tree, "tools", name))
        shutil.copytree(os.path.join(ROOT, "lib/rt/evdecl"), os.path.join(self.tree, "lib/rt/evdecl"))
        os.symlink("../gate", os.path.join(self.tree, "gate"))
        with open(os.path.join(self.holder.name, "gate/ctest/ctest.h"), "w", encoding="utf-8") as handle:
            handle.write(CTEST)

    def write_out(self, files):
        for path, text in files.items():
            os.makedirs(os.path.dirname(os.path.join(self.out, path)), exist_ok=True)
            with open(os.path.join(self.out, path), "w", encoding="utf-8") as handle:
                handle.write(text)

    def run_main(self, *words):
        said, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(errors):
            code = check_stub.main([self.out, "--tree", self.tree, "--scratch", self.scratch, *words])
        return code, said.getvalue(), errors.getvalue()

    def judge_log(self, text):
        self.write_out(example())
        path = os.path.join(self.holder.name, "log.txt")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(text)
        return self.run_main("--log", path)

    def check(self, files, *words):
        self.write_out(files)
        return self.run_main("--skip-build", *words)

    def test_a_log_line_with_a_generated_file_names_its_part(self):
        for line, part in {
            "function-length systems/door/entry/book/src/book_on.c:12: 40 lines, limit 20": BOOK,
            "systems/door/entry/book/src/book_glue.c:9:5: missing semicolon": BOOK,
            "ld: undefined reference (/work/x/systems/door/entry/book/src/book_on.c:4)": BOOK,
            "  in ./systems/door/entry/catalog/entry_catalog.h.": ENTRY,
            "target //systems/door/entry/book:book_test": BOOK,
            "target root//lib/mod/door/catalog:catalog": DOOR,
            "src/book_part.h:3: odd": BOOK,
        }.items():
            with self.subTest(line=line):
                code, said, _ = self.judge_log(line + "\n")
                self.assertEqual((code, said), (1, f"{part}: {line}\n"))

    def test_a_folder_of_several_parts_names_them_all(self):
        code, said, _ = self.judge_log("target-without-scope systems/door/entry: odd\n")
        self.assertEqual((code, said), (1, f"{ENTRY}, {BOOK}: target-without-scope systems/door/entry: odd\n"))

    def test_a_log_without_a_generated_file_is_not_clean(self):
        for text in ("", "undefined reference to book_on_door_scan\n", "lib/mod/other/other.c: error\n"):
            with self.subTest(text=text):
                code, said, errors = self.judge_log(text)
                self.assertEqual(code, 2)
                self.assertEqual(said, "".join(f"no part: {line}\n" for line in text.splitlines()))
                self.assertIn("does not tell", errors)

    def test_the_example_is_green_but_for_its_missing_locks(self):
        code, said, _ = self.check(example())
        self.assertEqual(code, 0, said)
        for text in ("evlimits: green\n", "evborders: green\n", "evlock lint: green\n", "build: left out"):
            self.assertIn(text, said)
        self.assertIn("expected of a draft: catalog-without-lock systems/door/entry/catalog", said)
        self.assertEqual(os.listdir(self.scratch), [])
        self.assertEqual(sorted(os.listdir(self.tree)), ["gate", "lib", "tools"])

    def test_a_design_whose_module_is_in_a_wrong_folder_is_reported(self):
        files = {path.replace("door/entry/book", "door/book"): text.replace("door/entry/book", "door/book")
                 for path, text in example().items()}
        code, said, _ = self.check(files)
        self.assertEqual(code, 1)
        self.assertIn(f"{BOOK}: target-without-scope systems/door/book", said)

    def test_a_module_that_breaks_a_limit_is_reported(self):
        files = example()
        files["systems/door/entry/book/src/book_on.c"] += "\n// a comment\n"
        code, said, _ = self.check(files)
        self.assertEqual(code, 1)
        self.assertRegex(said, r"door\.entry\.book \(book\.design\): \S+ systems/door/entry/book/src/book_on\.c")
        self.assertIn("evlimits: red", said)

    def test_a_red_build_shows_every_line(self):
        code, said, _ = self.check(example(), "--build-cmd", "sh -c 'echo ld: undefined reference; echo systems/door/entry/book/BUCK; exit 3'")
        self.assertEqual(code, 1)
        self.assertIn(f"no part: ld: undefined reference\n{BOOK}: systems/door/entry/book/BUCK\nbuild: red, exit 3\n", said)

    def test_a_missing_lock_does_not_hide_another_complaint(self):
        words = "sh -c 'echo catalog-without-lock systems/door/entry/catalog: none; echo other-rule tools/x: odd; exit 1'"
        code, said, _ = self.check(example(), "--gate-cmd", words)
        self.assertEqual(code, 1)
        self.assertIn("no part: other-rule tools/x: odd\ngate: red, exit 1\n", said)

    def test_a_file_that_the_tree_has_is_not_overwritten(self):
        files = example()
        files["stub_map.tsv"] += "tools/evlock.py\tdoor\tdoor.design\n"
        files["tools/evlock.py"] = "other\n"
        code, said, _ = self.check(files)
        self.assertEqual((code, said), (1, f"{DOOR}: tools/evlock.py exists in the tree already\n"))

    def test_a_path_behind_a_link_of_the_tree_is_refused_before_the_copy(self):
        os.symlink("../../../gate", os.path.join(self.tree, "lib/rt/far"))
        for link in ("gate", "lib/rt/far"):
            with self.subTest(link=link), mock.patch.object(check_stub.shutil, "copytree") as copied:
                self.write_out({"stub_map.tsv": f"{link}/book/src/book_on.c\tdoor.entry.book\tbook.design\n",
                                f"{link}/book/src/book_on.c": "int book;\n"})
                code, said, _ = self.run_main("--skip-build")
                self.assertEqual((code, said), (1, f"{BOOK}: {link}/book/src/book_on.c lies behind the link {link} of the tree\n"))
                copied.assert_not_called()
                self.assertEqual(os.listdir(os.path.join(self.holder.name, "gate")), ["ctest"])

    def test_a_scope_file_behind_a_link_is_not_changed(self):
        real = os.path.join(self.holder.name, "real_tools")
        os.rename(os.path.join(self.tree, "tools"), real)
        os.symlink(real, os.path.join(self.tree, "tools"))
        with open(os.path.join(real, "evscopes.toml"), "rb") as handle:
            before = handle.read()
        code, _, errors = self.check(example())
        with open(os.path.join(real, "evscopes.toml"), "rb") as handle:
            self.assertEqual(handle.read(), before)
        self.assertEqual(code, 2)
        self.assertIn("through the link tools", errors)

    def test_a_path_that_leaves_the_copy_is_refused(self):
        away = os.path.join(self.holder.name, "away.c")
        for path in ("../away.c", "lib/../../away.c", away):
            with self.subTest(path=path):
                self.write_out({"stub_map.tsv": f"{path}\tdoor\tdoor.design\n"})
                code, _, errors = self.run_main("--skip-build")
                self.assertEqual(code, 2)
                self.assertIn("does not stay below", errors)

    def test_a_system_that_the_tree_declares_is_not_declared_again(self):
        with open(os.path.join(self.tree, "tools/evscopes.toml"), "a", encoding="utf-8") as handle:
            handle.write('\n[[application]]\nname = "doors"\nroot = "apps/doors"\nsystems = ["systems/door"]\n')
        code, said, _ = self.check(example())
        self.assertEqual(code, 0, said)
        self.assertNotIn("declared in the copy only", said)

    def test_a_scratch_folder_inside_the_tree_is_refused(self):
        self.write_out(example())
        code, _, errors = self.run_main("--skip-build", "--scratch", self.tree)
        self.assertEqual(code, 2)
        self.assertIn("inside the tree", errors)

    def test_what_cannot_be_checked_is_not_clean(self):
        self.write_out({"stub_map.tsv": ""})
        self.assertEqual(self.run_main()[0], 2)
        self.write_out({"stub_map.tsv": "one column\n"})
        self.assertEqual(self.run_main()[0], 2)
        self.write_out(example())
        self.assertEqual(self.run_main("--build-cmd", "no_such_program_here")[0], 2)


if __name__ == "__main__":
    unittest.main()
