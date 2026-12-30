"""python3 -B tools/lake/milestone/tests/test_milestone.py -v: an invented lake with one table. DuckDB comes through uv, offline."""

import contextlib
import datetime
import io
import json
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
                                                  "python", "-I", "-B", str(HERE / "test_milestone.py")] + sys.argv[1:])

import milestone

NOW = datetime.datetime(2026, 1, 20, 12, tzinfo=datetime.timezone.utc)
FIRST = "SELECT time, id FROM commands WHERE kind = 'fly' ORDER BY time, id LIMIT 1"
THREE = "SELECT max(time) AS time, count(*) AS flights FROM (FROM commands WHERE kind = 'fly' ORDER BY time, id LIMIT 3) HAVING count(*) = 3"
WALK = '[{table = "commands", time = 2026-01-01T00:00:00, id = "near", kind = "walk"}]'
FLY = '[{table = "commands", time = 2026-01-02T00:00:00, id = "p1", kind = "fly"}]'
FLIES = "[%s]" % ", ".join('{table = "commands", time = 2026-01-0%dT00:00:00, id = "p%d", kind = "fly"}' % (day, day) for day in (2, 3, 4))


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        (self.home / "lake").mkdir(parents=True)
        (self.home / "lake.conf").write_text("lake %s/lake\nfree 1\n" % self.home, encoding="utf-8")
        self.rows(("amber", "2026-01-05 08:00:00", "c1", "walk"))
        self.write()

    def rows(self, *rows):
        """The table `commands` holds these rows only: (machine, time, id, kind)."""
        folder = self.home / "lake" / "commands" / "2026-01"
        folder.mkdir(parents=True, exist_ok=True)
        connection = duckdb.connect()
        connection.execute("CREATE TABLE commands (machine VARCHAR, time TIMESTAMP, id VARCHAR, kind VARCHAR)")
        for row in rows:
            connection.execute("INSERT INTO commands VALUES (?, ?, ?, ?)", list(row))
        connection.execute("COPY commands TO '%s' (FORMAT parquet)" % (folder / "commands-20260105.parquet"))

    def jobs(self, *rows):
        """The table `jobs`, below the view `failed_jobs`: (machine, time, exit, again)."""
        folder = self.home / "lake" / "jobs" / "2026-01"
        folder.mkdir(parents=True, exist_ok=True)
        connection = duckdb.connect()
        connection.execute("CREATE TABLE jobs (machine VARCHAR, time TIMESTAMP, exit INTEGER, again BOOLEAN)")
        for row in rows:
            connection.execute("INSERT INTO jobs VALUES (?, ?, ?, ?)", list(row))
        connection.execute("COPY jobs TO '%s' (FORMAT parquet)" % (folder / "jobs-20260105.parquet"))

    def write(self, first=FIRST, done=THREE, without=WALK, planted=FLY, says="The first flight."):
        text = 'lake = "%s/lake.conf"\nstate = "%s/state.json"\n[[milestone]]\nname = "flight"\n' % (self.home, self.home)
        text += '[milestone.first]\nsays = "%s"\nasks = """%s"""\nwithout = %s\nplanted = %s\n' % (says, first, without, planted)
        text += '[milestone.done]\nsays = "Three flights."\nasks = """%s"""\nwithout = %s\nplanted = %s\n' % (done, WALK, FLIES)
        (self.home / "milestones.toml").write_text(text, encoding="utf-8")

    def run_it(self, now=NOW):
        """(exit code, {part: (word, day, last column)})."""
        out, self.err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(self.err):
            code = milestone.main([str(self.home / "milestones.toml")], now)
        lines = [line.split("\t") for line in out.getvalue().splitlines()]
        return code, {line[1]: (line[2], line[3], json.loads(line[5]) if line[5] != "-" else None) for line in lines}

    def state(self):
        return json.loads((self.home / "state.json").read_text(encoding="utf-8"))


FLIGHTS = [("amber", "2026-01-0%d 08:00:00" % day, "f%d" % day, "fly") for day in (6, 7, 8, 9)]
LATER = ("amber", "2026-01-06 23:00:00", "f6b", "fly")
F6 = ("yes", "2026-01-06", ["2026-01-06 08:00:00", "f6"])
F8 = ("yes", "2026-01-08", ["2026-01-08 08:00:00", "3"])
NOTHING = ("no", "-", None)


class Answers(Home):
    def test_no_then_first_then_done(self):
        self.assertEqual(self.run_it(), (0, {"first": NOTHING, "done": NOTHING}))
        self.rows(*FLIGHTS[:2])
        self.assertEqual(self.run_it(), (0, {"first": F6, "done": NOTHING}))
        self.rows(*FLIGHTS)
        self.assertEqual(self.run_it(), (0, {"first": F6, "done": F8}))
        self.assertEqual(self.run_it(), (0, {"first": F6, "done": F8}))

    def test_a_proof_that_disappears_is_named(self):
        self.rows(*FLIGHTS)
        self.run_it()
        self.rows(*FLIGHTS[1:3])
        gone = {"first": ("gone",) + F6[1:], "done": ("gone",) + F8[1:]}
        self.assertEqual(self.run_it(), (3, gone))
        self.assertEqual(self.run_it(), (3, gone))
        self.rows(LATER, *FLIGHTS[1:3])
        self.assertEqual(self.run_it(), (3, {"first": gone["first"], "done": F8}))
        self.assertEqual(self.run_it(), (3, {"first": gone["first"], "done": F8}))
        self.rows(*FLIGHTS)
        self.assertEqual(self.run_it(), (0, {"first": F6, "done": F8}))

    def test_an_earlier_row_that_comes_late_counts(self):
        self.rows(FLIGHTS[1])
        self.run_it()
        self.rows(LATER, FLIGHTS[1])
        self.assertEqual(self.run_it()[1]["first"], ("yes", "2026-01-06", ["2026-01-06 23:00:00", "f6b"]))
        self.rows(FLIGHTS[0], LATER, FLIGHTS[1])
        self.assertEqual(self.run_it()[1]["first"], F6)

    def test_planted_rows_prove_nothing(self):
        planted = [("planted",) + row[1:] for row in FLIGHTS]
        self.rows(*planted)
        refused = ("planted", "-", "only planted rows say yes")
        self.assertEqual(self.run_it(), (3, {"first": refused, "done": refused}))
        self.rows(planted[0], FLIGHTS[1])
        code, answers = self.run_it()
        self.assertEqual((code, answers["first"]), (0, ("yes", "2026-01-07", ["2026-01-07 08:00:00", "f7"])))

    def test_a_row_without_a_machine_is_real(self):
        self.rows((None,) + FLIGHTS[0][1:])
        self.assertEqual(self.run_it(), (0, {"first": F6, "done": NOTHING}))

    def test_a_view_on_a_table_has_no_planted_rows(self):
        self.write(first="SELECT time, exit FROM failed_jobs ORDER BY time LIMIT 1",
                   without='[{table = "jobs", time = 2026-01-01T00:00:00, exit = 0, again = false}]',
                   planted='[{table = "failed_jobs", time = 2026-01-02T00:00:00, exit = 1, again = false}]')
        self.jobs(("planted", "2026-01-06 08:00:00", 1, False), ("amber", "2026-01-07 08:00:00", 0, False))
        self.assertEqual(self.run_it(), (3, {"first": ("planted", "-", "only planted rows say yes"), "done": NOTHING}))
        self.jobs(("planted", "2026-01-06 08:00:00", 1, False), ("amber", "2026-01-07 08:00:00", 2, False))
        self.assertEqual(self.run_it(), (0, {"first": ("yes", "2026-01-07", ["2026-01-07 08:00:00", "2"]), "done": NOTHING}))

    def test_a_missing_table_is_not_a_no(self):
        self.write(first="SELECT time FROM builds LIMIT 1")
        code, answers = self.run_it()
        self.assertEqual((code, answers["first"][0], answers["done"]), (3, "failed", NOTHING))


class Proofs(Home):
    def test_r20_a_question_that_was_never_no_does_not_count(self):
        self.rows(*FLIGHTS)
        self.write(first="SELECT time, id FROM commands ORDER BY time, id LIMIT 1")
        code, answers = self.run_it()
        self.assertEqual((code, answers["first"]), (3, ("never-no", "-", "this question does not count")))
        self.assertEqual((len(self.state()["proofs"]), list(self.state()["answers"]["flight"])), (1, ["done"]))

    def test_a_question_that_was_never_yes_does_not_count(self):
        self.write(first=FIRST.replace("'fly'", "'swim'"))
        code, answers = self.run_it()
        self.assertEqual((code, answers["first"]), (3, ("never-yes", "-", "this question does not count")))

    def test_a_changed_question_needs_new_proofs(self):
        self.run_it()
        before = self.state()["proofs"]
        self.assertEqual(len(before), 2)
        self.write(says="Another sentence.")
        self.run_it(NOW + datetime.timedelta(days=3))
        self.assertEqual(self.state()["proofs"], before)
        self.write(first=FIRST.replace("LIMIT 1", "LIMIT 2"))
        self.run_it(NOW + datetime.timedelta(days=3))
        after = self.state()["proofs"]
        self.assertEqual(sorted(proof["at"] for proof in after.values()), ["2026-01-20", "2026-01-20", "2026-01-23"])

    def test_both_proofs_are_stored(self):
        self.run_it()
        proof = next(proof for proof in self.state()["proofs"].values() if proof["question"] == "flight first")
        self.assertEqual(proof["no"], [{"table": "commands", "time": "2026-01-01 00:00:00", "id": "near", "kind": "walk"}])
        self.assertEqual(proof["yes"], {"day": "2026-01-02", "row": ["2026-01-02 00:00:00", "p1"]})

    def test_a_planted_time_with_a_zone_becomes_utc(self):
        self.write(planted=FLY.replace("2026-01-02T00:00:00", "2026-01-02T01:30:00+05:00"))
        with unittest.mock.patch.dict(os.environ, {"TZ": "Asia/Tokyo"}):
            self.run_it()
        proof = next(proof for proof in self.state()["proofs"].values() if proof["question"] == "flight first")
        self.assertEqual(proof["yes"], {"day": "2026-01-01", "row": ["2026-01-01 20:30:00", "p1"]})

    def test_a_question_is_one_select_with_a_time(self):
        for asks in ("DELETE FROM commands WHERE kind = 'fly' RETURNING time, id", FIRST + "; SELECT 2"):
            self.write(first=asks)
            self.assertEqual(self.run_it()[1]["first"], ("failed", "-", "a question is one SELECT"), asks)
        for asks in ("SELECT id, time FROM commands WHERE kind = 'fly'", "SELECT nothing FROM commands",
                     "SELECT time::TIMESTAMPTZ, id FROM commands WHERE kind = 'fly'"):
            self.write(first=asks)
            self.assertEqual(self.run_it()[1]["first"][0], "failed", asks)


DAMAGED = ("", "[]", '{"proofs": {}}', '{"proofs": {}, "answers": {"flight": []}}', '{"proofs": {}, "answers": {"flight": {"done": {}}}}',
           '{"proofs": {}, "answers": {"flight": {"done": {"day": "2026-01-08", "row": []}}}}',
           '{"proofs": {}, "answers": {"flight": {"finished": {"day": "2026-01-08", "row": ["2026-01-08 08:00:00", "3"]}}}}',
           '{"proofs": {"a digest": 1}, "answers": {}}')


class Input(Home):
    def test_a_wrong_file_is_refused(self):
        cases = ({"without": "[]"}, {"planted": "[]"}, {"planted": FLY.replace("id =", "machine =")}, {"planted": FLY.replace("time =", "ended =")},
                 {"first": "FROM read_parquet('x')"}, {"says": " "}, {"says": "Two\\rlines."}, {"without": "3"})
        for case in cases:
            self.write(**case)
            self.assertEqual(self.run_it(), (2, {}), case)
        self.write()
        whole = (self.home / "milestones.toml").read_text(encoding="utf-8")
        for word in ("lake", "state"):
            (self.home / "milestones.toml").write_text(whole.replace('%s = "%s/' % (word, self.home), '%s = "' % word), encoding="utf-8")
            self.assertEqual(self.run_it(), (2, {}), word)
            self.assertIn("whole paths", self.err.getvalue())
        self.assertFalse((self.home / "state.json").exists())

    def test_a_damaged_state_is_never_empty(self):
        self.rows(*FLIGHTS)
        self.run_it()
        for text in DAMAGED:
            (self.home / "state.json").write_text(text, encoding="utf-8")
            self.assertEqual(self.run_it(), (2, {}), text)
            self.assertEqual((self.home / "state.json").read_text(encoding="utf-8"), text)

    def test_an_answer_may_be_taken_back_by_hand(self):
        self.rows(*FLIGHTS)
        self.run_it()
        state = self.state()
        del state["answers"]["flight"]["first"], state["answers"]["flight"]["done"]
        (self.home / "state.json").write_text(json.dumps(state), encoding="utf-8")
        self.rows(*FLIGHTS[1:3])
        self.assertEqual(self.run_it(), (0, {"first": ("yes", "2026-01-07", ["2026-01-07 08:00:00", "f7"]), "done": NOTHING}))

    def test_a_damaged_lake_is_not_a_no(self):
        self.rows(*FLIGHTS)
        self.run_it()
        before = self.state()
        (self.home / "lake" / "commands" / "2026-01" / "commands-20260105.parquet").write_bytes(b"abc")
        self.assertEqual(self.run_it(), (2, {}))
        self.assertTrue(self.err.getvalue().startswith("milestone: the lake cannot be read: "), self.err.getvalue())
        self.assertEqual(self.state(), before)

    def test_usage_and_a_program_that_does_not_start(self):
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(milestone.main([], NOW), 1)
        with unittest.mock.patch.object(milestone.lake, "has_duckdb", lambda: False), unittest.mock.patch.dict(os.environ, {"LAKE_UV": "/no/such/uv"}):
            self.assertEqual(self.run_it(), (6, {}))

    def test_a_state_that_cannot_be_written_is_told(self):
        text = (self.home / "milestones.toml").read_text(encoding="utf-8")
        (self.home / "milestones.toml").write_text(text.replace("/state.json", "/nowhere/state.json"), encoding="utf-8")
        self.assertEqual(self.run_it()[0], 6)
        self.assertTrue(self.err.getvalue().startswith("milestone: the state cannot be written: "))

    def test_the_state_is_private(self):
        self.run_it()
        self.assertEqual((self.home / "state.json").stat().st_mode & 0o777, 0o600)
        self.assertFalse((self.home / "state.json.new").exists())


if __name__ == "__main__":
    unittest.main()
