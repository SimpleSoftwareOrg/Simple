"""python3 -B tools/lake/searchuse/tests/test_searchuse.py -v: an invented lake with one table. DuckDB comes through uv, offline."""

import contextlib
import datetime
import io
import os
import pathlib
import sys
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    os.execvp(os.environ.get("LAKE_UV") or "uv", [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                                                  "python", "-I", "-B", str(HERE / "test_searchuse.py")] + sys.argv[1:])

import searchuse
from searchuse import Rule, Week

START = datetime.date(2026, 1, 5)
TODAY = datetime.date(2026, 2, 18)
RULE = Rule("/no/lake.conf", START, 20, 30, frozenset())
HEAD = "week\tdays\tcounted\tsearches\tsearching\tsessions\tnothing\tfailed\tunknown\tnothing_percent\tfailed_percent"
SIX_WEEKS = [
    "2026-01-05\t7\tyes\t21\t2\t3\t5\t1\t0\t23.8\t4.8",
    "2026-01-12\t5\tyes\t18\t1\t2\t0\t0\t0\t0.0\t0.0",
    "2026-01-19\t4\tno\t3\t1\t2\t3\t0\t0\t100.0\t0.0",
    "2026-01-26\t7\tyes\t24\t3\t4\t6\t4\t2\t27.3\t18.2",
    "2026-02-02\t0\tno\t\t\t\t\t\t\t\t",
    "2026-02-09\t6\tyes\t16\t1\t2\t8\t0\t0\t50.0\t0.0",
]


def works(first, days):
    """One other command on each of so many days, so these days are in the table."""
    begin = datetime.date.fromisoformat(first)
    return [("%s 09:00:00" % (begin + datetime.timedelta(days=day)), "amber", "git log", "0") for day in range(days)]


def searches(day, session, *exits):
    return [("%s 10:00:00" % day, session, "search.py", word) for word in exits]


ROWS = (
    works("2026-01-05", 7) + searches("2026-01-05", "s1", *["0"] * 15, *["1"] * 5) + searches("2026-01-05", "s2", "2") +
    works("2026-01-12", 5) + searches("2026-01-12", "s1", *["0"] * 18) +
    works("2026-01-19", 4) + searches("2026-01-19", "s1", *["1"] * 3) +
    works("2026-01-26", 7) + searches("2026-01-26", "s1", *["0"] * 8) + searches("2026-01-27", "s2", *["0"] * 4, *["1"] * 4) +
    searches("2026-01-28", "s3", "1", "1", "3", "3", "3", "error", None, None) +
    works("2026-02-09", 6) + searches("2026-02-09", "s1", *["0"] * 8, *["1"] * 8) + searches("2026-02-09", "nightly", *["1"] * 9))


def weeks(*pairs):
    """(days with rows, searches) of weeks that follow each other."""
    return [Week(START + number * searchuse.WEEK, days, count, 1, 1, 0, 0, 0) for number, (days, count) in enumerate(pairs)]


class TheRule(unittest.TestCase):
    def judged(self, *pairs, today=TODAY):
        return searchuse.judge(RULE, weeks(*pairs), today)

    def test_exactly_twenty_a_week_is_go_and_nineteen_is_stop(self):
        self.assertEqual(self.judged((7, 20), (7, 20), (7, 20), (7, 20)), "go")
        self.assertEqual(self.judged((7, 19), (7, 19), (7, 19), (7, 19)), "stop")
        self.assertEqual(self.judged((7, 20), (7, 20), (7, 20), (7, 19)), "stop")
        self.assertEqual(self.judged((7, 0), (7, 40), (7, 0), (7, 40)), "go")

    def test_only_the_last_four_weeks_count(self):
        self.assertEqual(self.judged((7, 900), (7, 19), (7, 19), (7, 19), (7, 19)), "stop")
        self.assertEqual(self.judged((7, 0), (7, 20), (7, 20), (7, 20), (7, 20)), "go")

    def test_a_week_without_data_is_not_a_week_without_searches(self):
        self.assertEqual(self.judged((7, 20), (0, 0), (7, 20), (0, 0)), "go")
        self.assertEqual(self.judged((7, 20), (4, 0), (7, 20), (7, 20)), "go")
        self.assertEqual(self.judged((7, 20), (5, 0), (7, 20), (7, 20)), "stop")

    def test_with_one_counted_week_it_cannot_tell(self):
        self.assertEqual(self.judged((7, 0), (4, 0), (4, 0), (4, 0)), "cannot tell")
        self.assertEqual(self.judged((7, 0), (7, 0), (4, 0), (4, 0)), "stop")
        self.assertEqual(self.judged((7, 90), (7, 90), (0, 0), (0, 0), (0, 0), (0, 0)), "cannot tell")
        self.assertEqual(self.judged(), "cannot tell")

    def test_day_30_is_too_early_and_day_31_is_not(self):
        four = ((7, 0), (7, 0), (7, 0), (7, 0))
        self.assertEqual(self.judged(*four, today=datetime.date(2026, 2, 4)), "too early")
        self.assertEqual(self.judged(*four, today=datetime.date(2026, 2, 5)), "stop")
        self.assertEqual(self.judged(today=datetime.date(2026, 1, 1)), "too early")

    def test_only_weeks_that_are_over_and_began_after_the_start(self):
        monday, day = datetime.date(2026, 1, 12), datetime.timedelta(days=1)
        self.assertEqual(searchuse.full_weeks(START, monday - day), [])
        self.assertEqual(searchuse.full_weeks(START, monday), [START])
        self.assertEqual(searchuse.full_weeks(START + day, monday + searchuse.WEEK), [monday])
        self.assertEqual(searchuse.full_weeks(monday - day, monday + searchuse.WEEK), [monday])

    def test_shares_are_rounded_half_up(self):
        values = [searchuse.percent(*pair) for pair in ((0, 0), (0, 3), (1, 3), (2, 3), (1, 2000), (1, 2001), (7, 7))]
        self.assertEqual(values, ["", "0.0", "33.3", "66.7", "0.1", "0.0", "100.0"])


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        (self.home / "lake").mkdir(parents=True)
        (self.home / "lake.conf").write_text("lake %s/lake\nfree 1\n" % self.home, encoding="utf-8")
        self.configure("start 2026-01-05", "leave nightly")

    def configure(self, *lines):
        (self.home / "search.conf").write_text("\n".join(("# invented", "lake %s/lake.conf" % self.home) + lines) + "\n", encoding="utf-8")

    def rows(self, *rows):
        """The table `commands` holds these rows only: (time, session, kind, exit)."""
        folder = self.home / "lake" / "commands" / "2026-01"
        folder.mkdir(parents=True, exist_ok=True)
        connection = duckdb.connect()
        connection.execute("CREATE TABLE commands (time TIMESTAMP, session VARCHAR, kind VARCHAR, exit VARCHAR)")
        connection.executemany("INSERT INTO commands VALUES (?, ?, ?, ?)", [list(row) for row in rows])
        connection.execute("COPY commands TO '%s' (FORMAT parquet)" % (folder / "commands-20260105.parquet"))

    def run_it(self, *more, today=TODAY):
        """(exit code, lines of standard output)."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = searchuse.main([str(self.home / "search.conf"), *more], today)
        self.err = err.getvalue()
        return code, out.getvalue().splitlines()


class Answers(Home):
    def test_six_weeks_give_the_counts_made_by_hand(self):
        self.rows(*ROWS)
        self.assertEqual(self.run_it(), (0, ["go", HEAD] + SIX_WEEKS))
        self.configure("start 2026-01-05", "leave nightly", "least 21")
        self.assertEqual(self.run_it(), (1, ["stop", HEAD] + SIX_WEEKS))

    def test_a_session_of_the_tests_is_not_counted(self):
        self.rows(*ROWS)
        self.configure("start 2026-01-05")
        self.assertEqual(self.run_it()[1][-1], "2026-02-09\t6\tyes\t25\t2\t3\t17\t0\t0\t68.0\t0.0")
        self.rows(*works("2026-01-05", 4), *searches("2026-01-09", "nightly", "0"))
        self.configure("start 2026-01-05", "leave nightly")
        self.assertEqual(self.run_it(today=datetime.date(2026, 1, 12)), (0, ["too early", HEAD, "2026-01-05\t5\tyes\t0\t0\t1\t0\t0\t0\t\t"]))

    def test_a_search_without_a_session_is_a_search(self):
        self.rows(*works("2026-01-05", 7), *searches("2026-01-05", None, "0", "1"))
        self.assertEqual(self.run_it(today=datetime.date(2026, 1, 12))[1][2], "2026-01-05\t7\tyes\t2\t0\t1\t1\t0\t0\t50.0\t0.0")

    def test_only_the_whole_name_is_a_search(self):
        yes = ("search.py", "sleep:search.py", "index.py+search.py", "search.py+jq")
        no = ("research.py", "text-search.py", "search.pyc", "search.py.old", "search", "git search", None)
        self.rows(*works("2026-01-05", 7), *[("2026-01-06 08:00:00", "s1", kind, "0") for kind in yes + no])
        self.assertEqual(self.run_it(today=datetime.date(2026, 1, 12))[1][2].split("\t")[3], "4")

    def test_a_week_begins_on_monday_at_midnight(self):
        times = ("2026-01-04 23:59:59.999", "2026-01-05 00:00:00", "2026-01-11 23:59:59.999", "2026-01-12 00:00:00")
        self.rows(*[(time, "s1", "search.py", "0") for time in times])
        self.assertEqual(self.run_it(today=datetime.date(2026, 1, 12))[1][2:], ["2026-01-05\t2\tno\t2\t1\t1\t0\t0\t0\t0.0\t0.0"])

    def test_without_a_table_it_cannot_tell(self):
        code, lines = self.run_it()
        self.assertEqual((code, lines[0], len(lines)), (2, "cannot tell", 8))
        self.assertEqual(self.err, "searchuse: the lake has no table `commands`\n")
        (self.home / "lake").rmdir()
        self.assertEqual(self.run_it()[0], 2)

    def test_the_first_days_look_at_the_lake_too(self):
        early = datetime.date(2026, 1, 8)
        self.assertEqual(self.run_it(today=early), (0, ["too early", HEAD]))
        self.assertEqual(self.err, "searchuse: the lake has no table `commands`\n")
        self.rows(*works("2026-01-05", 3))
        self.assertEqual(self.run_it(today=early), (0, ["too early", HEAD]))
        self.assertEqual(self.err, "")
        (self.home / "lake.conf").unlink()
        self.assertEqual(self.run_it(today=early), (4, []))

    def test_another_day_can_be_asked_for(self):
        self.rows(*ROWS)
        self.assertEqual(self.run_it("--today", "2026-02-04"), (0, ["too early", HEAD] + SIX_WEEKS[:4]))
        self.assertEqual(self.run_it("--today", "2026-02-05"), (0, ["go", HEAD] + SIX_WEEKS[:4]))


class Faults(Home):
    def test_a_fault_is_never_stop_or_cannot_tell(self):
        self.rows(*ROWS)
        with unittest.mock.patch.object(searchuse, "judge", side_effect=RuntimeError):
            self.assertEqual(self.run_it(), (6, []))
        with unittest.mock.patch.object(searchuse.lake, "has_duckdb", lambda: False), unittest.mock.patch.dict(os.environ, {"LAKE_UV": "/no/such/uv"}):
            self.assertEqual(self.run_it(), (6, []))
        (self.home / "lake" / "commands" / "2026-01" / "commands-20260105.parquet").write_bytes(b"abc")
        self.assertEqual(self.run_it(), (5, []))
        (self.home / "lake.conf").write_text("lake\n", encoding="utf-8")
        self.assertEqual(self.run_it(), (4, []))

    def test_wrong_calls_and_wrong_configurations(self):
        for more in (("--today",), ("--today", "2026-2-4"), ("--today", "2026-02-30"), ("--day", "2026-02-04"), ("x",)):
            self.assertEqual(self.run_it(*more), (3, []), more)
        for lines in (("start 2026-01-05", "start 2026-01-05"), ("start 5.1.2026",), ("start 2026-01-05", "least 0"), ("start 2026-01-05", "days 1.5"),
                      ("start 2026-01-05", "leave a b"), ("start 2026-01-05", "most 3"), ()):
            self.configure(*lines)
            self.assertEqual(self.run_it(), (4, []), lines)
        self.assertIn("needs `lake` and `start`", self.err)


if __name__ == "__main__":
    unittest.main()
