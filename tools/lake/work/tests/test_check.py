"""python3 -I -B tools/lake/work/tests/test_check.py -v: every table of the lake begins with the four keys. DuckDB comes through uv, offline."""

import os
import pathlib
import sys
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    os.execvp(os.environ.get("LAKE_UV") or "uv", [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                                                  "python", "-I", "-B", str(HERE / "test_check.py")] + sys.argv[1:])

import check
import workkit

ANSWER_REASON = "one row for each answer of a model, in the columns of usage_answer; belongs joins it by its session"


class Check(unittest.TestCase):
    def setUp(self):
        self.home = workkit.make_world(self)
        self.conf = str(self.home / "work.conf")

    def run_check(self, exceptions=None):
        runner = check.run_check if exceptions is None else lambda arguments: check.run_check(arguments, str(exceptions))
        return workkit.call(__file__, [self.conf], runner)

    def test_the_lake_is_good(self):
        code, output, error = self.run_check()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(output.splitlines(), [
            "actions\tgood\t0 of 1 files\t",
            "builds\tgood\t0 of 1 files\t",
            "commands\tgood\t0 of 1 files\t",
            "commits\tgood\t0 of 1 files\t",
            "jobs\tgood\t0 of 1 files\t",
            "things\tgood\t0 of 1 files\t",
            "toolcalls\tgood\t0 of 1 files\t",
            "answers\texcepted\t1 of 1 files\t" + ANSWER_REASON,
        ])

    def test_a_table_without_keys_is_red(self):
        workkit.put(self.home, "newtable", "2026-01-20", "SELECT 1 AS id, TIMESTAMP '2026-01-20' AS time")
        code, output, error = self.run_check()
        self.assertEqual((code, error), (8, ""))
        self.assertIn("newtable\tred\t1 of 1 files\t", output.splitlines())

    def test_the_order_of_the_columns_counts(self):
        workkit.put(self.home, "turned", "2026-01-20",
                    "SELECT TIMESTAMP '2026-01-20' AS time, 'blue' AS machine, NULL::VARCHAR AS run, NULL::VARCHAR AS ticket")
        code, output, error = self.run_check()
        self.assertEqual((code, error), (8, ""))
        self.assertIn("turned\tred\t1 of 1 files\t", output.splitlines())

    def test_a_needless_exception_is_red(self):
        workkit.put(self.home, "minute", "2026-01-20",
                    "SELECT 'blue' AS machine, NULL::VARCHAR AS run, NULL::VARCHAR AS ticket, TIMESTAMP '2026-01-20' AS time")
        code, output, error = self.run_check()
        self.assertEqual((code, error), (8, ""))
        self.assertIn("minute\tneedless\t0 of 1 files\tminute values made from measure", output.splitlines())

    def test_one_old_file_is_enough(self):
        workkit.put(self.home, "jobs", "2026-01-21",
                    "SELECT 'blue' AS machine, TIMESTAMP '2026-01-21' AS time, NULL::VARCHAR AS ticket, 0 AS exit")
        code, output, error = self.run_check()
        self.assertEqual((code, error), (8, ""))
        self.assertIn("jobs\tred\t1 of 2 files\t", output.splitlines())

    def test_the_list_of_exceptions_is_checked(self):
        path = self.home / "list"
        for text in ("jobs\tten letters or more\njobs\tten letters or more\n", "jobs\t123456789\n"):
            path.write_text(text, encoding="ascii")
            code, output, _ = self.run_check(path)
            self.assertEqual((code, output), (2, ""))

    def test_exceptions_without_newline_and_missing(self):
        workkit.put(self.home, "newtable", "2026-01-20", "SELECT 1 AS id, TIMESTAMP '2026-01-20' AS time")
        path = self.home / "no_nl"
        path.write_text("answers\t" + ANSWER_REASON + "\nnewtable\taccepted without newline", encoding="ascii")
        code, output, error = self.run_check(path)
        self.assertEqual((code, error), (0, ""))
        self.assertIn("newtable\texcepted\t1 of 1 files\taccepted without newline", output.splitlines())
        code, output, error = self.run_check(self.home / "missing")
        self.assertEqual((code, output), (2, ""))
        self.assertNotEqual(error, "")

    def test_raw_and_work_are_not_tables(self):
        workkit.put(self.home, "raw", "2026-01-20", "SELECT 1 AS x")
        workkit.put(self.home, "work", "2026-01-20", "SELECT 1 AS x")
        code, output, error = self.run_check()
        self.assertEqual((code, error), (0, ""))
        names = [line.split("\t")[0] for line in output.splitlines()]
        self.assertNotIn("raw", names)
        self.assertNotIn("work", names)

    def test_every_exception_has_a_reason(self):
        reasons = check.read_exceptions(check.LIST)
        self.assertEqual(sorted(reasons), ["answers", "measure", "minute"])
        self.assertTrue(all(len(reason) >= 10 for reason in reasons.values()))


if __name__ == "__main__":
    unittest.main()
