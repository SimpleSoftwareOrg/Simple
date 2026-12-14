"""tools/dump/golden/full.sh: skipped without goldens, refused on a changed golden or a missing program (T694a)."""

import os
import shutil
import subprocess
import tempfile
import unittest

from fixturetree import REPOSITORY

SCRIPT = os.path.join(REPOSITORY, "tools", "dump", "golden", "full.sh")
HASHES = os.path.join(REPOSITORY, "tools", "dump", "golden", "full.sha256")
PROGRAMS = ("convert_check", "check_dump_new", "parity_new")


def run(bin_dir, golden):
    done = subprocess.run(["bash", SCRIPT, bin_dir, golden], capture_output=True, text=True, timeout=60,
                          env={"PATH": os.environ["PATH"], "TMPDIR": tempfile.gettempdir()})
    return done.returncode, done.stdout + done.stderr


class FullGoldenTest(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.mkdtemp()
        self.bin = os.path.join(self.scratch, "bin")
        os.mkdir(self.bin)
        for program in PROGRAMS:
            path = os.path.join(self.bin, program)
            with open(path, "w", encoding="utf-8") as handle:
                handle.write("#!/bin/sh\nexit 3\n")
            os.chmod(path, 0o755)

    def tearDown(self):
        shutil.rmtree(self.scratch)

    def golden_with_one_changed_file(self):
        golden = os.path.join(self.scratch, "golden")
        with open(HASHES, encoding="utf-8") as handle:
            first = handle.readline().split(None, 1)[1].strip()
        path = os.path.join(golden, first)
        os.makedirs(os.path.dirname(path))
        with open(path, "w", encoding="utf-8") as handle:
            handle.write("not the recorded bytes\n")
        return golden

    def test_without_goldens_the_check_is_skipped_and_says_so(self):
        code, output = run(self.bin, os.path.join(self.scratch, "absent"))
        self.assertEqual(code, 77, output)
        self.assertIn("full-golden: SKIP: no full-size goldens at", output)
        self.assertNotIn("FAIL", output)

    def test_a_golden_that_differs_from_its_hash_fails(self):
        code, output = run(self.bin, self.golden_with_one_changed_file())
        self.assertEqual(code, 1, output)
        self.assertIn("full-golden: FAIL: the goldens at", output)

    def test_a_missing_program_is_a_usage_error(self):
        os.remove(os.path.join(self.bin, "parity_new"))
        code, output = run(self.bin, self.golden_with_one_changed_file())
        self.assertEqual(code, 2, output)
        self.assertIn("parity_new is not an executable program", output)

    def test_every_hashed_file_lies_under_one_of_the_two_logs(self):
        with open(HASHES, encoding="utf-8") as handle:
            names = [line.split(None, 1)[1].strip() for line in handle if line.strip()]
        self.assertEqual(len(names), 62)
        self.assertTrue(all(name.startswith(("./days365/", "./fill/")) for name in names), names)


if __name__ == "__main__":
    unittest.main()
