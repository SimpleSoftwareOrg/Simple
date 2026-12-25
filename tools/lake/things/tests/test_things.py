"""python3 -I -B tools/lake/things/tests/test_things.py -v: tickets, comments and commits as Parquet. DuckDB comes through uv, offline."""

import calendar
import collections
import contextlib
import io
import json
import os
import pathlib
import random
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parent.parent / "tables"), str(HERE.parent.parent / "tables" / "tests")]
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    os.execvp(os.environ.get("LAKE_UV") or "uv", [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                                                  "python", "-I", "-B", str(HERE / "test_things.py")] + sys.argv[1:])

import lake
import lake_builds
import lake_files
import lakekit
import things

HEAD = "project\tdigest\ttime_ms\tpull\ttickets\tfiles\tadded\tremoved\tfolders\tmerge\n"
MARKER = "secretmarker"
EXAMPLES = """day\tproject\topened\tclosed_since
2026-01-02\tamber\t2\t1
2026-01-03\tamber\t1\t1
2026-01-03\tbirch\t1\t0
project\ttickets\tmedian_days\tlongest_days
amber\t2\t1.75\t2.0
id\tday\treplaced_by\tfiles\tadded\tremoved
amber@bbbbbbbbbbbb\t2026-01-05\tamber@cccccccccccc\t1\t7\t0
"""
KINDS = ("ticket", "review", "commit", "decision", "document", "note", "message")
AUTHORS = ("owner", "agent", "program", "outside")
STATES = ("open", "closed", "merged", "replaced", "waiting", None)


def millis(moment):
    return calendar.timegm(time.strptime(moment, "%Y-%m-%dT%H")) * 1000


def link_of(number, word="issues"):
    return "https://code.example/demo/amber/%s/%d" % (word, number)


def thing(name, kind="ticket", at="2026-01-02T00", state=None, project="amber", author="agent",
          title=MARKER + " one", text=MARKER + " two", **more):
    row = {"id": name, "kind": kind, "project": project, "title": title, "author": author, "text": text, **more}
    if at is not None:
        row["time_ms"] = millis(at) if isinstance(at, str) else at
    if state is not None:
        row["state"] = state
    return json.dumps(row, ensure_ascii=False) + "\n"


def commit(digit, at, pull="", tickets="", files=1, added=0, removed=0, folders=".", merge=0, project="amber"):
    when = "" if at is None else str(millis(at) if isinstance(at, str) else at)
    digest = digit * 40 if len(digit) == 1 else digit
    return "\t".join(map(str, (project, digest, when, pull, tickets, files, added, removed, folders, merge))) + "\n"


def run_killed(arguments, left):
    killer = lakekit.Killer(left)
    write_parquet = lake_files.write_parquet
    for module in (things, lake_files, lake_builds):
        module.os = killer
    lake_files.open = lambda path, mode="r", **more: (
        killer.writes(path, open, path, mode, **more) if "w" in mode else open(path, mode, **more))
    lake_files.write_parquet = lambda connection, query, path: killer.writes(path, write_parquet, connection, query, path)
    return things.run(arguments)


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        self.home.mkdir(mode=0o700)
        self.lake = self.home / "lake"
        self.views = self.home / "views"
        self.views.mkdir()
        tables_views = (HERE.parent.parent / "tables" / "views.sql").read_text(encoding="utf-8")
        things_views = (HERE.parent / "views.sql").read_text(encoding="utf-8")
        (self.views / "views.sql").write_text(tables_views + "\n" + things_views, encoding="utf-8")
        old_here = lake.HERE
        lake.HERE = str(self.views)
        self.addCleanup(setattr, lake, "HERE", old_here)
        self.configure()

    def configure(self, *lines, base=("lake HOME/lake", "free 1", "machine desk", "things HOME/tickets",
                                      "things HOME/history", "commits HOME/history")):
        text = "".join(line + "\n" for line in base + lines)
        (self.home / "things.conf").write_text(text.replace("HOME", str(self.home)), encoding="utf-8")
        (self.home / "lake.conf").write_text(("lake %s/lake\nfree 1\n" % self.home), encoding="utf-8")

    def put(self, relative, text):
        path = self.home / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def fill(self):
        self.put("tickets/amber/000100.things.jsonl",
                 thing("amber-1", state="open", link=link_of(1)) +
                 thing("amber-2", at="2026-01-02T12", state="closed", author="outside", replaced_by="amber-5", link=link_of(2)) +
                 thing("amber-2-c7", "message", at="2026-01-03T00", link=link_of(2)) +
                 thing("amber-3", at="2026-01-03T00", state="closed", link=link_of(3)) +
                 thing("amber-5", at="2026-01-03T12", state="merged", link=link_of(5, "pull")))
        self.put("tickets/birch/000100.things.jsonl",
                 thing("birch-1", at="2026-01-03T23", state="open", project="birch"))
        self.put("history/amber/2026-01.things.jsonl",
                 thing("amber@" + "a" * 12, "commit", at="2026-01-04T00") +
                 thing("amber@" + "b" * 12, "commit", at="2026-01-05T00", state="replaced", replaced_by="amber@" + "c" * 12) +
                 thing("amber@" + "c" * 12, "commit", at=None))
        self.put("history/amber/2026-01.commits.tsv",
                 HEAD +
                 commit("a", "2026-01-04T00", 5, "2,1", 2, 10, 3, "docs,lib/fmt") +
                 commit("b", "2026-01-05T00", "", "3", 1, 7, 0, ".") +
                 commit("c", None, "", "", 1, 0, 7, "."))
        for project in ("tickets/amber", "tickets/birch", "history/amber"):
            self.put(project + "/about.json", "{}\n")

    def run_things(self, arguments=None):
        out, err = io.StringIO(), io.StringIO()
        args = [str(self.home / "things.conf"), "import"] if arguments is None else arguments
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = things.main(args)
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def do_import(self):
        self.assertEqual(self.run_things(), lake_files.DONE, self.err)

    def ask_file(self, path):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                code = lake.run([str(self.home / "lake.conf"), "ask", str(path)], 0)
            except lake.Stop as stop:
                lake.say(str(stop))
                code = stop.code
        self.out, self.err = out.getvalue(), err.getvalue()
        self.assertEqual(code, lake_files.DONE, self.err)
        return self.out

    def ask(self, query):
        path = self.put("query.sql", query)
        text = self.ask_file(path)
        lines = text.splitlines()
        return lines[0].split("\t"), [tuple(line.split("\t")) for line in lines[1:]]

    def files(self):
        return {str(path.relative_to(self.lake)): path.read_bytes() for path in sorted(self.lake.glob("*/*/*.parquet"))}

    def stats(self):
        return {str(path.relative_to(self.lake)): (os.stat(path).st_ino, os.stat(path).st_mtime_ns)
                for path in sorted(self.lake.glob("*/*/*.parquet"))}


class Tables(Home):
    def test_the_tables_are_as_written_down(self):
        self.fill()
        self.do_import()
        self.assertEqual(self.out, "things: 9 rows, 5 files written, 0 removed\ncommits: 3 rows, 3 files written, 0 removed\n")
        self.assertEqual(self.err, "")
        expected_files = {
            "things/2026-01/things-20260102.parquet",
            "things/2026-01/things-20260103.parquet",
            "things/2026-01/things-20260104.parquet",
            "things/2026-01/things-20260105.parquet",
            "things/unknown/things-unknown.parquet",
            "commits/2026-01/commits-20260104.parquet",
            "commits/2026-01/commits-20260105.parquet",
            "commits/unknown/commits-unknown.parquet",
        }
        self.assertEqual(set(self.files()), expected_files)
        cols, rows = self.ask("FROM things WHERE id = 'amber-2'")
        self.assertEqual(cols, ["machine", "run", "ticket", "time", "project", "id", "kind", "state",
                                "author", "link", "replaced_by", "title_size", "text_size"])
        self.assertEqual(rows, [("desk", "", "amber-2", "2026-01-02 12:00:00", "amber", "amber-2",
                                 "ticket", "closed", "outside", link_of(2), "amber-5", "16", "16")])
        commit_cols, _ = self.ask("FROM commits LIMIT 0")
        self.assertEqual(commit_cols, ["machine", "run", "ticket", "time", "project", "digest",
                                       "pull", "tickets", "files", "added", "removed", "folders", "merge"])

    def test_the_ticket_of_a_row(self):
        self.fill()
        self.do_import()
        _, rows = self.ask("SELECT id, ticket FROM things ORDER BY id")
        by_id = dict(rows)
        self.assertEqual(by_id["amber-2-c7"], "amber-2")
        self.assertEqual(by_id["amber@" + "a" * 12], "")
        self.assertEqual(by_id["amber@" + "b" * 12], "")
        self.assertEqual(by_id["amber@" + "c" * 12], "")
        _, commits = self.ask("SELECT left(digest, 1), ticket FROM commits ORDER BY digest")
        self.assertEqual(commits, [("a", ""), ("b", "amber-3"), ("c", "")])

    def test_counts_equal_plain_python(self):
        draw = random.Random(1303)
        projects = ("amber", "birch", "cedar")
        base_ms = millis("2026-01-01T00")
        things_by_project = {project: [] for project in projects}
        expected_things = collections.Counter()
        for index in range(2000):
            project = draw.choice(projects)
            kind = draw.choice(KINDS)
            state = draw.choice(STATES)
            has_time = draw.random() >= 0.1
            day_offset = draw.randrange(40) if has_time else None
            at = None if day_offset is None else base_ms + day_offset * 86400000 + draw.randrange(86400) * 1000
            day = "unknown" if day_offset is None else time.strftime("%Y-%m-%d", time.gmtime(at // 1000))
            name = "%s-%d" % (project, index)
            things_by_project[project].append(thing(name, kind=kind, at=at, state=state, project=project, author=draw.choice(AUTHORS)))
            expected_things[(project, kind, "" if state is None else state, day)] += 1
        for project, lines in things_by_project.items():
            self.put("tickets/%s/000100.things.jsonl" % project, "".join(lines))
            self.put("tickets/%s/about.json" % project, "{}\n")
        commits_by_project = {project: [] for project in projects}
        expected_commits = collections.defaultdict(lambda: [0, 0, 0])
        for index in range(300):
            project = draw.choice(projects)
            has_time = draw.random() >= 0.1
            day_offset = draw.randrange(40) if has_time else None
            at = None if day_offset is None else base_ms + day_offset * 86400000 + draw.randrange(86400) * 1000
            day = "unknown" if day_offset is None else time.strftime("%Y-%m-%d", time.gmtime(at // 1000))
            files = draw.randrange(1, 20)
            added = draw.randrange(200)
            removed = draw.randrange(200)
            digest = "%040x" % index
            commits_by_project[project].append(commit(digest, at, "", "", files, added, removed, ".", 0, project))
            sums = expected_commits[(project, day)]
            sums[0] += files
            sums[1] += added
            sums[2] += removed
        for project, lines in commits_by_project.items():
            self.put("history/%s/2026-01.commits.tsv" % project, HEAD + "".join(lines))
            self.put("history/%s/about.json" % project, "{}\n")
        self.configure(base=("lake HOME/lake", "free 1", "things HOME/tickets", "commits HOME/history"))
        self.do_import()
        _, got_things = self.ask(
            "SELECT project, kind, coalesce(state, ''), coalesce(strftime(time, '%Y-%m-%d'), 'unknown'), count(*) "
            "FROM things GROUP BY ALL ORDER BY ALL")
        self.assertEqual({tuple(row[:4]): int(row[4]) for row in got_things}, dict(expected_things))
        _, got_commits = self.ask(
            "SELECT project, coalesce(strftime(time, '%Y-%m-%d'), 'unknown'), sum(files), sum(added), sum(removed) "
            "FROM commits GROUP BY ALL ORDER BY ALL")
        self.assertEqual({tuple(row[:2]): [int(row[2]), int(row[3]), int(row[4])] for row in got_commits}, dict(expected_commits))

    def test_the_examples_answer(self):
        self.fill()
        self.do_import()
        answer = self.ask_file(HERE.parent / "things.sql")
        self.assertEqual(answer, EXAMPLES)

    def test_no_word_of_a_ticket_is_in_a_table(self):
        self.fill()
        self.put("tickets/amber/000100.things.jsonl",
                 thing("amber-2", at="2026-01-02T12", state="closed", author="outside", replaced_by="amber-5",
                       link=link_of(2), note=MARKER))
        self.do_import()
        plain = self.home / "plain"
        plain.mkdir()
        connection = duckdb.connect()
        found = bytearray()
        for index, path in enumerate(sorted(self.lake.glob("*/*/*.parquet"))):
            target = plain / ("%d.parquet" % index)
            connection.execute("COPY (FROM read_parquet(%s)) TO %s (FORMAT parquet, COMPRESSION uncompressed)" %
                               (lake_files.literal(str(path)), lake_files.literal(str(target))))
            found.extend(target.read_bytes())
        for path in (self.lake / "work").rglob("*"):
            if path.is_file():
                found.extend(path.read_bytes())
        found.extend(self.out.encode("utf-8"))
        found.extend(self.err.encode("utf-8"))
        self.assertIn(b"amber-2", found)
        self.assertNotIn(MARKER.encode("utf-8"), found)


class Updates(Home):
    def test_a_second_import_changes_no_file(self):
        self.fill()
        self.do_import()
        before = self.stats()
        self.assertEqual(len(before), 8)
        self.do_import()
        self.assertEqual(self.stats(), before)
        self.assertEqual(self.out.count("0 files written"), 2)

    def test_a_ticket_that_was_closed_stands_once(self):
        self.put("tickets/amber/000100.things.jsonl", thing("amber-1", at="2026-01-02T00", state="open"))
        self.put("tickets/amber/about.json", "{}\n")
        self.configure(base=("lake HOME/lake", "free 1", "things HOME/tickets"))
        self.do_import()
        self.put("tickets/amber/000100.things.jsonl", thing("amber-1", at="2026-01-02T00", state="closed"))
        self.do_import()
        self.assertEqual(self.out, "things: 1 rows, 1 files written, 0 removed\n")
        self.assertEqual(list(self.files()), ["things/2026-01/things-20260102.parquet"])
        _, rows = self.ask("SELECT id, state FROM things")
        self.assertEqual(rows, [("amber-1", "closed")])

    def changed_files(self, before):
        after = self.stats()
        return {name for name in before.keys() | after.keys() if before.get(name) != after.get(name)}

    def test_a_reverted_commit_changes_only_its_old_day(self):
        self.fill()
        self.do_import()
        before = self.stats()
        path = self.home / "history/amber/2026-01.things.jsonl"
        lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
        lines[0] = thing("amber@" + "a" * 12, "commit", at="2026-01-04T00", state="replaced", replaced_by="amber@" + "b" * 12)
        path.write_text("".join(lines), encoding="utf-8")
        self.do_import()
        self.assertEqual(self.changed_files(before), {"things/2026-01/things-20260104.parquet"})
        _, rows = self.ask("SELECT state, replaced_by FROM things WHERE id = 'amber@%s'" % ("a" * 12))
        self.assertEqual(rows, [("replaced", "amber@" + "b" * 12)])

    def test_another_machine_changes_all_files(self):
        self.fill()
        self.do_import()
        before = self.stats()
        path = self.home / "things.conf"
        path.write_text(path.read_text(encoding="utf-8").replace("machine desk", "machine shelf"), encoding="utf-8")
        self.do_import()
        self.assertEqual(self.changed_files(before), set(before))
        self.assertEqual(len(before), 8)

    def test_what_is_gone_is_gone(self):
        self.fill()
        self.do_import()
        before = self.stats()
        self.put("tickets/amber/000100.things.jsonl",
                 thing("amber-3", at="2026-01-03T00", state="closed", link=link_of(3)) +
                 thing("amber-5", at="2026-01-03T12", state="merged", link=link_of(5, "pull")))
        self.do_import()
        self.assertEqual(self.out, "things: 6 rows, 1 files written, 1 removed\ncommits: 3 rows, 0 files written, 0 removed\n")
        after = self.stats()
        self.assertNotIn("things/2026-01/things-20260102.parquet", after)
        self.assertNotEqual(after["things/2026-01/things-20260103.parquet"], before["things/2026-01/things-20260103.parquet"])
        for name in ("things/2026-01/things-20260104.parquet", "things/2026-01/things-20260105.parquet",
                     "things/unknown/things-unknown.parquet", "commits/2026-01/commits-20260104.parquet",
                     "commits/2026-01/commits-20260105.parquet", "commits/unknown/commits-unknown.parquet"):
            self.assertEqual(after[name], before[name], name)


class Forms(Home):
    def test_damaged_lines_are_counted(self):
        bad = [
            json.dumps({"kind": "ticket", "project": "amber", "title": "t", "author": "agent", "text": "x"}),
            thing("a 1"),
            thing("a" * 129),
            thing("amber-2", kind="idea"),
            thing("amber-2", project="a/b"),
            json.dumps({"id": "amber-2", "kind": "ticket", "project": "amber", "author": "agent", "text": "x"}),
            '{"id":"amber-2","kind":"ticket","project":"amber","title":"one","title":"two","author":"agent","text":"x"}',
            thing("amber-2", title="a\nb"),
            thing("amber-2", title="a" * 201),
            thing("amber-2", title="\u00e9" * 101),
            thing("amber-2", text="a" * 1048577),
            thing("amber-2", at=1.5),
            thing("amber-2", at=True),
            thing("amber-2", at=-1),
            thing("amber-2", at=253402300800000),
            thing("amber-2", state="very open"),
            thing("amber-2", link="a b"),
            thing("amber-2", author="me"),
            '{"id": "amber-9"',
            "[]",
        ]
        self.assertEqual(len(bad), 20)
        lines = [thing("amber-1")] + [line.rstrip("\n") + "\n" for line in bad] + [thing("amber-3", at="2026-01-03T00")]
        self.put("tickets/amber/000100.things.jsonl", "".join(lines))
        self.put("tickets/amber/about.json", "{}\n")
        self.configure(base=("lake HOME/lake", "free 1", "things HOME/tickets"))
        self.do_import()
        self.assertIn("20 damaged things, 0 damaged commits", self.err)
        _, rows = self.ask("SELECT id FROM things ORDER BY id")
        self.assertEqual(rows, [("amber-1",), ("amber-3",)])

    def test_borders_fit(self):
        lines = [
            thing("a" * 128),
            thing("amber-2", title="t" * 200),
            thing("amber-3", title="\u00e9" * 100),
            thing("amber-4", text="x" * 1048576),
            thing("amber-5", at=0),
            thing("amber-6", at=253402300799999),
            thing("amber-7", state=None),
        ]
        self.put("tickets/amber/000100.things.jsonl", "".join(lines))
        self.put("tickets/amber/about.json", "{}\n")
        self.configure(base=("lake HOME/lake", "free 1", "things HOME/tickets"))
        self.do_import()
        self.assertEqual(self.err, "")
        _, rows = self.ask("SELECT count(*) FROM things")
        self.assertEqual(rows, [("7",)])

    def test_the_same_id(self):
        self.put("tickets/amber/000100.things.jsonl",
                 thing("amber-1", state="open") + thing("amber-1", state="closed"))
        self.put("tickets/amber/about.json", "{}\n")
        self.put("other/amber/000100.things.jsonl", thing("amber-1", state="open"))
        self.put("other/amber/about.json", "{}\n")
        self.configure(base=("lake HOME/lake", "free 1", "things HOME/tickets", "things HOME/other"))
        self.do_import()
        self.assertIn("1 damaged things, 0 damaged commits", self.err)
        _, rows = self.ask("SELECT id, state FROM things")
        self.assertEqual(rows, [("amber-1", "closed")])


class Safety(Home):
    def test_a_source_that_was_not_read_to_its_end(self):
        self.fill()
        self.do_import()
        before = self.files()
        old_things = {name: data for name, data in before.items() if name.startswith("things/")}
        (self.home / "tickets/birch/about.json").unlink()
        self.put("tickets/amber/000100.things.jsonl", thing("amber-1", state="closed"))
        self.assertEqual(self.run_things(), lake_files.SOURCE)
        after = self.files()
        self.assertEqual({name: data for name, data in after.items() if name.startswith("things/")}, old_things)
        self.assertIn("commits: 3 rows, 0 files written, 0 removed", self.out)

    def reset_sources(self):
        for name in ("tickets", "history"):
            path = self.home / name
            if path.exists():
                shutil.rmtree(path)
        self.fill()

    def test_a_source_that_gives_nothing(self):
        self.fill()
        self.do_import()
        before = self.files()
        old_things = {name: data for name, data in before.items() if name.startswith("things/")}
        old_commits = {name: data for name, data in before.items() if name.startswith("commits/")}

        def break_no_tickets():
            shutil.rmtree(self.home / "tickets")

        def break_empty_tickets():
            shutil.rmtree(self.home / "tickets")
            (self.home / "tickets").mkdir()

        def break_damaged_tickets():
            self.put("tickets/amber/000100.things.jsonl", '{"id": "am')
            self.put("tickets/birch/000100.things.jsonl", '{"id": "am')

        def break_bad_head():
            text = (self.home / "history/amber/2026-01.commits.tsv").read_text(encoding="utf-8")
            self.put("history/amber/2026-01.commits.tsv", text.replace("\tpull\t", "\tpulls\t", 1))

        def break_only_head():
            self.put("history/amber/2026-01.commits.tsv", HEAD)

        steps = (
            ("no_tickets", break_no_tickets, "things", old_things, "commits: 3 rows, 0 files written, 0 removed"),
            ("empty_tickets", break_empty_tickets, "things", old_things, "commits: 3 rows, 0 files written, 0 removed"),
            ("damaged_tickets", break_damaged_tickets, "things", old_things, "commits: 3 rows, 0 files written, 0 removed"),
            ("bad_head", break_bad_head, "commits", old_commits, "things: 9 rows, 0 files written, 0 removed"),
            ("only_head", break_only_head, "commits", old_commits, "things: 9 rows, 0 files written, 0 removed"),
        )
        for label, mutate, prefix, kept, expected in steps:
            with self.subTest(label):
                self.reset_sources()
                mutate()
                self.assertEqual(self.run_things(), lake_files.SOURCE, label)
                after = self.files()
                self.assertEqual({name: data for name, data in after.items() if name.startswith(prefix + "/")}, kept, label)
                self.assertIn(expected, self.out, label)

    def test_a_stop_at_every_step(self):
        self.fill()
        self.put("tickets/amber/000200.things.jsonl",
                 thing("amber-10", at="2026-01-06T00", state="open") +
                 thing("amber-11", at="2026-01-07T00", state="open"))
        self.do_import()
        new = self.files()
        self.assertGreaterEqual(len(new), 8)
        self.lake.rename(self.home / "whole")

        self.put("tickets/amber/000100.things.jsonl",
                 thing("amber-3", at="2026-01-03T00", state="open", link=link_of(3)) +
                 thing("amber-5", at="2026-01-03T12", state="merged", link=link_of(5, "pull")))
        self.put("tickets/amber/000200.things.jsonl",
                 thing("amber-0", at="2026-01-01T00", state="open"))
        self.put("tickets/birch/000100.things.jsonl", "")
        self.put("history/amber/2026-01.commits.tsv", HEAD + commit("a", "2026-01-04T00", 5, "2,1", 2, 10, 3, "docs,lib/fmt"))
        self.do_import()
        old = self.files()
        self.lake.rename(self.home / "old")

        self.fill()
        self.put("tickets/amber/000200.things.jsonl",
                 thing("amber-10", at="2026-01-06T00", state="open") +
                 thing("amber-11", at="2026-01-07T00", state="open"))
        for left in range(1000):
            subprocess.run(["cp", "-a", str(self.home / "old"), str(self.lake)], check=True)
            done = subprocess.run([sys.executable, "-I", "-B", str(HERE / "test_things.py"),
                                   "--killed", str(left), str(self.home / "things.conf")],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
            for name, data in self.files().items():
                self.assertIn(data, (old.get(name), new.get(name)), (left, name))
            if done.returncode == 0:
                self.assertEqual(self.files(), new, left)
                self.assertEqual(os.listdir(self.lake / "work"), [], left)
                break
            self.assertEqual(done.returncode, -9, left)
            self.do_import()
            self.assertEqual(self.files(), new, left)
            self.assertEqual(os.listdir(self.lake / "work"), [], left)
            shutil.rmtree(self.lake)
        self.assertGreater(left, 80)

    def test_wrong_configurations(self):
        configs = [
            ("free 1\nthings HOME/tickets\n", None),
            ("lake HOME/lake\nthings HOME/tickets\n", None),
            ("lake HOME/lake\nfree 1\n", None),
            ("lake HOME/lake\nfree 1\nthings HOME/tickets\ncolour red\n", "line 4"),
            ("lake HOME/lake\nfree 1\nthings HOME/tickets\nlake HOME/other\n", "line 4"),
            ("lake HOME/lake\nfree 1\n" + "".join("things HOME/t%d\n" % i for i in range(17)), "line 19"),
            ("lake HOME/lake\nfree 1\nthings HOME/*\n", "line 3"),
        ]
        for text, line_word in configs:
            self.put("bad.conf", text.replace("HOME", str(self.home)))
            self.assertEqual(self.run_things([str(self.home / "bad.conf"), "import"]), lake_files.CONFIG, text)
            if line_word:
                self.assertIn(line_word, self.err, text)
            self.assertFalse(self.lake.exists(), text)
        for args in ([], [str(self.home / "things.conf"), "ask"]):
            self.assertEqual(self.run_things(args), lake_files.USAGE, args)
            self.assertFalse(self.lake.exists(), args)
        with lake_files.open_lake(str(self.lake)):
            self.assertEqual(self.run_things(), lake_files.BUSY)
        self.lake.chmod(0o755)
        self.assertEqual(self.run_things(), lake_files.LAKE)


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--killed":
        sys.exit(run_killed([sys.argv[3], "import"], int(sys.argv[2])))
    unittest.main()
