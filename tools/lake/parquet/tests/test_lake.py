import datetime
import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "lake.sh"
MERGE = HERE.parent / "merge.py"
UNKNOWN_TIME = -(2**63)
DAY_US = 86400000000

READER = """
import json
import sys

import duckdb

pattern = sys.argv[1]
rows = duckdb.connect().execute(
    "SELECT system, kind, seq, cause, time_us, received, origin_system, origin_seq, lower(hex(payload)), filename, version "
    "FROM read_parquet(?, filename = true, union_by_name = true) ORDER BY system, seq",
    [pattern],
).fetchall()
types = duckdb.connect().execute("DESCRIBE SELECT * FROM read_parquet(?, union_by_name = true)", [pattern]).fetchall()
print(json.dumps({"rows": rows, "types": [[column[0], column[1]] for column in types]}))
"""

OLD_FORM = """
import os
import sys

import duckdb

for path in sys.argv[1:]:
    duckdb.connect().execute("COPY (SELECT * EXCLUDE (version) FROM read_parquet('%s')) TO '%s' (FORMAT parquet)" % (path, path + ".old"))
    os.replace(path + ".old", path)
"""

PROGRAMS = """
import json
import sys

import duckdb

connection = duckdb.connect()
connection.execute(sys.argv[1])
rows = connection.execute("SELECT lake, system, seq, version, version_digest FROM lake_programs ORDER BY lake, system, seq").fetchall()
print(json.dumps({"rows": rows, "programs": connection.execute(sys.argv[2]).fetchall()}))
"""

README_LAKES = "'<lake>/*/*/*/*.parquet', '<other lake>/*/*/*/*.parquet'"
FIRST, SECOND, THIRD, FOURTH = "aa" * 32, "bb" * 32, "cc" * 32, "dd" * 32


def readme_questions(lakes):
    text = (HERE.parent / "README.md").read_text(encoding="utf-8")
    view, programs = [part.split("\n```", 1)[0] for part in text.split("```sql\n")[1:]]
    assert view.count(README_LAKES) == 1
    return view.replace(README_LAKES, ", ".join("'%s/*/*/*/*.parquet'" % lake for lake in lakes)), programs


def version_line(system, seq, index, digest):
    payload = digest + index.to_bytes(2, "little").hex() + "0100" + "00000000"
    return "%d\t2\t%d\t0\t0\t0\t0\t0\t%s\t0\n" % (system, seq, payload)


def event_line(system, seq, version):
    return "%d\t4097\t%d\t0\t0\t0\t0\t0\t\t%d\n" % (system, seq, version)


def ask_programs(lakes):
    command = [tool("LAKE_UV"), "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-c"]
    result = subprocess.run(command + [PROGRAMS, *readme_questions(lakes)], env=lake_environment(), capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr
    return json.loads(result.stdout)


def tool(name):
    path = os.environ.get(name, "")
    if not path:
        raise unittest.SkipTest("set %s to run the lake script tests" % name)
    return path


def lake_environment(extra=None):
    environment = dict(os.environ)
    environment["LAKE_UV"] = tool("LAKE_UV")
    environment.update(extra or {})
    return environment


def generate(raw, groups):
    subprocess.run([tool("LAKEGEN"), str(raw), str(groups)], check=True, timeout=60)


def run_lake(raw, lake, extra=None, check=True):
    command = [str(SCRIPT), tool("LAKEPRINT"), str(raw), str(lake)]
    result = subprocess.run(command, env=lake_environment(extra), timeout=300, start_new_session=True, check=False)
    if check:
        assert result.returncode == 0, result.returncode
    return result.returncode


def read_lake(lake):
    pattern = str(lake / "*" / "*" / "*" / "*.parquet")
    command = [tool("LAKE_UV"), "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-c"]
    result = subprocess.run(command + [READER, pattern], env=lake_environment(), capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr
    stored = json.loads(result.stdout)
    for row in stored["rows"]:
        row[9] = pathlib.Path(row[9]).relative_to(lake).as_posix()
    return stored


def printed_rows(raw, work):
    marks = work / "empty-marks"
    marks.write_text("")
    result = subprocess.run([tool("LAKEPRINT"), str(raw), str(marks)], capture_output=True, text=True, timeout=60, check=True)
    return [line.split("\t") for line in result.stdout.splitlines() if line[:1].isdigit()]


def day_of(time_us):
    if time_us == UNKNOWN_TIME:
        return "unknown"
    return (datetime.date(1970, 1, 1) + datetime.timedelta(days=time_us // DAY_US)).isoformat()


def stored_row(row):
    system, kind, seq, cause, time_us, received, origin_system, origin_seq, payload, filename, version = row
    folder = pathlib.Path(filename)
    first, last = folder.stem.split("-")[1:3]
    place = [folder.parent.parent.parent.name, folder.parent.parent.name, folder.parent.name, int(first), int(last)]
    fields = [str(system), str(kind), str(seq), str(cause), str(time_us), "1" if received else "0"]
    return fields + [str(origin_system), str(origin_seq), payload, "0" if version is None else str(version)], place


def make_old_form(lake):
    paths = sorted(path for path in lake.rglob("*.parquet"))
    command = [tool("LAKE_UV"), "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-c"]
    result = subprocess.run(command + [OLD_FORM] + [str(path) for path in paths], env=lake_environment(), capture_output=True, text=True, timeout=120)
    assert result.returncode == 0, result.stderr
    return {path.relative_to(lake).as_posix() for path in paths}


def crash_tools(folder, counter):
    for name in ("mv", "sync", "uv"):
        real = tool("LAKE_UV") if name == "uv" else shutil.which(name)
        script = folder / name
        script.write_text(
            "#!/bin/sh\n"
            'count=$(($(cat "%s") + 1))\n'
            'echo "$count" > "%s"\n'
            'if [ "$count" -eq "$LAKE_CRASH_AT" ]; then kill -KILL 0; fi\n'
            'exec %s "$@"\n' % (counter, counter, real)
        )
        script.chmod(0o755)


class LakeScript(unittest.TestCase):
    def setUp(self):
        base = os.environ.get("LAKE_TEST_TMP", None)
        self.work = pathlib.Path(tempfile.mkdtemp(prefix="lake-", dir=base))
        self.addCleanup(shutil.rmtree, self.work, True)

    def test_duckdb_reads_every_column_back(self):
        raw = self.work / "raw" / "events"
        lake = self.work / "lake"
        raw.parent.mkdir()
        generate(raw, 11)
        expected = printed_rows(raw, self.work)
        run_lake(raw, lake)
        stored = read_lake(lake)
        self.assertEqual([name for name, _ in stored["types"]][:10], ["system", "kind", "seq", "cause", "time_us", "received",
                                                                      "origin_system", "origin_seq", "payload", "version"])
        self.assertEqual([kind for _, kind in stored["types"]][:10], ["USMALLINT", "USMALLINT", "UBIGINT", "UBIGINT", "BIGINT",
                                                                      "BOOLEAN", "USMALLINT", "UBIGINT", "BLOB", "USMALLINT"])
        rows = [stored_row(row) for row in stored["rows"]]
        self.assertEqual(sorted(fields for fields, _ in rows), sorted(expected))
        for fields, place in rows:
            self.assertEqual(place[:3], [fields[0], fields[1], day_of(int(fields[4]))])
            self.assertTrue(place[3] <= int(fields[2]) <= place[4])
        days = {place[2] for _, place in rows}
        self.assertIn("unknown", days)
        self.assertIn("1969-12-31", days)
        self.assertTrue(any(fields[5] == "1" for fields, _ in rows))
        self.assertTrue(any(fields[8] == "" for fields, _ in rows))

    def lake_after(self, raw_base, name, crash_at):
        raw = self.work / name / "raw" / "events"
        lake = self.work / name / "lake"
        tools = self.work / name / "tools"
        counter = self.work / name / "counter"
        tools.mkdir(parents=True)
        shutil.copytree(raw_base.parent, raw.parent)
        counter.write_text("0")
        crash_tools(tools, counter)
        crashing = {"PATH": "%s:%s" % (tools, os.environ.get("PATH", "")), "LAKE_CRASH_AT": str(crash_at), "LAKE_UV": str(tools / "uv")}
        status = run_lake(raw, lake, crashing, check=False)
        run_lake(raw, lake)
        generate(raw, 9)
        run_lake(raw, lake)
        self.assertFalse((lake / ".batch").exists())
        return status, int(counter.read_text()), read_lake(lake)["rows"]

    def test_a_rerun_after_a_crash_gives_each_row_once(self):
        raw_base = self.work / "base" / "events"
        raw_base.parent.mkdir()
        generate(raw_base, 5)
        status, steps, reference = self.lake_after(raw_base, "reference", 0)
        self.assertEqual(status, 0)
        self.assertGreater(steps, 4)
        keys = [(row[0], row[2]) for row in reference]
        self.assertEqual(len(keys), len(set(keys)))
        for crash_at in range(1, steps + 1):
            status, _, rows = self.lake_after(raw_base, "crash-%d" % crash_at, crash_at)
            self.assertNotEqual(status, 0, crash_at)
            self.assertEqual(rows, reference, crash_at)

    def mixed_lake(self):
        raw = self.work / "raw" / "events"
        lake = self.work / "lake"
        raw.parent.mkdir()
        generate(raw, 5)
        run_lake(raw, lake)
        old_files = make_old_form(lake)
        marks_before = (lake / "marks").read_text()
        generate(raw, 9)
        run_lake(raw, lake)
        return raw, lake, old_files, marks_before

    def test_old_days_are_unknown(self):
        _, lake, old_files, _ = self.mixed_lake()
        rows = read_lake(lake)["rows"]
        counts = {}
        for row in rows:
            version = row[10]
            counts[version] = counts.get(version, 0) + 1
            if row[9] in old_files:
                self.assertIsNone(version)
        self.assertEqual(counts, {None: 17, 1: 1, 7: 4, 65535: 2})
        self.assertNotIn(0, counts)

    def test_the_lake_goes_on(self):
        raw, lake, _, marks_before = self.mixed_lake()
        self.assertTrue(marks_before.startswith("lakemarks 1\n"))
        rows = read_lake(lake)["rows"]
        self.assertEqual(len(rows), 24)
        keys = [(row[0], row[2]) for row in rows]
        self.assertEqual(len(keys), len(set(keys)))
        expected = sorted(fields[:9] for fields in printed_rows(raw, self.work))
        actual = sorted(stored_row(row)[0][:9] for row in rows)
        self.assertEqual(actual, expected)

    def lake_of_lines(self, name, lines):
        lake = self.work / name
        printed = self.work / (name + ".printed")
        printer = self.work / (name + ".sh")
        printed.write_text("".join(lines) + "lakemarks 1\n")
        printer.write_text('#!/bin/sh\nexec cat "%s"\n' % printed)
        printer.chmod(0o755)
        subprocess.run([str(SCRIPT), str(printer), "unused", str(lake)], env=lake_environment(), timeout=300, check=True)
        return str(lake)

    def test_readme_version_join_uses_index(self):
        lake = self.lake_of_lines("one", [
            version_line(1, 1, 1, FIRST), event_line(1, 2, 1), event_line(1, 3, 2), event_line(1, 4, 1),
            version_line(1, 5, 1, SECOND), event_line(1, 6, 1), event_line(1, 7, 0),
            version_line(1, 8, 258, THIRD), event_line(1, 9, 258),
            version_line(2, 3, 1, FOURTH), event_line(2, 4, 1),
        ])
        expected = [
            [lake, 1, 1, None, None], [lake, 1, 2, 1, FIRST], [lake, 1, 3, 2, None], [lake, 1, 4, 1, FIRST],
            [lake, 1, 5, None, None], [lake, 1, 6, 1, SECOND], [lake, 1, 7, None, None],
            [lake, 1, 8, None, None], [lake, 1, 9, 258, THIRD],
            [lake, 2, 3, None, None], [lake, 2, 4, 1, FOURTH],
        ]
        self.assertEqual(ask_programs([lake])["rows"], expected)

    def test_two_files_with_the_same_number_are_two_programs(self):
        one = self.lake_of_lines("one", [version_line(1, 1, 1, FIRST), event_line(1, 3, 1)])
        two = self.lake_of_lines("two", [version_line(1, 2, 1, SECOND), event_line(1, 3, 1), version_line(1, 4, 2, FIRST), event_line(1, 5, 2)])
        answer = ask_programs([one, two])
        known = [row for row in answer["rows"] if row[4] is not None]
        self.assertEqual(known, [[one, 1, 3, 1, FIRST], [two, 1, 3, 1, SECOND], [two, 1, 5, 2, FIRST]])
        self.assertEqual(answer["programs"], [[FIRST, 2, 2], [SECOND, 1, 1], [None, 2, 3]])

    def lake_of_two_batches(self):
        raw = self.work / "raw" / "events"
        lake = self.work / "lake"
        raw.parent.mkdir()
        generate(raw, 40)
        run_lake(raw, lake, extra={"LAKE_MEMORY": "500MB"})
        generate(raw, 80)
        run_lake(raw, lake)
        return lake

    def test_merge_keeps_every_row_of_closed_days(self):
        lake = self.lake_of_two_batches()
        before = sorted(stored_row(row)[0] for row in read_lake(lake)["rows"])
        today = "1969-12-31"
        open_files = sorted(path.relative_to(lake) for path in lake.glob("*/*/%s/*" % today))
        self.assertEqual(run_merge(lake, today), 0)
        self.assertEqual(sorted(stored_row(row)[0] for row in read_lake(lake)["rows"]), before)
        self.assertEqual(sorted(path.relative_to(lake) for path in lake.glob("*/*/%s/*" % today)), open_files)
        for folder in lake.glob("*/*/*"):
            if folder.name != today:
                self.assertEqual(len(list(folder.iterdir())), 1, folder)
        self.assertFalse((lake / ".merge").exists())

    def test_merge_stopped_between_the_steps_is_finished(self):
        lake = self.lake_of_two_batches()
        folder = max(lake.glob("*/*/*"), key=lambda place: len(list(place.iterdir())))
        parts = sorted(path.name for path in folder.iterdir())
        self.assertGreater(len(parts), 1)
        before = sorted(stored_row(row)[0] for row in read_lake(lake)["rows"])
        plan = {"folder": folder.relative_to(lake).as_posix(), "made": "part-0-0.parquet", "old": parts}
        (folder / "merging.tmp").write_text("half")
        (lake / ".merge").write_text(json.dumps(plan))
        self.assertEqual(run_merge(lake, "unknown-today"), 0)
        self.assertEqual(sorted(stored_row(row)[0] for row in read_lake(lake)["rows"]), before)
        shutil.copy(next(folder.iterdir()), folder / "part-0-0.parquet")
        (lake / ".merge").write_text(json.dumps(dict(plan, old=[path.name for path in folder.iterdir() if path.name != "part-0-0.parquet"])))
        self.assertEqual(run_merge(lake, "unknown-today"), 0)
        self.assertEqual(sorted(stored_row(row)[0] for row in read_lake(lake)["rows"]), before)


def run_merge(lake, today):
    command = [tool("LAKE_UV"), "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B", str(MERGE), str(lake), "--today", today]
    return subprocess.run(command, env=lake_environment(), timeout=300, check=False).returncode


if __name__ == "__main__":
    unittest.main()
