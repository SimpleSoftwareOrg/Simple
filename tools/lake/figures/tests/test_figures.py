#!/usr/bin/env python3
"""figures.py on invented machines. PlainTest needs only Python; WithDuckdbTest needs uv with the DuckDB of tools/lake/parquet in its cache
and is left out, by name, where there is no uv. With uv and without that DuckDB it is red."""

import contextlib
import datetime
import fcntl
import importlib.util
import io
import os
import pathlib
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

TOOL = pathlib.Path(__file__).resolve().parent.parent / "figures.py"
UV = os.environ.get("LAKE_UV") or "uv"
START = [UV, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B"]
HEAD = "at_ms,span_ms,fold,seen,machine,cpu_size,cpu_free,whole"
FIRST = 1_800_000_000_000
NO_UV = "LAKE_UV" not in os.environ and shutil.which("uv") is None


def load():
    spec = importlib.util.spec_from_file_location("figures", TOOL)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Recorder:
    """Stands in for a DuckDB connection: keeps each statement and makes the file that a COPY names."""

    def __init__(self):
        self.said = []

    def execute(self, text):
        self.said.append(text)
        target = re.search(r"\) TO '([^']+)' \(FORMAT parquet\)$", text)
        if target:
            pathlib.Path(target[1]).write_text(text, encoding="utf-8")

    def days(self):
        return [re.search(r"/\.(\d{8})\.next'", text)[1] for text in self.said]


class Room(unittest.TestCase):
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


class PlainTest(Room):
    def setUp(self):
        super().setUp()
        self.tool = load()
        self.minutes = self.lake / "minutes"

    def add_recorded(self):
        seen = Recorder()
        with mock.patch.object(self.tool, "duckdb_error", lambda: ZeroDivisionError):
            self.tool.add(seen, self.figures, self.lake)
        return seen

    def test_each_day_is_written_once_and_again_when_a_file_grows_comes_or_goes(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.lines("one", "20270116T000000000", self.row(1440, "one"))
        self.assertEqual(self.add_recorded().days(), ["20270115", "20270116"])
        self.assertEqual(self.add_recorded().days(), [])
        self.lines("one", "20270115T080000000", self.row(1, "one"), self.row(2, "one"), age=9000)
        self.assertEqual(self.add_recorded().days(), ["20270115"])
        self.lines("two", "20270116T080000000", self.row(1441, "two"), age=9000)
        self.assertEqual(self.add_recorded().days(), ["20270116"])
        (self.figures / "one" / "hw1m-20270116T000000000.csv").unlink()
        self.assertEqual(self.add_recorded().days(), ["20270116"])
        self.assertEqual(sorted(path.name for path in self.minutes.glob("*.parquet")), ["20270115.parquet", "20270116.parquet"])
        self.assertEqual(list(self.minutes.glob(".*.next")), [])

    def test_a_day_is_made_of_its_files_and_of_what_was_there(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.lines("two", "20270115T090000000", self.row(1, "two"))
        first = self.add_recorded().said[0]
        self.assertIn("one/hw1m-20270115T080000000.csv", first)
        self.assertIn("two/hw1m-20270115T090000000.csv", first)
        self.assertNotIn("read_parquet", first)
        self.lines("one", "20270115T080000000", self.row(1, "one"), self.row(2, "one"))
        self.assertIn(f"read_parquet('{self.minutes / '20270115.parquet'}')", self.add_recorded().said[0])

    def test_a_lost_day_is_written_again(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        self.add_recorded()
        (self.minutes / "20270115.parquet").unlink()
        self.assertEqual(self.add_recorded().days(), ["20270115"])

    def test_a_wrong_day_is_named_and_the_others_are_written(self):
        self.lines("one", "20270114T080000000", "x", head="something,else")
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        with self.assertRaisesRegex(self.tool.Stop, "^20270114: hw1m-20270114T080000000.csv has another first line$"):
            self.add_recorded()
        self.assertEqual([path.name for path in self.minutes.glob("*.parquet")], ["20270115.parquet"])

    def test_the_folder_is_closed_to_others(self):
        self.add_recorded()
        self.assertEqual(stat.S_IMODE(self.minutes.stat().st_mode), 0o700)

    def test_other_names_and_empty_files_are_passed_over(self):
        self.lines("one", "20270115T080000000", self.row(1, "one"))
        for name in ("hw1m-x.csv", "hw1m-20270115T08.csv", "hw1s-20270115T080000000.csv"):
            (self.figures / "one" / name).write_text("x", encoding="ascii")
        (self.figures / "one" / "hw1m-20270116T080000000.csv").touch()
        found = self.tool.files_of(self.figures)
        self.assertEqual({day: [path.name for path in paths] for day, paths in found.items()}, {"20270115": ["hw1m-20270115T080000000.csv"]})

    def test_columns_come_from_the_first_line(self):
        self.lines("one", "20270115T080000000", head=HEAD.replace("whole", "extra,whole"))
        path = self.figures / "one" / "hw1m-20270115T080000000.csv"
        kinds = self.tool.columns_of(path)
        self.assertEqual(list(kinds), [*HEAD.split(",")[:-1], "extra", "whole"])
        self.assertEqual({name for name, kind in kinds.items() if kind == "VARCHAR"}, {"fold", "machine"})
        self.assertTrue(self.tool.reading(path).endswith(" WHERE whole = 1"))
        for head in ("", "something,else", HEAD.replace(",whole", ""), HEAD.replace("fold,seen", "seen,fold"), HEAD.replace("cpu_size", "cpu') --")):
            self.lines("one", "20270115T080000000", head=head)
            with self.assertRaises(self.tool.Stop, msg=head):
                self.tool.columns_of(path)

    def test_what_is_shown(self):
        self.assertEqual(self.tool.show(datetime.datetime(2027, 1, 15, 8, 1, 0, 5)), "2027-01-15 08:01:00")
        self.assertEqual([self.tool.show(value) for value in (None, 0, "a\tb\n\x1b[31m")], ["", "0", "a b  [31m"])
        self.assertEqual(self.tool.literal("it's"), "'it''s'")

    def test_wrong_words_end_before_anything_is_started(self):
        for words in ((), ("add",), ("sum", "x", "y"), ("ask", "x"), ("ask", "a", "b", "c", "d", "e")):
            ran = subprocess.run([sys.executable, "-I", "-B", str(TOOL), *words], capture_output=True, text=True, timeout=60, check=False)
            self.assertEqual((ran.returncode, ran.stdout), (1, ""), words)
            self.assertIn("figures.py add FIGURES LAKE", ran.stderr)

    def test_without_duckdb_it_starts_itself_again_with_the_pinned_one(self):
        with mock.patch.dict(sys.modules, {"duckdb": None}), mock.patch.dict(os.environ, {"LAKE_UV": "/tools/uv"}), \
                mock.patch.object(self.tool.os, "execvp", side_effect=SystemExit) as start, contextlib.redirect_stderr(io.StringIO()):
            self.assertRaises(SystemExit, self.tool.main, ["add", "a", "b"])
        program, words = start.call_args.args
        self.assertEqual((program, words[0], words[-3:]), ("/tools/uv", "/tools/uv", ["add", "a", "b"]))
        self.assertIn("--offline", words)
        self.assertEqual(words[words.index("--with") + 1], START[START.index("--with") + 1])


@unittest.skipIf(NO_UV, "needs the program uv with DuckDB 2.0.1")
class WithDuckdbTest(Room):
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
