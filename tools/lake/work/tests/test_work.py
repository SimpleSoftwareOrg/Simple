"""python3 -I -B tools/lake/work/tests/test_work.py -v: trails, holes, keys and damaged lists. DuckDB comes through uv, offline."""

import os
import pathlib
import shutil
import subprocess
import sys
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    os.execvp(os.environ.get("LAKE_UV") or "uv", [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                                                  "python", "-I", "-B", str(HERE / "test_work.py")] + sys.argv[1:])

import work
import workkit

TRAIL_AMBER_12 = "\n".join((
    workkit.HEADER,
    "2026-01-19T12:00:00Z\tticket\twithout a run\t\t\tamber-12\topen\t\t\t\t\t\t\t\t",
    "2026-01-20T08:00:00Z\trun\t41\t\t\tnew\tfailed\t600000\t\t\t\t\t\t\t",
    "2026-01-20T08:01:00Z\tcommand\t41\ts1\t\tmake\t0\t30000\t\t\t\t\t\t\t",
    "2026-01-20T08:02:00Z\ttokens\t41\ts1\t\topal-1\tbirch\t\t1\t1\t2\t\t\t3\t",
    "2026-01-20T09:00:00Z\trun\t42\t\t\tnew\tpublished\t600000\t\t\t\t\t\t\t",
    "2026-01-20T09:01:00Z\tcommand\t42\ts2\t\tbuck2 build\t2\t5000\t\t\t\t\t\t\t",
    "2026-01-20T09:01:40Z\talarm\t42\ts2\t\tstuck buck2 build\tclosed\t25000\t\t\t\t\t\t\t",
    "2026-01-20T09:02:00Z\tcommand\t42\ts2\ta1\tgit log\t0\t7000\t\t\t\t\t\t\t",
    "2026-01-20T09:02:10Z\tcall\t42\t\t\tgrep\t1\t120\t\t\t\t\t\t\t",
    "2026-01-20T09:02:30Z\ttokens\t42\ts2\ta1\topal-1\tbirch\t\t1\t4\t\t\t\t1\t",
    "2026-01-20T09:02:40Z\tcall\t42\t\t\tcat\tstopped\t\t\t\t\t\t\t\t",
    "2026-01-20T09:03:00Z\tjob\t42\t\t\tbuck2 build\t0\t60000\t\t\t\t\t\t\t",
    "2026-01-20T09:03:10Z\tbuild\t42\t\t\ttest\tgood\t60000\t\t\t\t\t\t\t",
    "2026-01-20T09:03:20Z\ttest\t42\t\t\troot//lib:one\t1\t2500\t\t\t\t\t\t\t",
    "2026-01-20T09:06:00Z\ttokens\t42\ts2\t\topal-1\tbirch\t\t2\t10\t12\t\t\t6\t3",
    "2026-01-20T10:00:00Z\trun\t43\t\t\tgoes on from 42\topen\t\t\t\t\t\t\t\t",
    "2026-01-20T10:01:00Z\tcommand\t43\ts3\t\tsleep\topen\t\t\t\t\t\t\t\t",
    "2026-01-20T11:00:00Z\tcommit\t42\t\t\tamber@aaaaaaaaaaaa\t\t\t\t\t\t\t\t\t",
    "2026-01-20T12:00:00Z\tmessage\twithout a run\t\t\tamber-12-c7\t\t\t\t\t\t\t\t\t",
    "session\ts1\t1\t1\t2\t\t\t3\t\t100\t0",
    "session\ts2\t3\t14\t12\t\t\t7\t3\t600\t0",
    "without a run\tanswer\t0\t1",
    "without a run\tbuild\t0\t1",
    "without a run\tcall\t0\t1",
    "without a run\tcommand\t0\t2",
    "without a run\tjob\t0\t1",
    "hole\tno-table\tdisks",
    "hole\tno-table\tfolders",
    "hole\tbranches-of-no-run\t1",
    "hole\tsession-without-answers\ts3",
    "hole\tsteps-not-shown\t1",
)) + "\n"
RUN_42_LINES = [line for line in TRAIL_AMBER_12.splitlines() if line.split("\t")[2:3] == ["42"]]
WITHOUT_RUN_ALL = [
    "without a run\tanswer\t0\t1",
    "without a run\tbuild\t0\t1",
    "without a run\tcall\t0\t1",
    "without a run\tcommand\t0\t2",
    "without a run\tjob\t0\t1",
]
COMMIT_WITHOUT_RUN = "2026-01-20T11:00:00Z\tcommit\twithout a run\t\t\tamber@aaaaaaaaaaaa"
BELONGS = [
    (None, "44", "amber-13", "runs"),
    ("s1", "41", "amber-12", "runs"),
    ("s2", "42", "amber-12", "branches"),
    ("s2", "42", "amber-12", "runs"),
    ("s3", "43", "amber-12", "runs"),
]
RECORD_COLUMNS = ["machine", "run", "ticket", "time", "goal", "origin"]
RECORD_COUNTS = {"machine": 0, "account": 3, "run": 4, "build": 4, "action": 11, "use": 5, "alarm": 1}


class Work(unittest.TestCase):
    def setUp(self):
        self.home = workkit.make_world(self)
        self.conf = str(self.home / "work.conf")

    def run_trail(self, *arguments):
        return workkit.call(__file__, [self.conf, *arguments])

    def test_a_request_stands_in_one_trail_once(self):
        code, output, error = self.run_trail("ticket", "amber-12")
        lines = output.splitlines()
        self.assertEqual((code, error, output), (0, "", TRAIL_AMBER_12))
        self.assertEqual(len(lines), len(set(lines)))

    def test_the_program_starts_by_itself(self):
        done = subprocess.run([sys.executable, "-I", "-B", str(HERE.parent / "work.py"), self.conf, "ticket", "amber-12"],
                              capture_output=True, text=True, check=False)
        self.assertEqual((done.returncode, done.stderr, done.stdout), (0, "", TRAIL_AMBER_12))

    def test_a_run_and_its_sub_agent(self):
        code, output, error = self.run_trail("run", "42")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(lines[1:13], RUN_42_LINES)
        self.assertEqual(len(RUN_42_LINES), 12)
        self.assertIn("session\ts2\t3\t14\t12\t\t\t7\t3\t600\t0", lines)
        self.assertFalse(any("session-without-answers" in line for line in lines))

    def test_a_session_shows_its_run(self):
        code, output, error = self.run_trail("session", "s3")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual([line.rstrip("\t") for line in lines[1:3]], [
            "2026-01-20T10:00:00Z\trun\t43\t\t\tgoes on from 42\topen",
            "2026-01-20T10:01:00Z\tcommand\t43\ts3\t\tsleep\topen",
        ])
        self.assertFalse(any(line.startswith("session\t") for line in lines))

    def test_commands_without_a_run_are_counted(self):
        code, output, error = self.run_trail("session", "s9")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual([line.rstrip("\t") for line in lines[1:4]], [
            "2026-01-20T09:30:00Z\tcommand\twithout a run\ts9\t\tmake\t0\t1000",
            "2026-01-20T09:30:00Z\ttokens\twithout a run\ts9\t\topal-1\tbirch\t\t1\t1\t7\t\t\t2",
            "2026-01-20T23:00:00Z\tcommand\twithout a run\ts9\t\tmake\t0\t1000",
        ])
        self.assertEqual([line for line in lines if line.startswith("without a run\t")], [
            "without a run\tanswer\t1\t1",
            "without a run\tbuild\t0\t1",
            "without a run\tcall\t0\t1",
            "without a run\tcommand\t2\t2",
            "without a run\tjob\t0\t1",
        ])

    def test_the_sums_are_those_of_the_report(self):
        code, output, error = self.run_trail("ticket", "amber-12")
        self.assertEqual((code, error), (0, ""))
        self.assertFalse(any("tokens-differ" in line for line in output.splitlines()))
        (self.home / "tokens.tsv").write_text(workkit.TOKENS.replace("s2\t3\t14", "s2\t3\t15"), encoding="ascii")
        code, output, error = self.run_trail("ticket", "amber-12")
        self.assertEqual((code, error), (0, ""))
        self.assertEqual([line for line in output.splitlines() if "tokens-differ" in line], ["hole\ttokens-differ\ts2"])

    def test_a_run_without_a_session_is_a_hole(self):
        code, output, error = self.run_trail("run", "44")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(lines[1].rstrip("\t"), "2026-01-20T08:00:00Z\trun\t44\t\t\tnew\tstopped\t1000")
        self.assertIn("hole\trun-without-session\t44", lines)

    def test_a_session_without_commands_is_a_hole(self):
        workkit.put_runs(self.home, "45\tamber-14\t\twindow\ts4\t\t\t\t\n")
        code, output, error = self.run_trail("run", "45")
        self.assertEqual((code, error), (0, ""))
        self.assertEqual([line for line in output.splitlines() if line.endswith("\ts4")],
                         ["hole\tsession-without-commands\ts4", "hole\tsession-without-answers\ts4"])

    def test_a_name_nobody_knows(self):
        code, output, error = self.run_trail("run", "77")
        lines = output.splitlines()
        self.assertEqual(code, 8)
        self.assertNotEqual(error, "")
        self.assertEqual(lines[0], workkit.HEADER)
        self.assertTrue(all(line.startswith(("without a run\t", "hole\t")) for line in lines[1:]))
        self.assertEqual([line for line in lines if line.startswith("without a run\t")], WITHOUT_RUN_ALL)

    def test_a_session_in_two_runs_is_not_guessed(self):
        workkit.put_runs(self.home, "45\tamber-13\t\ttool\ts1\t\t\t\t\n")
        code, output, error = self.run_trail("ticket", "amber-12")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertFalse(any("\ts1\t" in line for line in lines))
        self.assertIn("without a run\tanswer\t0\t2", lines)
        self.assertIn("without a run\tcommand\t0\t3", lines)
        self.assertIn("hole\tsessions-in-two-runs\t1", lines)
        self.assertIn("hole\tsessions-with-two-tickets\t1", lines)

    def test_a_branch_alone_says_the_run(self):
        conf = self.home / "work.conf"
        conf.write_text(conf.read_text(encoding="utf-8").replace("runs %s/runs.tsv\n" % self.home, ""), encoding="utf-8")
        code, output, error = self.run_trail("run", "42")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(lines[1:11], [line for line in RUN_42_LINES if line.split("\t")[1] not in ("run", "commit")])
        self.assertEqual(lines[11], "session\ts2\t3\t14\t12\t\t\t7\t3\t600\t0")
        self.assertIn("hole\tno-list\truns", lines)

    def test_each_row_of_belongs_says_from_where(self):
        connection = work.lake_files.connect()
        words, config = work.read_config(self.conf)
        work.open_work(connection, words, config)
        rows = connection.execute("SELECT session, run, ticket, source FROM belongs ORDER BY session NULLS FIRST, source").fetchall()
        self.assertEqual(rows, BELONGS)

    def commits_of(self, way, name):
        """The commits of a trail, and its holes of pull requests."""
        code, output, error = self.run_trail(way, name)
        lines = [line.rstrip("\t") for line in output.splitlines()]
        self.assertEqual((code, error), (0, ""), (way, name))
        return [line for line in lines if "\tcommit\t" in line], [line for line in lines if "pulls-of-two-runs" in line]

    def put_commit(self, tickets):
        workkit.put(self.home, "commits", "2026-01-20", workkit.commit_sql("11:00:00", "a" * 40, "5", tickets))

    def test_a_pull_request_of_two_runs_is_not_guessed(self):
        hole = ["hole\tpulls-of-two-runs\t1"]
        workkit.put_runs(self.home, "45\tamber-12\t42\ttool\t\t5\t\t\t\n")
        for tickets in ("'12,13'", "NULL"):
            self.put_commit(tickets)
            self.assertEqual(self.commits_of("run", "42"), ([], hole), tickets)
            self.assertEqual(self.commits_of("run", "45"), ([], hole), tickets)
            self.assertEqual(self.commits_of("ticket", "amber-12"), ([COMMIT_WITHOUT_RUN], hole), tickets)

    def test_a_pull_request_of_two_tickets_is_not_guessed(self):
        hole = ["hole\tpulls-of-two-runs\t1"]
        workkit.put_runs(self.home, "45\tamber-13\t\ttool\t\t5\t\t\t\n")
        self.put_commit("NULL")
        for ticket in ("amber-12", "amber-13"):
            self.assertEqual(self.commits_of("ticket", ticket), ([], hole), ticket)

    def test_a_branch_with_another_ticket_leaves_the_commit_empty(self):
        (self.home / "branches.tsv").write_text(workkit.BRANCHES.replace("agent/12-42", "agent/13-42"), encoding="ascii")
        self.put_commit("NULL")
        for ticket in ("amber-12", "amber-13"):
            self.assertEqual(self.commits_of("ticket", ticket), ([], []), ticket)
        self.assertEqual(self.commits_of("run", "42"), ([COMMIT_WITHOUT_RUN.replace("without a run", "42")], []))

    def test_a_commit_with_two_tickets(self):
        for way, name in (("run", "42"), ("ticket", "amber-13")):
            code, output, error = self.run_trail(way, name)
            commits = [line for line in output.splitlines() if "\tcommit\t" in line]
            self.assertEqual((code, error, len(commits)), (0, "", 1), (way, name))
            self.assertEqual(commits[0].rstrip("\t"), "2026-01-20T11:00:00Z\tcommit\t42\t\t\tamber@aaaaaaaaaaaa")

    def test_a_pull_request_of_another_project(self):
        workkit.put_runs(self.home, "50\tbirch-1\t\ttool\t\t5\t\t\t\n")
        code, output, error = self.run_trail("run", "42")
        self.assertEqual((code, error), (0, ""))
        self.assertIn("2026-01-20T11:00:00Z\tcommit\t42\t\t\tamber@aaaaaaaaaaaa", [line.rstrip("\t") for line in output.splitlines()])

    def test_only_names_of_the_factory_say_a_run(self):
        names = ("agent/he-12", "agent/12-42-0a1b2c3d-2", "agent/12-42", "agent/012-42-0a1b2c3d", "agent/12-42-0A1B2C3D")
        (self.home / "branches.tsv").write_text("project\tbranch\tsession\n" + "".join("amber\t%s\ts9\n" % name for name in names), encoding="ascii")
        code, output, error = self.run_trail("session", "s9")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertTrue(all(line.split("\t")[2] == "without a run" for line in lines[1:4]))
        self.assertIn("hole\tbranches-of-no-run\t5", lines)

    def test_an_answer_without_a_good_time(self):
        odd = workkit.ANSWER_SQL % ("m6", "10:02:00", "s3", "NULL", workkit.tokens_sql(1, None, None, None, None, None))
        duckdb.connect().execute(
            "COPY (SELECT * REPLACE (9223372036854775807 AS time_ms) FROM (%s)) TO '%s' (FORMAT parquet)" % (odd, self.home / "answers" / "unknown.parquet")
        )
        code, output, error = self.run_trail("session", "s3")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual(lines[3].rstrip("\t"), "\ttokens\t43\ts3\t\topal-1\tbirch\t\t1\t1")
        self.assertIn("session\ts3\t1\t1\t\t\t\t\t\t\t", lines)
        self.assertIn("hole\ttokens-differ\ts3", lines)

    def test_missing_lists_and_tables_are_named(self):
        (self.home / "work.conf").write_text("lake %s/lake.conf\n" % self.home, encoding="utf-8")
        shutil.rmtree(self.home / "lake" / "commands")
        code, output, error = self.run_trail("ticket", "amber-12")
        lines = output.splitlines()
        self.assertEqual((code, error), (0, ""))
        self.assertEqual([line.rstrip("\t") for line in lines[1:4]], [
            "2026-01-19T12:00:00Z\tticket\twithout a run\t\t\tamber-12\topen",
            "2026-01-20T11:00:00Z\tcommit\twithout a run\t\t\tamber@aaaaaaaaaaaa",
            "2026-01-20T12:00:00Z\tmessage\twithout a run\t\t\tamber-12-c7",
        ])
        for hole in ("hole\tno-table\tcommands", "hole\tno-list\truns", "hole\tno-list\tbranches", "hole\tno-list\ttokens"):
            self.assertIn(hole, lines)

    def test_damaged_lists_are_refused(self):
        for bad in workkit.BAD_RUNS:
            workkit.put_runs(self.home, bad)
            self.assertEqual(self.run_trail("run", "42")[:2], (4, ""), repr(bad))
        (self.home / "runs.tsv").write_text("run\n", encoding="ascii")
        self.assertEqual(self.run_trail("run", "42")[:2], (4, ""))
        workkit.put_runs(self.home)
        (self.home / "tokens.tsv").write_text(workkit.TOKENS.replace("900", "9x0"), encoding="ascii")
        self.assertEqual(self.run_trail("run", "42")[:2], (4, ""))

    def test_tokens_overflow_and_duplicate_are_refused(self):
        limit = (1 << 64) - 1
        (self.home / "tokens.tsv").write_text(workkit.TOKENS.replace("900", str(limit)), encoding="ascii")
        self.assertEqual(self.run_trail("run", "42")[0], 0)
        (self.home / "tokens.tsv").write_text(workkit.TOKENS.replace("900", str(limit + 1)), encoding="ascii")
        code, output, error = self.run_trail("run", "42")
        self.assertEqual((code, output), (4, ""))
        self.assertIn("line 1 of `tokens`", error)
        dup = workkit.TOKENS + "session\ts2\t3\t14\t12\t\t\t7\t3\t600\t0\t2\n"
        (self.home / "tokens.tsv").write_text(dup, encoding="ascii")
        code, output, error = self.run_trail("run", "42")
        self.assertEqual((code, output), (4, ""))
        self.assertIn("line 5 of `tokens`", error)

    def test_sums_do_not_overflow_ubigint(self):
        big = (1 << 64) - 1
        a1 = workkit.ANSWER_SQL % ("b1", "10:02:00", "s3", "NULL", workkit.tokens_sql(big, None, None, None, None, None))
        a2 = workkit.ANSWER_SQL % ("b2", "10:03:00", "s3", "NULL", workkit.tokens_sql(1, None, None, None, None, None))
        duckdb.connect().execute("COPY (%s UNION ALL %s) TO '%s' (FORMAT parquet)" % (a1, a2, self.home / "answers" / "big.parquet"))
        code, output, error = self.run_trail("session", "s3")
        self.assertEqual((code, error), (0, ""))
        want = str(1 << 64)
        self.assertIn("2026-01-20T10:03:00Z\ttokens\t43\ts3\t\topal-1\tbirch\t\t2\t" + want, output)
        self.assertIn("session\ts3\t2\t" + want + "\t\t\t\t\t\t\t", output.splitlines())

    def test_fuzz_run_is_a_test(self):
        workkit.put(self.home, "actions", "2026-01-21", workkit.action_sql("'42'", "09:03:25", "fuzz_run", "root//lib:fuzz", 0))
        code, output, error = self.run_trail("run", "42")
        self.assertEqual((code, error), (0, ""))
        self.assertIn("2026-01-20T09:03:25Z\ttest\t42\t\t\troot//lib:fuzz\t0\t2500", [line.rstrip("\t") for line in output.splitlines()])

    def test_build_duration_is_cut(self):
        workkit.put(self.home, "builds", "2026-01-21", workkit.build_sql("'42'", "09:03:15", "bcut", 2500999, "true"))
        code, output, error = self.run_trail("run", "42")
        self.assertEqual((code, error), (0, ""))
        self.assertIn("2026-01-20T09:03:15Z\tbuild\t42\t\t\ttest\tgood\t2500", [line.rstrip("\t") for line in output.splitlines()])

    def test_a_wrong_call_or_configuration(self):
        conf = self.home / "work.conf"
        good = conf.read_text(encoding="utf-8")
        self.assertEqual(workkit.call(__file__, [str(conf)])[0], 1)
        self.assertEqual(self.run_trail("agent", "s1")[0], 1)
        self.assertEqual(self.run_trail("session", "s 1")[0], 1)
        conf.write_text(good.split("\n", 1)[1], encoding="utf-8")
        self.assertEqual(self.run_trail("run", "42")[0], 2)
        conf.write_text(good + "runs %s/runs.tsv\n" % self.home, encoding="utf-8")
        self.assertEqual(self.run_trail("run", "42")[0], 2)
        conf.write_text(good, encoding="utf-8")
        os.rename(self.home / "lake", self.home / "gone")
        self.assertEqual(self.run_trail("run", "42")[0], 3)

    def test_seven_records_begin_with_the_same_columns(self):
        connection = work.lake_files.connect()
        words, config = work.read_config(self.conf)
        work.open_work(connection, words, config)
        for name, expected in RECORD_COUNTS.items():
            answer = connection.execute("FROM %s_records" % name)
            self.assertEqual([column[0] for column in answer.description][:6], RECORD_COLUMNS, name)
            self.assertEqual(len(answer.fetchall()), expected, name)


if __name__ == "__main__":
    unittest.main()
