import os
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import rows_kit

from rows_kit import row_said


class BlockTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = pathlib.Path(folder.name)
        self.root = self.base / "tree"
        rows_kit.tree(self.root)
        self.green = self.base / "green.jsonl"
        self.green.write_text(rows_kit.GREEN_RESULTS)
        self.red = self.base / "red.jsonl"
        self.red.write_text(rows_kit.RED_RESULTS)
        self.runs = self.base / "runs.tsv"

    def call_block(self, content, *extra):
        self.runs.write_text(content)
        return rows_kit.run_cli("--root", self.root, "block", self.runs, *extra)

    def test_the_stored_examples(self):
        expected = (rows_kit.EXAMPLES / "expected.tsv").read_bytes()
        result = rows_kit.run_cli(
            "--root", self.root, "block", "runs.tsv", "--required", "11", *rows_kit.COMMON_OPTIONS, cwd=rows_kit.EXAMPLES
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.encode("utf-8"), expected)

    def test_a_missing_check_makes_the_block_not_complete(self):
        content = "".join([
            f"test\tlib/ds/due:due_at_test\t{self.green}\t10\t20\talways\n",
            f"test\tlib/ds/due:due_end_test\t{self.green}\t10\t20\talways\n",
            f"random\tlib/ds/due:due_fuzz\t{self.base / 'missing'}\t10\t20\talways\n",
        ])
        ok = self.call_block(content, "--required", "5", "--stored", "2", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(ok.returncode, 0, ok.stderr)
        self.assertTrue(ok.stdout.splitlines()[-1].endswith("\t3\tcomplete"))

        short = self.call_block(content, "--required", "6", "--stored", "2", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(short.returncode, 1)
        self.assertTrue(short.stdout.splitlines()[-1].endswith("\t3\tnot complete"))

        missing = self.call_block(content, "--stored", "2", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(missing.returncode, 1)
        self.assertTrue(missing.stdout.splitlines()[-1].endswith("\t3\tnot complete"))

    def test_two_builds_are_one_run(self):
        first = f"test\tlib/ds/due:due_at_test\t{self.green}\t10\t40\talways\n"
        second = f"test\tlib/ds/due:due_at_test\t{self.red}\t30\t50\talways\n"
        for content in (first + second, second + first):
            result = self.call_block(content, "--required", "1", *rows_kit.COMMON_OPTIONS)
            self.assertEqual(result.returncode, 0, result.stderr)
            checks = [line.split("\t") for line in result.stdout.splitlines() if line.startswith("check\t")]
            self.assertEqual(len(checks), 1)
            self.assertEqual(checks[0][4:], ["40", "90", "2", "1", row_said.RED, "always"])

        unknown_cpu = f"test\tlib/ds/due:due_at_test\t{self.green}\t-\t40\talways\n" + second
        result = self.call_block(unknown_cpu, "--required", "1", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(result.returncode, 0, result.stderr)
        fields = [line.split("\t") for line in result.stdout.splitlines() if line.startswith("check\t")][0]
        self.assertEqual(fields[4], "-")
        self.assertEqual(fields[5], "90")

        two_reasons = first + f"test\tlib/ds/due:due_at_test\t{self.red}\t30\t50\tdrawn\n"
        result = self.call_block(two_reasons, "--required", "1", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")

    def test_the_corner(self):
        gate = self.base / "gate.jsonl"
        gate.write_text(rows_kit.GATE_LINES)
        content = "".join([
            f"test\ttools/x:one_test\t{self.green}\t1\t2\talways\n",
            f"gate\tlib/ds/due\t{gate}\t-\t-\talways\n",
        ])
        result = self.call_block(content, "--required", "3", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(result.returncode, 0, result.stderr)
        corners = {line.split("\t")[1]: line.split("\t")[6] for line in result.stdout.splitlines() if line.startswith("check\t")}
        self.assertEqual(corners["tools/x:one_test"], "1")
        self.assertEqual(corners["check:structure"], "2")

        for packages in ("lib/ds/due,lib/fmt/line", "lib/ds/due,lib/ds/ring", "-"):
            multi = self.call_block(f"gate\t{packages}\t{gate}\t-\t-\talways\n", "--required", "2", *rows_kit.COMMON_OPTIONS)
            self.assertEqual(multi.returncode, 0, multi.stderr)
            found = {line.split("\t")[6] for line in multi.stdout.splitlines() if line.startswith("check\t")}
            self.assertEqual(found, {"1"})

        for second, corner in (("lib/ds/due", "2"), ("lib/ds/ring", "1"), ("-", "1")):
            for packages in (("lib/ds/due", second), (second, "lib/ds/due")):
                lines = "".join(f"gate\t{package}\t{gate}\t-\t-\talways\n" for package in packages)
                twice = self.call_block(lines, "--required", "2", *rows_kit.COMMON_OPTIONS)
                found = {line.split("\t")[6] for line in twice.stdout.splitlines() if line.startswith("check\t")}
                self.assertEqual(found, {corner}, packages)

        (self.root / "tools/checks/corners.tsv").unlink()
        no_table = self.call_block(f"gate\tlib/ds/due\t{gate}\t-\t-\talways\n", "--required", "2", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(no_table.returncode, 0, no_table.stderr)
        found = {line.split("\t")[6] for line in no_table.stdout.splitlines() if line.startswith("check\t")}
        self.assertEqual(found, {"-"})

    def test_left_out_and_not_built(self):
        content = "".join([
            "left out\tlib/ds/due:due_at_test\t-\t-\t-\tdrawn\n",
            "did not build\tlib/ds/due:gone_test\t-\t-\t-\talways\n",
        ])
        result = self.call_block(content, "--required", "2", *rows_kit.COMMON_OPTIONS)
        self.assertEqual(result.returncode, 0, result.stderr)
        checks = {line.split("\t")[1]: line.split("\t") for line in result.stdout.splitlines() if line.startswith("check\t")}
        self.assertEqual(checks["lib/ds/due:due_at_test"][3], "-")
        self.assertEqual(checks["lib/ds/due:due_at_test"][7:10], ["0", row_said.LEFT_OUT, "drawn"])
        self.assertEqual(checks["lib/ds/due:gone_test"][2], "-")
        self.assertEqual(checks["lib/ds/due:gone_test"][3], "-")
        self.assertEqual(checks["lib/ds/due:gone_test"][7:10], ["0", row_said.NOT_BUILT, "always"])

    def test_wrong_runs_and_words(self):
        bad_runs = [
            f"test\tlib/ds/due:due_at_test\t{self.green}\t10\t20\n",
            f"test\t//lib/ds/due:x\t{self.green}\t10\t20\talways\n",
            f"test\tlib/ds/due:due_at_test\t{self.green}\t10\t20\toften\n",
            f"house\t-\t{self.green}\t10\t20\talways\n",
        ]
        for line in bad_runs:
            result = self.call_block(line, "--required", "1", *rows_kit.COMMON_OPTIONS)
            self.assertEqual(result.returncode, 2, line)
            self.assertEqual(result.stdout, "")

        good = f"test\tlib/ds/due:due_at_test\t{self.green}\t10\t20\talways\n"
        bad_args = [
            ("--place", "night"),
            ("--tree", "abc"),
            ("--time", "1", "--time", "2"),
            ("--edit", os.fsdecode(b"\xff")),
        ]
        for args in bad_args:
            result = self.call_block(good, *args)
            self.assertEqual(result.returncode, 2, args)
            self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
