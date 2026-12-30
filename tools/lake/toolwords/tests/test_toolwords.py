"""python3 -B tools/lake/toolwords/tests/test_toolwords.py -v: an invented lake. DuckDB comes through uv, offline."""

import contextlib
import io
import os
import pathlib
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    UV = os.environ.get("LAKE_UV") or "uv"
    os.execvp(UV, [UV, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B", str(HERE / "test_toolwords.py")] + sys.argv[1:])

import toolwords

SECOND = 1000000
DAY = 86400 * SECOND
NOON = 1768910400 * SECOND
WEEK = """toolwords: 7 days to 2026-01-20: 200 calls
in a hundred   now  before
read            47      31
git             20      27
results         15      21
own scripts     10      14
change           7       5
other            1       2
answered by our words: 84 in a hundred; place not known: 1 calls
most often to the box:
    20  count.py
     9  awk
     1  cat
     1  replace
again within a minute after an error:
     2  replace  (exit code 1 2)
not judged, a time is not known: 1 errors
"""


def call(number, kind="cat", workspace=1, at=NOON, ran=0, **more):
    """One row of toolwords-rows. `at` is the beginning; the record is written 1 s later."""
    row = {"began": at, "place": "own", "state": "ended", "code": 0, "ran": ran, "size": 10, "short": 0, **more}
    last = [row[name] for name in ("place", "state", "code", "ran", "size", "short")]
    return "\t".join(map(str, [number, workspace, at + SECOND, row["began"], kind, *last]))


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        self.home.mkdir()
        self.lake = self.home / "lake"
        self.config = self.home / "lake.conf"
        self.config.write_text("lake %s\nfree 1\nmachine amber\n" % self.lake, encoding="utf-8")

    def ask(self, *words):
        """(exit code, output, errors)."""
        output, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            code = toolwords.main([str(self.config), *words])
        return code, output.getvalue(), errors.getvalue()

    def put(self, rows, end="\n"):
        path = self.home / "rows.tsv"
        path.write_text("\n".join(rows) + end, encoding="ascii")
        return self.ask("import", str(path))

    def report(self, rows, day="2026-01-20"):
        self.assertEqual(self.put(rows)[0], 0)
        code, output, errors = self.ask("report", day)
        self.assertEqual((code, errors), (0, ""))
        return output

    def again(self, *rows):
        """The part of the report about second tries, with 100 quiet calls around."""
        output = self.report([*rows, *(call(1000 + number, workspace=9) for number in range(100))])
        return output.partition("after an error:\n")[2].splitlines()


class Report(Home):
    def test_an_invented_week_gives_exactly_the_report(self):
        rows = [call(number, "cat" if number % 2 else "grep+cat") for number in range(1, 85)]
        rows += [call(number, "git status") for number in range(101, 141)]
        rows += [call(number, "ws results", at=NOON - 3 * DAY) for number in range(201, 231)]
        rows += [call(number, "count.py", place="box") for number in range(301, 321)]
        rows += [call(number, "write+ws done") for number in range(401, 411)]
        rows += [call(number, "awk", place="box") for number in range(501, 510)]
        rows += [call(601, "replace", 7, NOON, 500, code=1), call(602, "replace", 7, NOON + 30 * SECOND, code=2)]
        rows += [call(603, "replace", 7, NOON + 90 * SECOND, place="box")]
        rows += [call(604, "replace", 7, NOON + DAY // 4, began="", code=1), call(605, "?", place="", state="open", code="", ran="", size="")]
        rows += [call(606, "docker ps"), call(607, "cat", place="box")]
        self.assertEqual(len(rows), 200)
        self.assertEqual(self.report([*rows, call(700, at=NOON - 7 * DAY)]), WEEK)

    def test_a_word_tried_twice_is_named(self):
        first, second = call(1, "replace", ran=500, code=1), call(2, "replace", at=NOON + 60 * SECOND)
        self.assertEqual(self.again(first, second)[0], "     1  replace  (exit code 1)")
        self.assertEqual(self.again(first, call(2, "replace", 2, NOON + 60 * SECOND))[0], "     0")
        self.assertEqual(self.again(first, call(2, "patch", at=NOON + 60 * SECOND))[0], "     0")

    def test_a_minute_begins_at_the_end_of_the_first_try(self):
        first = call(1, "replace", ran=30000, code=1)
        self.assertEqual(self.again(first, call(2, "replace", at=NOON + 90 * SECOND))[0], "     1  replace  (exit code 1)")
        self.assertEqual(self.again(first, call(2, "replace", at=NOON + 90 * SECOND + 1))[0], "     0")
        self.assertEqual(self.again(first, call(2, "replace", at=NOON + 29 * SECOND))[0], "     0")

    def test_a_long_duration_does_not_overflow(self):
        second = call(2, "replace", at=NOON + 10 * SECOND)
        for ran in (2147483648, 4294967294):
            self.assertEqual(self.again(call(1, "replace", ran=ran, code=1), second), ["     0", "not judged, a time is not known: 0 errors"])

    def test_what_is_not_known_is_not_guessed(self):
        second = call(2, "replace", at=NOON + 10 * SECOND)
        for first in (call(1, "replace", code=1, began=""), call(1, "replace", code=1, ran="")):
            self.assertEqual(self.again(first, second), ["     0", "not judged, a time is not known: 1 errors"])
        self.assertEqual(self.again(call(1, "replace", state="stopped", code=""), second)[0], "     0")

    def test_a_second_try_without_a_beginning_is_not_judged(self):
        first, unknown = call(1, "replace", ran=30000, code=1), {"began": "", "at": NOON + 29 * SECOND}
        nothing, counted = (["     0", "not judged, a time is not known: %d errors" % number] for number in (0, 1))
        self.assertEqual(self.again(first, call(2, "replace", **unknown)), counted)
        self.assertEqual(self.again(first, call(2, "replace", began="", at=NOON + 29 * SECOND - 1)), nothing)
        self.assertEqual(self.again(first, call(2, "replace", 2, **unknown)), nothing)
        self.assertEqual(self.again(first, call(2, "patch", **unknown)), nothing)
        self.assertEqual(self.again(call(3, "replace", ran=30000, code=1), call(2, "replace", **unknown)), nothing)
        known = call(3, "replace", at=NOON + 40 * SECOND)
        self.assertEqual(self.again(first, call(2, "replace", **unknown), known), ["     1  replace  (exit code 1)", nothing[1]])

    def test_too_few_calls(self):
        rows = [call(number) for number in range(1, 100)]
        few = "toolwords: 7 days to %s: too few calls (%d, at least 100)\n"
        self.assertEqual(self.report(rows), few % ("2026-01-20", 99))
        self.assertEqual(self.report(rows, "2026-02-20"), few % ("2026-02-20", 0))
        self.assertIn(": 100 calls\n", self.report(rows + [call(100)]))

    def test_the_week_begins_and_ends_at_midnight(self):
        midnight = NOON - DAY // 2
        rows = [call(number) for number in range(1, 100)]
        first, last = midnight - 6 * DAY - SECOND, midnight + DAY - SECOND
        for at, seen in ((first, True), (first - 1, False), (last - 1, True), (last, False)):
            self.assertEqual("100 calls" in self.report([*rows, call(100, at=at)]), seen)
            for path in self.lake.glob("toolcalls/*/*.parquet"):
                path.unlink()


class Table(Home):
    def test_a_row_of_another_form_is_refused(self):
        code, _, errors = self.put([call(1, "cat"), call(2, "cat secretmarker/plan")])
        self.assertEqual((code, errors), (4, "toolwords: the rows are not whole or not from toolwords-rows; nothing is changed\n"))
        self.assertFalse(self.lake.exists())
        self.assertEqual(self.put([call(1, "cat")])[0], 0)
        (path,) = self.lake.glob("toolcalls/*/*.parquet")
        columns = [row[0] for row in duckdb.connect().execute("DESCRIBE FROM read_parquet('%s')" % path).fetchall()]
        self.assertEqual(columns, "machine run ticket time call workspace began kind part place state code duration_ms answer_size short".split())

    def test_no_argument_of_the_invented_commands_is_in_the_file(self):
        self.assertEqual(self.ask("import", str(HERE / "calls.tsv"))[0], 0)
        (path,) = self.lake.glob("toolcalls/*/*.parquet")
        rows = duckdb.connect().execute("FROM read_parquet('%s') ORDER BY call" % path).fetchall()
        self.assertEqual([row[7] for row in rows], ["cat", "replace", "ws done", "awk", "sleep", "ws", "cat", "git status", "replace+ws results"])
        values = "\n".join(str(value) for row in rows for value in row)
        for word in ("secretmarker", "first try", "a.txt", "aaaa"):
            self.assertNotIn(word, values)
            self.assertNotIn(word.encode(), path.read_bytes())

    def test_a_second_import_changes_nothing(self):
        rows = [call(1), call(2, at=NOON + DAY)]
        self.assertEqual(self.put(rows)[1], "toolcalls: 2 rows, 2 files written\n")
        self.assertEqual(self.put(rows)[1], "toolcalls: 2 rows, 0 files written\n")

    def test_the_rows_of_the_program_are_taken(self):
        code, output, errors = self.ask("import", str(HERE / "calls.tsv"))
        self.assertEqual((code, output, errors), (0, "toolcalls: 9 rows, 1 files written\n", ""))

    def test_rows_that_are_cut_off_are_refused(self):
        self.assertEqual(self.put([call(1), call(2)], end="")[0], 4)
        self.assertEqual(self.ask("import", str(self.home / "nothing"))[0], 4)

    def test_groups(self):
        for kind, group in (("grep+cat", "read"), ("grep+write", "change"), ("write+ws done", "change"), ("ws done", "results"), ("git status", "git"),
                            ("sleep:cat", "results"), ("sleep:count.py", "own scripts"), ("python3", "own scripts"), ("?", "other"), ("docker ps", "other"),
                            ("buck2 build+count.py", "results"), ("tool.exe", "other")):
            self.assertEqual(toolwords.group_of(kind), group, kind)

    def test_usage(self):
        for words in ((), ("report",), ("report", "2026-02-30"), ("delete", "x")):
            self.assertEqual(self.ask(*words)[0], 1)
        self.assertEqual(self.ask("report", "2026-01-20")[0], 3)


if __name__ == "__main__":
    unittest.main()
