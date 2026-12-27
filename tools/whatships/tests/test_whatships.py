"""Tests of tools/whatships/whatships.py with an invented repository and a stand-in for Buck2. Run by hand."""

import contextlib
import importlib.util
import io
import json
import os
import pathlib
import struct
import subprocess
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve()
SPEC = importlib.util.spec_from_file_location("whatships", HERE.parents[1] / "whatships.py")
whatships = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(whatships)

DEMO, EVERY, TALLY = "simple//apps/demo/root:demo", "simple//lib/rt/step:step", "simple//systems/demo_tally/counter:counter"
FILES = {
    "tools/appbuild/apps.txt": "# apps\n\n%s\n" % DEMO,
    "tools/evscopes.toml": '[[application]]\nname = "demo"\nroot = "apps/demo"\n'
                           'systems = [{ name = "tally", root = "systems/demo_tally" }, "systems/demo_front", "systems/demo_later"]\n',
    "systems/demo_front/README.md": "front\n",
    "apps/demo/root/main.c": "main\n", "lib/rt/step/step.c": "step\n", "systems/demo_tally/counter/counter.c": "counter\n",
    "answers.json": json.dumps({"deps(%s)" % DEMO: [EVERY, TALLY, "gate//ctest:ctest"],
                                "deps(deps(%s) ^ simple//systems/demo_tally/...)" % DEMO: [EVERY, TALLY],
                                "deps(deps(%s) ^ simple//systems/demo_front/...)" % DEMO: [EVERY]}),
}
STAND_IN = '''#!/usr/bin/env python3
import json, pathlib, struct, sys
def built(label):
    folder = pathlib.Path(label.split("//")[1].split(":")[0])
    text = "".join(path.read_text() for path in sorted(folder.glob("*.c")))
    return "".join(line for line in text.splitlines(True) if not line.startswith("//")).encode()
if sys.argv[1] == "uquery":
    answers = json.loads(pathlib.Path("answers.json").read_text())
    print("\\n".join(answers[sys.argv[-1].removeprefix("kind('cxx_library', ").removesuffix(")")]))
if sys.argv[1] == "build":
    labels = [word for word in sys.argv if word.startswith("simple//")]
    pathlib.Path("buck-out").mkdir(exist_ok=True)
    for index, label in enumerate(labels):
        place = pathlib.Path("buck-out", str(index)).resolve()
        head = b"\\x7fELF\\x02\\x01" + bytes(26) + struct.pack("<Q", 64) + bytes(14) + struct.pack("<HH", 56, 1) + bytes(6)
        head += struct.pack("<IIQQQQQQ", 1, 6, 0, 0, 0, 0, 4096, 0)
        whole = b"".join(built(one) for one in labels)
        place.write_bytes(head + whole if index == 0 else built(label))
        print(label, place)
'''
LOG_STAND_IN = '''#!/usr/bin/env python3
import json, os, pathlib, struct, sys
with open(os.environ["WHATSHIPS_LOG"], "a", encoding="utf-8") as out:
    out.write(json.dumps({"cwd": str(pathlib.Path.cwd()), "args": sys.argv[1:]}) + "\\n")
if sys.argv[1] == "uquery":
    answers = json.loads(pathlib.Path("answers.json").read_text())
    print("\\n".join(answers[sys.argv[-1].removeprefix("kind('cxx_library', ").removesuffix(")")]))
if sys.argv[1] == "build":
    labels = [word for word in sys.argv if word.startswith("simple//")]
    pathlib.Path("buck-out").mkdir(exist_ok=True)
    for index, label in enumerate(labels):
        place = pathlib.Path("buck-out", str(index)).resolve()
        if label == "simple//tools/whatships:whatships-compare":
            place.write_text("#!/usr/bin/env python3\\nimport sys\\nsys.exit(0)\\n", encoding="utf-8")
            place.chmod(0o755)
        else:
            head = b"\\x7fELF\\x02\\x01" + bytes(26) + struct.pack("<Q", 64) + bytes(14) + struct.pack("<HH", 56, 1) + bytes(6)
            place.write_bytes(head + struct.pack("<IIQQQQQQ", 1, 6, 0, 0, 0, 0, 4096, 0))
        print(label, place)
'''


def elf(heads, size=56):
    table = b"".join(struct.pack("<IIQQQQQQ", kind, flags, 0, 0, 0, stored, room, 0) for kind, flags, stored, room in heads)
    return b"\x7fELF\x02\x01" + bytes(26) + struct.pack("<Q", 64) + bytes(14) + struct.pack("<HH", size, len(heads)) + bytes(6) + table


class Rooms(unittest.TestCase):
    def test_every_writable_part_counts_with_its_zeros(self):
        program = elf([(1, 5, 900, 900), (1, 6, 5000, 5424), (6, 6, 1, 1), (1, 6, 10, 10714784)])
        self.assertEqual(whatships.rooms(program), [5424, 10714784])

    def test_a_file_that_is_no_program_is_refused(self):
        good = elf([(1, 6, 1, 1)])
        for program in (b"", b"!<arch>\n" * 20, good[:-1], elf([(1, 6, 1, 1)], size=32), elf([(1, 5, 1, 1)]), elf([])):
            with self.subTest(size=len(program)), self.assertRaises(whatships.Stop):
                whatships.rooms(program)


class Repository(unittest.TestCase):
    def setUp(self):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        self.place = pathlib.Path(place.name)
        self.root = self.place / "root"
        (self.place / "buck2").write_text(STAND_IN, encoding="utf-8")
        (self.place / "buck2").chmod(0o755)
        self.pin = self.commit(self.root / "gate", {"rules.txt": "rules\n"})
        os.environ["WHATSHIPS_BUCK2"] = str(self.place / "buck2")
        self.addCleanup(os.environ.pop, "WHATSHIPS_BUCK2")
        self.base = self.commit(self.root, FILES)

    def git(self, folder, *words):
        command = ["git", "-c", "user.name=a", "-c", "user.email=a@example.com", "-C", str(folder), *words]
        return subprocess.run(command, check=True, capture_output=True, text=True).stdout.strip()

    def commit(self, folder, files):
        folder.mkdir(parents=True, exist_ok=True)
        self.git(folder, "init", "-q")
        for name, text in files.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_text(text, encoding="utf-8")
            self.git(folder, "add", name)
        if folder == self.root:
            self.git(folder, "update-index", "--add", "--cacheinfo", "160000,%s,gate" % self.pin)
        self.git(folder, "commit", "-q", "-m", "one")
        return self.git(folder, "rev-parse", "HEAD")

    def parts(self, head):
        """The rows of both snapshots, without the digests that are equal in both."""
        for name, commit in (("before", self.base), ("after", head)):
            whatships.snapshot(self.root, commit, self.place / "tree", self.place / name)
        before, after = [(self.place / name).read_text().splitlines()[1:] for name in ("before", "after")]
        return [row.rsplit(" ", 1)[0] for row in after if row not in before]

    def test_a_snapshot_has_every_row(self):
        text = whatships.snapshot(self.root, self.base, self.place / "tree", self.place / "one").read_text()
        rows = [" ".join(row.split()[:3]) for row in text.splitlines()]
        self.assertEqual(rows[0], "ships 1 " + self.base)
        self.assertTrue(rows[1].startswith("app demo "))
        self.assertEqual(rows[2:], ["room 4096", "part - apps/demo/root:demo", "part - lib/rt/step:step",
                                    "part - systems/demo_tally/counter:counter", "part demo_front lib/rt/step:step",
                                    "part tally lib/rt/step:step", "part tally systems/demo_tally/counter:counter", "end"])

    def test_a_comment_changes_only_the_row_of_its_folder(self):
        self.assertEqual(self.parts(self.commit(self.root, {"lib/rt/step/step.c": "// new words\nstep\n"})), ["part - lib/rt/step:step"])

    def test_a_header_that_only_its_users_see_names_its_folder(self):
        self.base = self.commit(self.root, {"lib/rt/step/step.h": "enum { STEP_MOST = 3 };\n"})
        head = self.commit(self.root, {"lib/rt/step/step.h": "enum { STEP_MOST = 4 };\n", "systems/demo_tally/counter/counter.c": "counter 4\n"})
        self.assertEqual(self.parts(head), ["app demo", "part - lib/rt/step:step", "part - systems/demo_tally/counter:counter",
                                            "part tally systems/demo_tally/counter:counter"])

    def test_a_library_of_no_system_shows_its_header_and_its_archive(self):
        alone = json.loads(FILES["answers.json"])
        alone["deps(%s)" % DEMO].append("simple//lib/rt/alone:alone")
        self.base = self.commit(self.root, {"answers.json": json.dumps(alone), "lib/rt/alone/alone.c": "alone\n", "lib/rt/alone/alone.h": "3\n"})
        self.assertEqual(self.parts(self.commit(self.root, {"lib/rt/alone/alone.h": "4\n"})), ["part - lib/rt/alone:alone"])
        label, tree, archives = "simple//lib/rt/alone:alone", self.place / "tree", (b"one", b"two")
        rows = []
        for archive in archives:
            (self.place / "archive").write_bytes(archive)
            (self.place / "program").write_bytes(elf([(1, 6, 1, 1)]))
            made = {DEMO: self.place / "program", EVERY: None, TALLY: None, label: self.place / "archive"}
            with unittest.mock.patch.object(whatships, "outputs", return_value=made):
                rows.append([row for row in whatships.rows_of(tree, "demo", DEMO) if "alone" in row])
        self.assertEqual([len(found) for found in rows], [1, 1])
        self.assertNotEqual(rows[0], rows[1])

    def test_a_folder_ends_where_another_package_or_its_tests_begin(self):
        self.base = self.commit(self.root, {"lib/rt/step/inner/BUCK": "rules\n", "lib/rt/step/inner/inner.h": "3\n", "lib/rt/step/part/tests/one.h": "3\n",
                                            "lib/rt/step/part/part.h": "3\n", "lib/rt/step/README.md": "words\n"})
        self.assertEqual(self.parts(self.commit(self.root, {"lib/rt/step/inner/inner.h": "4\n", "lib/rt/step/README.md": "other\n",
                                                            "lib/rt/step/part/tests/one.h": "4\n"})), [])
        self.assertEqual(self.parts(self.commit(self.root, {"lib/rt/step/inner/inner.h": "3\n", "lib/rt/step/README.md": "words\n",
                                                            "lib/rt/step/part/tests/one.h": "3\n", "lib/rt/step/part/part.h": "4\n"})),
                         ["part - lib/rt/step:step"])

    def test_a_changed_library_stands_under_all_its_systems(self):
        self.assertEqual(self.parts(self.commit(self.root, {"lib/rt/step/step.c": "other\n"})),
                         ["app demo", "part - lib/rt/step:step", "part demo_front lib/rt/step:step", "part tally lib/rt/step:step"])

    def test_the_folder_of_the_program_itself_is_seen(self):
        self.assertEqual(self.parts(self.commit(self.root, {"apps/demo/root/main.c": "other\n"})), ["app demo", "part - apps/demo/root:demo"])
        self.assertEqual(self.parts(self.commit(self.root, {"apps/demo/root/main.c": "main\n", "apps/demo/root/README.md": "words\n",
                                                            "apps/demo/root/tests/one.c": "test\n"})), [])

    def test_a_wrong_commit_is_said(self):
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors):
            self.assertEqual(whatships.main(["--root", str(self.root), "--program", "true", "nothing", self.base]), 3)
        self.assertIn("rev-parse", errors.getvalue())

    def test_the_answer_of_the_program_is_the_answer(self):
        for program, code in (("true", 0), ("false", 1)):
            words = ["--root", str(self.root), "--work", str(self.place / "work"), "--program", program, self.base, self.base]
            self.assertEqual(whatships.main(words), code)

    def test_omitting_program_builds_in_work_and_leaves_root_clean(self):
        log, logger = self.place / "buck.log", self.place / "buck2-log"
        logger.write_text(LOG_STAND_IN, encoding="utf-8")
        logger.chmod(0o755)
        os.environ["WHATSHIPS_BUCK2"], os.environ["WHATSHIPS_LOG"] = str(logger), str(log)
        self.addCleanup(os.environ.pop, "WHATSHIPS_LOG", None)
        work = (self.place / "work").resolve()
        self.assertEqual(whatships.main(["--root", str(self.root), "--work", str(work), self.base, self.base]), 0)
        self.assertFalse((self.root / "buck-out").exists())
        calls = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()]
        tree = str(work / "tree")
        self.assertTrue(calls and all(call["cwd"] == tree for call in calls))
        builds = [call for call in calls if call["args"][0] == "build" and whatships.COMPARE in call["args"]]
        self.assertEqual(len(builds), 1)
        self.assertEqual(calls[-1], {"cwd": tree, "args": ["kill"]})


if __name__ == "__main__":
    unittest.main()
