"""Tests of tools/oldreach.py on small scratch trees: a user of old code outside the old side is a finding unless the
allow list names it, an allow entry that matches nothing is a finding, and this repository has none."""

import os
import subprocess
import tempfile
import unittest

from fixturetree import REPOSITORY, TOOLS

SCRIPT = os.path.join(TOOLS, "oldreach.py")
OLD = 'c_library(name = "alerts", srcs = ["alerts.c"])\n'
TOOL = 'c_library(name = "kit", srcs = ["kit.c"], deps = ["//systems/club/notify/alerts:alerts"])\n'
USER = 'c_test(name = "kit_test", srcs = ["kit_test.c"], deps = ["//tools/thing:kit"])\n'
NEW = 'c_library(name = "fresh", srcs = ["fresh.c"])\nc_test(name = "fresh_test", srcs = ["t.c"], deps = [":fresh"])\n'


def run(root):
    result = subprocess.run(["python3", "-I", "-B", SCRIPT, "--root", root], capture_output=True, text=True,
                            check=False)
    return result.returncode, result.stdout + result.stderr


class Tree:

    def __init__(self, files):
        self.scratch = tempfile.TemporaryDirectory()
        self.root = self.scratch.name
        for path, text in files.items():
            full = os.path.join(self.root, path)
            os.makedirs(os.path.dirname(full), exist_ok=True)
            with open(full, "w", encoding="utf-8") as handle:
                handle.write(text)

    def __enter__(self):
        return self.root

    def __exit__(self, *details):
        self.scratch.cleanup()


def files(tool=TOOL, allow=None):
    out = {"systems/club/notify/alerts/BUCK": OLD, "tools/thing/BUCK": tool + USER, "lib/fresh/BUCK": NEW}
    if allow is not None:
        out["tools/parity/oldreach.txt"] = allow
    return out


ALLOW = "# kit\n//tools/thing:kit T698b the kit\n//tools/thing:kit_test T698b on the kit\n"


class OldReach(unittest.TestCase):

    def test_an_unlisted_user_of_old_code_is_a_finding_with_its_chain(self):
        with Tree(files()) as root:
            code, output = run(root)
        self.assertEqual(code, 1, output)
        self.assertIn("old-reach //tools/thing:kit: reaches old code through //systems/club/notify/alerts:alerts", output)
        self.assertIn("old-reach //tools/thing:kit_test: reaches old code through //tools/thing:kit -> "
                      "//systems/club/notify/alerts:alerts", output)
        self.assertNotIn("fresh", output)
        self.assertNotIn("old-reach //systems/club", output)

    def test_listed_users_pass(self):
        with Tree(files(allow=ALLOW)) as root:
            code, output = run(root)
        self.assertEqual(code, 0, output)
        self.assertIn("2 outside the old side reach old code, 2 allow entries; 0 findings", output)

    def test_a_pattern_entry_covers_every_matching_target(self):
        with Tree(files(allow="//tools/thing:kit* T698b the kit and its test\n")) as root:
            self.assertEqual(run(root)[0], 0)

    def test_an_entry_whose_target_no_longer_reaches_old_code_is_stale(self):
        tool = 'c_library(name = "kit", srcs = ["kit.c"])\n'
        with Tree(files(tool=tool, allow=ALLOW)) as root:
            code, output = run(root)
        self.assertEqual(code, 1, output)
        self.assertIn("stale-allow tools/parity/oldreach.txt:2: '//tools/thing:kit' (T698b)", output)
        self.assertIn("stale-allow tools/parity/oldreach.txt:3: '//tools/thing:kit_test' (T698b)", output)

    def test_an_entry_whose_target_no_longer_exists_is_stale(self):
        allow = ALLOW + "//tools/gone:gone_test T695a deleted\n"
        with Tree(files(allow=allow)) as root:
            code, output = run(root)
        self.assertEqual(code, 1, output)
        self.assertIn("stale-allow tools/parity/oldreach.txt:4: '//tools/gone:gone_test' (T695a)", output)

    def test_every_old_root_counts_as_old(self):
        for root_package in ("systems/club", "systems/club/base/kit"):
            tool = f'c_library(name = "kit", srcs = ["kit.c"], exported_deps = ["//{root_package}:x"])\n'
            with self.subTest(root=root_package), Tree(files(tool=tool)) as root:
                self.assertIn("old-reach //tools/thing:kit:", run(root)[1])

    def test_a_deleted_root_no_longer_counts_as_old(self):
        for root_package in ("tools/parity/old", "tools/dump/old", "tools/bench/phase3"):
            tool = f'c_library(name = "kit", srcs = ["kit.c"], exported_deps = ["//{root_package}:x"])\n'
            with self.subTest(root=root_package), Tree(files(tool=tool)) as root:
                self.assertNotIn("old-reach", run(root)[1])

    def test_a_list_assigned_earlier_and_a_sum_are_read(self):
        tool = 'OLD = ["//systems/club/notify/alerts"]\nc_library(name = "kit", srcs = ["k.c"], deps = [] + OLD)\n'
        with Tree(files(tool=tool)) as root:
            self.assertIn("old-reach //tools/thing:kit:", run(root)[1])

    def test_an_entry_without_a_phase_six_step_is_an_input_error(self):
        for line in ("//tools/thing:kit soon the kit\n", "tools/thing:kit T698b no cell\n", "//tools/thing:kit T698b\n"):
            with self.subTest(line=line), Tree(files(allow=line)) as root:
                code, output = run(root)
                self.assertEqual(code, 2, output)
                self.assertIn("oldreach: tools/parity/oldreach.txt:1:", output)

    def test_a_buck_file_that_does_not_parse_is_an_input_error(self):
        with Tree(dict(files(), **{"lib/broken/BUCK": "c_library(name = \n"})) as root:
            code, output = run(root)
        self.assertEqual(code, 2, output)
        self.assertIn("lib/broken/BUCK", output)

    def test_this_repository_has_no_finding(self):
        code, output = run(REPOSITORY)
        self.assertEqual(code, 0, output)
        self.assertIn("; 0 findings", output)


if __name__ == "__main__":
    unittest.main()
