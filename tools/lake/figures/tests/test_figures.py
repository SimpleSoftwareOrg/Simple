#!/usr/bin/env python3
"""figures.py on invented machines; needs the DuckDB of tools/lake/parquet in the cache of uv."""

import fcntl
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "figures.py"
UV = os.environ.get("LAKE_UV") or "uv"
START = [UV, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B"]
HEAD = "at_ms,span_ms,fold,seen,machine,cpu_size,cpu_free,whole"
FIRST = 1_800_000_000_000


class FiguresTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="figures-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.figures, self.lake = self.room / "figures", self.room / "lake"
        self.figures.mkdir()

    def lines(self, machine, name, *rows, head=HEAD, age=1000):
        folder = self.figures / machine
        folder.mkdir(exist_ok=True)
        path = folder / f"hw1m-{name}.csv"
        path.write_text(head + "\n" + "".join(row + "\n" for row in rows), encoding="ascii")
        stamp = path.stat().st_mtime - age
        os.utime(path, (stamp, stamp))

    def row(self, minute, machine, free=5):
        return f"{FIRST + 60000 * minute},60000,mean,60,{machine},10,{free},1"

    def run_tool(self, *words):
        return subprocess.run([*START, str(TOOL), *map(str, words)], capture_output=True, text=True, timeout=120, check=False)

    def add(self):
        ran = self.run_tool("add", self.figures, self.lake)
        self.assertEqual((ran.returncode, ran.stderr), (0, ""))

    def ask(self, text, *more):
        question = self.room / "question.sql"
        question.write_text(text, encoding="utf-8")
        ran = self.run_tool("ask", question, self.lake, *more)
        self.assertEqual((ran.returncode, ran.stderr), (0, ""))
        return [tuple(line.split("\t")) for line in ran.stdout.splitlines()[1:]]

    def test_lines_of_two_machines_and_two_days(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"), self.row(2, "one"))
        self.lines("two", "20270115T080000000", self.row(1, "two", ""))
        self.lines("one", "20270116T000000000", self.row(1440, "one"))
        self.add()
        self.assertEqual(sorted(path.name for path in (self.lake / "minutes").glob("[0-9]*")), ["20270115.parquet", "20270116.parquet"])
        self.assertEqual(self.ask("SELECT machine, count(*), count(cpu_free), min(time) FROM minutes GROUP BY 1 ORDER BY 1"),
                         [("one", "3", "3", "2027-01-15 08:01:00"), ("two", "1", "0", "2027-01-15 08:01:00")])

    def test_a_cut_line_is_left_out_and_a_double_one_counts_once(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"), self.row(1, "one"), self.row(2, "one")[:30])
        self.add()
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("1",)])

    def test_new_lines_come_in_and_an_old_day_stays(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.add()
        target = self.lake / "minutes" / "20270115.parquet"
        before = target.stat().st_ino
        self.add()
        self.assertEqual(target.stat().st_ino, before)
        self.lines("one", "20270115T080000000", self.row(1, "one"), self.row(2, "one"), )
        self.add()
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("2",)])
        self.lines("late", "20270115T080000000", self.row(1, "late"), age=9000)
        self.add()
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("3",)])
        (self.figures / "one" / "hw1m-20270115T080000000.csv").unlink()
        self.lines("late", "20270115T080000000", self.row(1, "late"), self.row(3, "late"))
        self.add()
        self.assertEqual(self.ask("SELECT machine, count(*) FROM minutes GROUP BY 1 ORDER BY 1"), [("late", "2"), ("one", "2")])

    def test_the_three_lines_of_a_minute_stay_and_a_line_with_a_wrong_end_goes(self):
        rows = [self.row(1, "one").replace("mean", fold) for fold in ("mean", "min", "max")]
        self.lines("one", "20270115T080000000", *rows, self.row(2, "one")[:-1] + "0")
        self.add()
        self.assertEqual(self.ask("SELECT string_agg(fold, ' ' ORDER BY fold) FROM minutes"), [("max mean min",)])

    def test_a_lost_day_is_written_again(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.add()
        (self.lake / "minutes" / "20270115.parquet").unlink()
        self.add()
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("1",)])

    def test_a_second_run_waits_for_the_first(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        (self.lake / "minutes").mkdir(parents=True)
        with open(self.lake / "minutes" / ".lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            with subprocess.Popen([*START, str(TOOL), "add", str(self.figures), str(self.lake)]) as child:
                with self.assertRaises(subprocess.TimeoutExpired):
                    child.wait(4)
                self.assertEqual(list((self.lake / "minutes").glob("*.parquet")), [])
                fcntl.flock(lock, fcntl.LOCK_UN)
                self.assertEqual(child.wait(60), 0)

    def test_two_at_once(self):
        self.lines("one", "20270115T080000000", *(self.row(minute, "one") for minute in range(500)))
        both = [subprocess.Popen([*START, str(TOOL), "add", str(self.figures), str(self.lake)]) for _ in range(4)]
        self.assertEqual([one.wait(120) for one in both], [0] * 4)
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("500",)])

    def test_a_newer_program_with_more_columns(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.lines("two", "20270115T080000000", self.row(1, "two")[:-1] + "7,1", head=HEAD.replace("whole", "extra,whole"))
        self.add()
        self.assertEqual(self.ask("SELECT machine, extra FROM minutes ORDER BY 1"), [("one", ""), ("two", "7")])

    def test_other_files_are_refused_or_passed_over(self):
        self.lines("one", "20270115T080000000", "x", head="something,else")
        ran = self.run_tool("add", self.figures, self.lake)
        self.assertEqual(ran.returncode, 2)
        self.assertIn("another first line", ran.stderr)
        self.lines("one", "20270114T080000000", "x", head="something,else")
        self.lines("one", "20270116T080000000", self.row(1500, "one"))
        self.assertEqual(self.run_tool("add", self.figures, self.lake).returncode, 2)
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("1",)])
        (self.figures / "one" / "hw1m-20270114T080000000.csv").write_bytes(b"\xff\xfe\x80\n")
        self.lines("one", "20270117T080000000", self.row(3000, "one"))
        self.assertEqual(self.run_tool("add", self.figures, self.lake).returncode, 2)
        self.assertEqual(self.ask("SELECT count(*) FROM minutes"), [("2",)])
        (self.figures / "one" / "hw1m-20270114T080000000.csv").unlink()
        (self.figures / "one" / "hw1m-20270117T080000000.csv").unlink()
        (self.lake / "minutes" / "20270117.parquet").unlink()
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        (self.figures / "one" / "hw1m-x.csv").write_text("x", encoding="ascii")
        self.add()

    def test_events_and_views_beside_the_figures(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.add()
        folder = self.room / "events" / "1" / "4096" / "2027-01-15"
        folder.mkdir(parents=True)
        make = f"import duckdb; duckdb.sql(\"COPY (SELECT 4096 AS kind, {FIRST * 1000 + 61_000_000} AS time_us) TO '{folder}/part-1-1.parquet'\")"
        subprocess.run([*START, "-c", make], check=True, timeout=120, capture_output=True)
        views = self.room / "views.sql"
        views.write_text("CREATE VIEW begun AS SELECT make_timestamp(time_us) AS time FROM events WHERE kind = 4096;", encoding="utf-8")
        text = "SELECT minutes.time, count(*) FROM minutes JOIN begun ON date_trunc('minute', begun.time) = minutes.time GROUP BY 1"
        self.assertEqual(self.ask(text, self.room / "events", views), [("2027-01-15 08:01:00", "1")])

    def test_a_file_without_a_question(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.add()
        (self.room / "empty.sql").write_text("", encoding="utf-8")
        self.assertEqual(self.run_tool("ask", self.room / "empty.sql", self.lake).returncode, 2)

    def test_wrong_calls(self):
        for words, code in ((("add",), 1), (("sum", "x", "y"), 1), (("add", self.room / "none", self.lake), 2), (("ask", self.room / "none", self.lake), 2)):
            self.assertEqual(self.run_tool(*words).returncode, code, words)


if __name__ == "__main__":
    sys.exit(unittest.main())
