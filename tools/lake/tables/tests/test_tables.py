import os
import pathlib
import random
import re
import subprocess
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import lakekit
from lakekit import DAY, HOUR, MARKER, MINUTE, NOW, day_of, end, job, lake, lake_files, row, start

README = pathlib.Path(lake.__file__).with_name("README.md")
KINDS = ("make", "git log", "sleep:curl", "buck2 build+count.py")


def invented(seed, commands=400):
    """Rows of commands of the last six days, in the order of their times."""
    dice = random.Random(seed)
    rows = []
    for number in range(commands):
        name, begin = "c%d" % number, NOW - dice.randrange(6 * DAY)
        rows.append(start(name, begin, dice.choice(KINDS), dice.choice("01")))
        fate = dice.choice(("open", "end", "end", "end", "task", "task and end", "stop", "refused stop", "gone", "gone and end"))
        if fate in ("task", "task and end", "stop", "refused stop"):
            rows.append(row("moved", name, begin + 1000, task="t%d" % number))
        if "stop" in fate:
            rows.append(row("stop", "k%d" % number, begin + 5000, task="t%d" % number))
            rows.append(end("k%d" % number, begin + 6000, "error" if fate == "refused stop" else "0"))
        if "gone" in fate:
            rows.append(row("gone", name, begin + 2 * MINUTE))
        if fate.endswith("end"):
            rows.append(end(name, begin + dice.randrange(10**7), dice.choice(("0", "1", "error", "")), dice.randrange(10**5)))
    rows += dice.sample(rows, 40)
    return sorted(rows, key=lambda line: int(line.split("\t")[2]))


def joined(rows):
    """{id: (state, start, end or None, background)}, counted without any SQL."""
    first, tasks = {}, {}
    for line in rows:
        columns = line.split("\t")
        first.setdefault((columns[0], columns[1]), columns)
    for (phase, name), columns in first.items():
        done = first.get(("end", name))
        if phase == "stop" and done and done[9] != "error":
            tasks[columns[10]] = int(done[2])
    found = {}
    for (phase, name), columns in first.items():
        if phase != "start":
            continue
        moved, done = first.get(("moved", name)), first.get(("end", name))
        halted = tasks.get(moved[10]) if moved else None
        state = "ended" if done else "stopped" if halted else "gone" if ("gone", name) in first else "open"
        found[name] = (state, int(columns[2]), int(done[2]) if done else halted, columns[5] == "1" or bool(moved))
    return found


class Commands(lakekit.Home):
    def setUp(self):
        super().setUp()
        self.jobs()

    def states(self):
        return dict(self.ask("SELECT id, state FROM commands"))

    def test_counts_and_sums_equal_a_count_in_python(self):
        rows = invented(1)
        self.rows(*rows)
        self.do_import()
        expected = joined(rows)
        self.assertEqual(len({state for state, _, _, _ in expected.values()}), 4)
        stored = self.ask("SELECT id, state, epoch_ms(time), epoch_ms(ended), background FROM commands")
        self.assertEqual(len(stored), len(expected))
        for name, state, begin, ended, background in stored:
            self.assertEqual((state, int(begin), int(ended) if ended else None, background == "True"), expected[name], name)
        sums = {}
        for state, begin, ended, _ in expected.values():
            count, ran = sums.get(state, (0, 0))
            sums[state] = count + 1, ran + (ended - begin if ended else 0)
        stored = self.ask("SELECT state, count(*), coalesce(sum(epoch_ms(ended) - epoch_ms(time)), 0) FROM commands GROUP BY state")
        self.assertEqual({state: (int(count), int(ran)) for state, count, ran in stored}, sums)

    def test_a_row_has_its_columns(self):
        self.rows(start("c1", NOW - HOUR, "git log", "0", session="s7", agent="a7"), end("c1", NOW - MINUTE, "3", 77))
        self.do_import()
        self.assertEqual(self.ask("FROM commands"), [
            ("", "", "", "2023-11-14 11:00:00", "c1", "s7", "a7", "git log", "False", "2023-11-14 11:59:00", "ended", "3", "77")])

    def test_a_command_that_ends_three_days_later_is_found_once_on_its_start_day(self):
        begin = NOW - 4 * DAY
        self.rows(start("c1", begin))
        self.do_import(now=begin + HOUR)
        self.assertEqual(self.states(), {"c1": "open"})
        self.rows(start("c1", begin), end("c1", begin + 3 * DAY))
        self.do_import()
        self.assertEqual(self.ask("SELECT id, state, ended - time FROM commands"), [("c1", "ended", "3 days, 0:00:00")])
        self.assertEqual(list(self.files()), ["commands/2023-11/commands-%s.parquet" % day_of(begin)])

    def test_a_real_end_wins_over_a_stop_and_a_stop_over_gone(self):
        at = NOW - HOUR
        stop = [row("stop", "k", at + 5000, task="t"), end("k", at + 6000)]
        self.rows(start("c1", at), row("moved", "c1", at + 1, task="t"), row("gone", "c1", at + 2), *stop)
        self.do_import()
        self.assertEqual(self.ask("SELECT state, epoch_ms(ended), exit, answer_size FROM commands"), [("stopped", str(at + 6000), "", "")])
        self.rows(start("c1", at), row("moved", "c1", at + 1, task="t"), row("gone", "c1", at + 2), *stop, end("c1", at + 9000, ""))
        self.do_import()
        self.assertEqual(self.ask("SELECT state, epoch_ms(ended), exit FROM commands"), [("ended", str(at + 9000), "")])

    def test_a_gone_command_has_no_end(self):
        self.rows(start("c1", NOW - HOUR), row("gone", "c1", NOW - MINUTE))
        self.do_import()
        self.assertEqual(self.ask("SELECT state, ended FROM commands"), [("gone", "")])

    def test_the_first_row_of_a_phase_counts_and_an_end_without_a_start_is_no_command(self):
        self.rows(start("c1", NOW - HOUR), end("c1", NOW - 50 * MINUTE, "1"), end("c1", NOW - 40 * MINUTE, "2"), end("other", NOW - MINUTE))
        self.do_import()
        self.assertEqual(self.ask("SELECT id, exit FROM commands"), [("c1", "1")])

    def test_a_day_that_left_the_window_stays_as_it_is(self):
        first, before = (NOW // DAY - 13) * DAY, (NOW // DAY - 13) * DAY - 1
        self.rows(start("old1", before - 5), start("old2", before), start("edge", first))
        self.do_import(now=NOW - 2 * DAY)
        old = self.files("commands/*/*%s.parquet" % day_of(before))
        self.assertEqual(len(old), 1)
        self.rows(start("old1", before - 5), start("edge", first), end("edge", NOW))
        path = self.home / "state" / "rows" / ("commands-%s.tsv" % day_of(first))
        path.write_text(start("lost", before) + "\n" + path.read_text(), encoding="ascii")
        self.do_import()
        self.assertEqual(self.files("commands/*/*%s.parquet" % day_of(before)), old)
        self.assertEqual(self.states(), {"old1": "open", "old2": "open", "edge": "ended"})

    def test_a_torn_last_line_is_left_out_and_a_damaged_one_is_counted(self):
        self.rows(start("c1", NOW - HOUR), "start\tc2\t%d" % (NOW - HOUR), end_of_file=start("c3", NOW - HOUR))
        self.do_import()
        self.assertIn("1 damaged command rows", self.err)
        self.assertEqual(self.states(), {"c1": "open"})


class Jobs(lakekit.Home):
    def test_lines_with_9_10_and_12_columns_are_read_and_one_with_8_is_skipped(self):
        self.jobs(job("make one", more=()), job("make two", more=("key",)), job("make three", more=("key", "-", "-")),
                  "\t".join(job("", more=()).split("\t")[:8]), job("make five").replace("T", "X"), job("make six", code="x"))
        self.do_import()
        self.assertIn("3 lines of the queue", self.err)
        self.assertEqual(self.ask("SELECT count(*) FROM jobs"), [("3",)])

    def test_a_job_has_its_columns(self):
        self.jobs(job("quick: git -C /x log", code=7, slot="2", lane="blue", waited=2 * MINUTE, ran=3 * MINUTE))
        self.do_import()
        self.assertEqual(self.ask("FROM jobs"), [
            ("", "", "", "2023-11-14 11:00:00", "2023-11-14 11:02:00", "2023-11-14 11:05:00", "7", "2", "blue", "quick:", "False", "False",
             "git log")])

    def test_a_job_that_runs_again_is_no_failed_job(self):
        self.jobs(job("short, ended: make a", code=124), job("make a", asked=NOW - HOUR + 1000), job("quick: make b", code=1),
                  job("make c", code=2))
        self.do_import()
        self.assertEqual(sorted(self.ask("SELECT place, kind, again, exit FROM jobs")), [
            ("", "make", "False", "0"), ("", "make", "False", "2"), ("quick:", "make", "False", "1"),
            ("short, ended:", "make", "True", "124")])
        self.assertEqual(sorted(self.ask("SELECT exit FROM failed_jobs")), [("1",), ("2",)])

    def test_a_cut_command_has_cut(self):
        text = "quick: make " + "x" * 40
        self.jobs(job(text[:39], code=1), job(text[:40], code=2))
        self.do_import()
        self.assertEqual(self.ask("SELECT exit, cut FROM jobs ORDER BY exit"), [("1", "False"), ("2", "True")])
        self.configure(base=("lake HOME/lake", "free 1", "jobs HOME/jobs.tsv", "programs PROGRAMS"))
        self.do_import()
        self.assertEqual(self.ask("SELECT exit, cut FROM jobs ORDER BY exit"), [("1", ""), ("2", "")])

    def test_a_program_that_only_starts_another_one_is_passed_over(self):
        self.jobs(job("nicely make a"))
        self.configure("pass nicely")
        self.do_import()
        self.assertEqual(self.ask("SELECT kind FROM jobs"), [("make",)])


class Files(lakekit.Home):
    def fill(self, since=NOW - 6 * DAY, until=NOW):
        self.rows(*[line for line in invented(2, 60) if since <= int(line.split("\t")[2]) < until])
        times = [NOW - number * 11 * HOUR for number in range(14)]
        self.jobs(*[job("make", asked=asked) for asked in times if since <= asked < until])

    def test_a_second_import_changes_no_file(self):
        self.fill()
        self.do_import()
        before = {path: (os.stat(path).st_ino, os.stat(path).st_mtime_ns) for path in self.lake.glob("*/*/*")}
        self.assertGreater(len(before), 8)
        self.do_import()
        self.assertEqual({path: (os.stat(path).st_ino, os.stat(path).st_mtime_ns) for path in self.lake.glob("*/*/*")}, before)

    def test_a_stop_at_any_step_is_repaired_by_the_next_run(self):
        """The first import stands for the day before: one file of each table is new, one has another content."""
        day = NOW // DAY * DAY
        self.fill(day - DAY)
        self.do_import()
        new = self.files()
        self.assertEqual(len(new), 4)
        self.lake.rename(self.home / "whole")
        self.fill(day - DAY, day - 9 * HOUR)
        self.do_import()
        old = self.files()
        self.lake.rename(self.home / "old")
        self.fill(day - DAY)
        for left in range(1000):
            subprocess.run(["cp", "-a", str(self.home / "old"), str(self.lake)], check=True)
            done = subprocess.run([sys.executable, "-I", "-B", lakekit.__file__, str(NOW), str(left),
                                   str(self.home / "lake.conf"), "import"],
                                  stdout=subprocess.DEVNULL, check=False)
            for name, data in self.files().items():
                self.assertIn(data, (old.get(name), new[name]), (left, name))
            if done.returncode == 0:
                break
            self.assertEqual(done.returncode, -9, left)
            self.do_import()
            self.assertEqual(self.files(), new, left)
            self.assertEqual(os.listdir(self.lake / "work"), [], left)
            self.lake.rename(self.home / ("lake-%d" % left))
        self.assertGreater(left, 25)

    def test_marker_words_of_commands_and_folders_are_in_no_file(self):
        self.jobs(job("cd /home/%s && make %s" % (MARKER, MARKER)), job("quick: /opt/%s/run.sh '%s'" % (MARKER, MARKER)),
                  job("make", lane="visible-lane", more=("key", MARKER, MARKER)))
        self.rows(start("c1", NOW - HOUR, "git log"))
        write = lake_files.write_parquet

        def write_plain(connection, query, path):
            write(connection, query, path)
            connection.execute("COPY (FROM read_parquet('%s')) TO '%s' (FORMAT parquet, COMPRESSION uncompressed)" % (path, path))
        lake_files.write_parquet = write_plain
        self.addCleanup(setattr, lake_files, "write_parquet", write)
        self.do_import()
        found = b"".join(path.read_bytes() for path in self.lake.rglob("*") if path.is_file())
        self.assertIn(b"visible-lane", found)
        self.assertIn(b"git log", found)
        self.assertNotIn(MARKER.encode(), found)

    def test_an_unknown_run_is_empty(self):
        self.rows(start("c1", NOW - HOUR))
        self.jobs(job("make", lane="fix-12"))
        self.do_import()
        for table in ("commands", "jobs"):
            self.assertEqual(self.ask("SELECT machine IS NULL, run IS NULL, ticket IS NULL FROM " + table), [("True", "True", "True")])
        self.configure("machine desk")
        self.do_import()
        for table in ("commands", "jobs"):
            self.assertEqual(self.ask("SELECT machine, run IS NULL, ticket IS NULL FROM " + table), [("desk", "True", "True")])


class Program(lakekit.Home):
    def test_a_missing_source_does_not_stop_the_other(self):
        self.jobs(job("make"))
        (self.home / "state" / "rows").rmdir()
        self.assertEqual(self.run_lake("import"), lake.SOURCE)
        self.assertIn("`state` cannot be read", self.err)
        self.assertEqual(self.ask("SELECT count(*) FROM jobs"), [("1",)])

    def test_views_of_missing_tables_are_left_out(self):
        self.jobs(job("make"))
        self.do_import()
        self.assertEqual(self.ask("SELECT view_name FROM duckdb_views() WHERE NOT internal ORDER BY 1"), [("failed_jobs",), ("jobs",)])
        (self.home / "usage").mkdir()
        lakekit.duckdb.connect().execute("COPY (SELECT 'a1' AS id, 5 AS time_ms) TO '%s/usage/2023-11-14.parquet'" % self.home)
        self.configure("answers HOME/usage")
        self.assertEqual(self.ask("SELECT id FROM answers"), [("a1",)])
        self.configure(base=("lake HOME/other", "free 1", "state HOME/state"))
        self.rows(start("c1", NOW - HOUR))
        self.do_import()
        self.assertEqual(self.ask("SELECT view_name FROM duckdb_views() WHERE NOT internal"), [("commands",)])

    def test_ask_reads_only_the_lake(self):
        self.jobs(job("make"))
        self.do_import()
        query = self.home / "query.sql"
        before = self.files()
        for text in ("COPY (SELECT 1) TO '%s/x'" % self.lake, "FROM read_text('%s/jobs.tsv')" % self.home, "SET threads = 2",
                     "CREATE TABLE a (b INT)", "SELECT 1; COPY (SELECT 1) TO '%s/x'" % self.lake, "SELECT nothing"):
            query.write_text(text, encoding="utf-8")
            self.assertEqual((self.run_lake("ask", str(query)), self.out), (lake.USAGE, ""), text)
        self.assertEqual(self.files(), before)
        self.assertFalse((self.lake / "x").exists())

    def test_ask_makes_no_lake(self):
        self.assertEqual(self.run_lake("ask", str(self.home / "lake.conf")), lake.LAKE)
        self.assertFalse(self.lake.exists())

    def test_without_room_nothing_starts(self):
        self.jobs(job("make"))
        self.configure(base=("lake HOME/lake/deep", "free 9999999", "jobs HOME/jobs.tsv", "programs PROGRAMS"))
        self.assertEqual(self.run_lake("import"), lake_files.FULL)
        self.assertFalse(self.lake.exists())

    def test_without_duckdb_the_lake_is_unchanged(self):
        self.jobs(job("make"))
        plain = os.path.realpath(sys.executable)
        for uv in ("/bin/false", str(self.home / "missing")):
            done = subprocess.run([plain, "-I", "-S", "-B", lake.__file__, str(self.home / "lake.conf"), "import"],
                                  capture_output=True, text=True, env={"LAKE_UV": uv}, check=False)
            self.assertEqual(done.returncode, lake.PROGRAM)
            self.assertIn("duckdb==2.0.1 does not start", done.stderr)
        self.assertFalse(self.lake.exists())

    def test_it_starts_itself_with_duckdb(self):
        self.jobs(job("make", asked=int(lake.time.time()) * 1000 - HOUR))
        done = subprocess.run([os.path.realpath(sys.executable), "-I", "-S", "-B", lake.__file__, str(self.home / "lake.conf"), "import"],
                              capture_output=True, text=True, check=False)
        self.assertEqual((done.returncode, done.stdout), (0, "commands: 0 rows, 0 files written\njobs: 1 rows, 1 files written\n"),
                         done.stderr)

    def test_a_failed_program_changes_no_table(self):
        self.jobs(job("make"))
        self.do_import()
        before = self.files()
        self.jobs(job("make"), job("make"))
        for text in ("#!/bin/sh\necho make; echo make; exit 3\n", "#!/bin/sh\necho make\n"):
            (self.home / "command-kind").write_text(text, encoding="ascii")
            (self.home / "command-kind").chmod(0o755)
            self.configure(base=("lake HOME/lake", "free 1", "jobs HOME/jobs.tsv", "programs HOME"))
            self.assertEqual(self.run_lake("import"), lake.PROGRAM)
            self.assertEqual(self.files(), before)

    def test_only_one_import_works_and_the_folder_is_private(self):
        self.jobs(job("make"))
        with lake_files.open_lake(str(self.lake)):
            self.assertEqual(self.run_lake("import"), lake_files.BUSY)
        self.assertEqual({path.stat().st_mode & 0o077 for path in self.lake.rglob("*")} | {self.lake.stat().st_mode & 0o077}, {0})
        self.lake.chmod(0o750)
        self.assertEqual(self.run_lake("import"), lake.LAKE)

    def test_a_wrong_configuration_is_named_by_its_line(self):
        for line in ("colour red", "free 0", "lake HOME/again", "machine two words", "answers relative", "answers HOME/[a]", "pass"):
            self.configure(line)
            self.assertEqual(self.run_lake("import"), lake.CONFIG, line)
            self.assertIn("line 9", self.err)
        self.configure(base=("lake HOME/lake", "free 1", "jobs HOME/jobs.tsv"))
        self.assertEqual(self.run_lake("import"), lake.CONFIG)
        self.assertFalse(self.lake.exists())

    def test_the_queries_of_the_readme_run(self):
        self.rows(start("c1", NOW - HOUR, "git log"), end("c1", NOW - MINUTE), start("c2", NOW - HOUR))
        self.jobs(job("make", waited=2 * MINUTE, ran=6 * MINUTE), job("make", waited=0, ran=2 * MINUTE))
        self.do_import()
        slowest, waiting = re.findall(r"```sql\n(.*?)```", README.read_text(encoding="utf-8"), re.S)
        self.assertEqual(self.ask(slowest), [("git log", "1", "3540.0", "3540.0")])
        self.assertEqual(self.ask(waiting), [("make", "2", "1.0", "4.0")])


if __name__ == "__main__":
    unittest.main()
