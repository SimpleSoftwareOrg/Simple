import os
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import rows_kit

TARGETS = ["lib/ds/due:due_at_test", "lib/ds/due:due_end_test", "lib/ds/due:due_fuzz"]
HOUSE = ["check:evlock-lint", "check:evborders", "check:evlimits", "check:tagtypedefs"]


def versions_of(root, names, gate=None):
    args = ["--root", root, "version"]
    if gate is not None:
        args += ["--gate", gate]
    args += names
    result = rows_kit.run_cli(*args)
    if result.returncode != 0:
        return result.returncode, result.stdout, result.stderr
    mapping = dict(line.split("\t") for line in result.stdout.splitlines())
    return result.returncode, mapping, result.stderr


class VersionTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = pathlib.Path(folder.name)
        self.root = self.base / "tree"
        rows_kit.tree(self.root)
        code, self.start, err = versions_of(self.root, TARGETS + HOUSE)
        self.assertEqual(code, 0, err)
        self.assertTrue(self.start["lib/ds/due:due_at_test"].startswith("a4cfbf95"))
        self.assertTrue(self.start["lib/ds/due:due_end_test"].startswith("f72d80b3"))
        self.assertTrue(self.start["lib/ds/due:due_fuzz"].startswith("7ec6bbc5"))
        self.assertTrue(self.start["check:evlock-lint"].startswith("ace2b92a"))
        self.assertTrue(self.start["check:evborders"].startswith("620d0278"))

    def changed(self, updates, names=TARGETS):
        rows_kit.tree(self.root, updates)
        code, mapping, err = versions_of(self.root, names)
        self.assertEqual(code, 0, err)
        return mapping

    def test_a_change_of_the_product_keeps_the_version_of_the_test(self):
        after = self.changed({"lib/ds/due/src/due.c": "int due(void) { return 2; }\n", "lib/ds/due/due.h": "int due(int);\n"})
        self.assertEqual(after, {name: self.start[name] for name in TARGETS})

    def test_a_changed_test_file_gives_a_new_one(self):
        (self.root / "lib/ds/due/tests/due_at_test.c").write_text("at noon\n")
        code, after, err = versions_of(self.root, TARGETS)
        self.assertEqual(code, 0, err)
        self.assertNotEqual(after["lib/ds/due:due_at_test"], self.start["lib/ds/due:due_at_test"])
        self.assertEqual(after["lib/ds/due:due_end_test"], self.start["lib/ds/due:due_end_test"])
        self.assertEqual(after["lib/ds/due:due_fuzz"], self.start["lib/ds/due:due_fuzz"])

        (self.root / "lib/ds/due/tests/due_kit.c").write_text("kit changed\n")
        code, kit_c, err = versions_of(self.root, TARGETS)
        self.assertEqual(code, 0, err)
        self.assertNotEqual(kit_c["lib/ds/due:due_at_test"], after["lib/ds/due:due_at_test"])
        self.assertEqual(kit_c["lib/ds/due:due_end_test"], self.start["lib/ds/due:due_end_test"])
        self.assertEqual(kit_c["lib/ds/due:due_fuzz"], self.start["lib/ds/due:due_fuzz"])

        (self.root / "lib/ds/due/tests/due_kit.h").write_text("kit head changed\n")
        code, kit_h, err = versions_of(self.root, TARGETS)
        self.assertEqual(code, 0, err)
        for name in TARGETS:
            self.assertNotEqual(kit_h[name], kit_c[name], name)

    def test_another_flag_in_its_rule_gives_a_new_one(self):
        flagged = rows_kit.BUCK.replace('+ KIT, deps = [":due"]', '+ KIT, deps = [":due"], threads = "yes"')
        after = self.changed({"lib/ds/due/BUCK": flagged})
        self.assertNotEqual(after["lib/ds/due:due_at_test"], self.start["lib/ds/due:due_at_test"])
        self.assertEqual(after["lib/ds/due:due_end_test"], self.start["lib/ds/due:due_end_test"])
        self.assertEqual(after["lib/ds/due:due_fuzz"], self.start["lib/ds/due:due_fuzz"])

        reformatted = rows_kit.BUCK.replace('"], deps = [":due"])', '"],\n    deps = [":due"],\n)')
        same = self.changed({"lib/ds/due/BUCK": reformatted})
        self.assertEqual(same, {name: self.start[name] for name in TARGETS})

    def test_a_house_rule(self):
        (self.root / "tools/evlock.py").write_text("import os\nimport sys\n")
        code, after_lock, err = versions_of(self.root, HOUSE)
        self.assertEqual(code, 0, err)
        for name in ("check:evlock-lint", "check:evborders", "check:evlimits"):
            self.assertNotEqual(after_lock[name], self.start[name], name)
        self.assertEqual(after_lock["check:tagtypedefs"], self.start["check:tagtypedefs"])

        (self.root / "tools/evlimits.py").write_text("import evlock\nimport os\n")
        code, after_limits, err = versions_of(self.root, HOUSE)
        self.assertEqual(code, 0, err)
        self.assertNotEqual(after_limits["check:evlimits"], after_lock["check:evlimits"])
        for name in ("check:evlock-lint", "check:evborders", "check:tagtypedefs"):
            self.assertEqual(after_limits[name], after_lock[name], name)

    def test_what_has_no_version(self):
        code, out, _ = versions_of(self.root, ["lib/ds/due:missing_test"])
        self.assertEqual(code, 2)
        self.assertEqual(out, "")

        code, out, _ = versions_of(self.root, ["check:clone"])
        self.assertEqual(code, 2)
        self.assertEqual(out, "")

        gate = self.base / "gate.jsonl"
        gate.write_text(rows_kit.GATE_LINES)
        code, mapping, err = versions_of(self.root, ["check:clone"], gate=gate)
        self.assertEqual(code, 0, err)
        self.assertEqual(mapping["check:clone"], "cd" * 32)

        bad_buck = rows_kit.BUCK.replace('srcs = ["tests/due_end_test.c"]', 'srcs = glob(["tests/due_end_test.c"])')
        rows_kit.tree(self.root, {"lib/ds/due/BUCK": bad_buck})
        code, out, _ = versions_of(self.root, ["lib/ds/due:due_end_test"])
        self.assertEqual(code, 2)
        self.assertEqual(out, "")


if __name__ == "__main__":
    unittest.main()
