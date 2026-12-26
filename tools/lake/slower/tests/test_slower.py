"""python3 -B tools/lake/slower/tests/test_slower.py -v: invented lake tests for slower.py. DuckDB comes through uv, offline."""

import contextlib
import io
import os
import pathlib
import re
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    uv = os.environ.get("LAKE_UV") or "uv"
    os.execvp(uv, [uv, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                   "python", "-I", "-B", str(HERE / "test_slower.py")] + sys.argv[1:])

import slower
import lake_files

MINUTE = 60000
HOUR = 60 * MINUTE
DAY = 24 * HOUR
NOW = 1699963200000
TODAY = 1699920000000
YESTERDAY = TODAY - DAY
KIND_RE = re.compile(r"[a-z][a-z0-9_-]{0,31}")
NUM_RE = re.compile(r"0|[1-9][0-9]*")


def check_control(text):
    return all(ord(ch) >= 0x20 and not (0x7F <= ord(ch) <= 0x9F) for ch in text)


def check_alarmline(case, raw):
    case.assertTrue(raw.endswith("\n"), raw)
    lines = raw[:-1].split("\n")
    head = lines[0].split("\t")
    case.assertEqual(len(head), 4, head)
    case.assertEqual(head[:2], ["look-1", "slower"])
    case.assertRegex(head[2], "^(?:%s)$" % NUM_RE.pattern)
    case.assertRegex(head[3], "^(?:%s)$" % NUM_RE.pattern)
    count = int(head[3])
    case.assertLessEqual(count, 256)
    case.assertEqual(len(lines) - 1, count, raw)
    seen = set()
    for line in lines[1:]:
        parts = line.split("\t")
        case.assertEqual(len(parts), 8, parts)
        case.assertEqual(parts[0], "alarm-1")
        case.assertRegex(parts[1], "^%s$" % KIND_RE.pattern)
        subject, since, until, run, title, words = parts[2:]
        case.assertTrue(1 <= len(subject.encode("utf-8")) <= 64, subject)
        case.assertRegex(since, "^(?:%s)$" % NUM_RE.pattern)
        case.assertEqual((until, run), ("", ""))
        case.assertTrue(1 <= len(title.encode("utf-8")) <= 96, title)
        case.assertLessEqual(len(words.encode("utf-8")), 480, words)
        for text in (subject, title, words):
            case.assertTrue(check_control(text), text)
        case.assertNotIn((parts[1], subject), seen)
        seen.add((parts[1], subject))


class InventedLake(unittest.TestCase):
    def setUp(self):
        self.reset()

    def reset(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.lake_dir = self.home / "lake"
        self.lake_dir.mkdir(mode=0o700)
        os.chmod(self.lake_dir, 0o700)
        self.config = str(self.home / "lake.conf")
        pathlib.Path(self.config).write_text("lake %s\nfree 1\n" % self.lake_dir, encoding="utf-8")
        self.build_rows = []
        self.action_rows = []
        self.fresh_build = True

    def add_build(self, build_id, command, at_ms, seconds=1, place="a", success=True):
        duration_us = None if seconds is None else round(seconds * 1000000)
        self.build_rows.append((place, "", "", at_ms, build_id, duration_us, command, success, 1, 0))

    def add_action(self, target, place, at_ms, ran_s=100, kind="local", category="ctest_results",
                   exit_code=0, build_id="other", duration_us=1, at_us=None):
        ran_us = None if ran_s is None else round(ran_s * 1000000)
        stamp_us = at_ms * 1000 if at_us is None else at_us
        self.action_rows.append((place, "", "", stamp_us, build_id, duration_us, ran_us, category, target, kind, exit_code, 0, None))

    def runs(self, name, place, old=(100, 10), new=(150, 10), kind="local", category="ctest_results",
             old_at=NOW - 2 * DAY, new_at=NOW - HOUR):
        old_s, old_n = old
        new_s, new_n = new
        for index in range(old_n):
            self.add_action(name, place, old_at - index * MINUTE, old_s, kind, category)
        for index in range(new_n):
            self.add_action(name, place, new_at - index * MINUTE, new_s, kind, category)

    def write_lake(self):
        lake = lake_files.Lake(str(self.lake_dir), lake_files.connect())
        lake.run("builds.sql")
        if self.fresh_build:
            self.add_build("other", "query", NOW - HOUR, 1, "a", True)
        for row in self.build_rows:
            lake.connection.execute("INSERT INTO builds VALUES (?, ?, ?, epoch_ms(?), ?, ?, ?, ?, ?, ?)", list(row))
        for row in self.action_rows:
            lake.connection.execute("INSERT INTO actions VALUES (?, ?, ?, make_timestamp(?), ?, ?, ?, ?, ?, ?, ?, ?, ?)", list(row))
        if self.action_rows:
            lake.write("actions")
        if self.build_rows:
            lake.write("builds")

    def run_slower(self, arguments=None, now=NOW):
        self.write_lake()
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = slower.main([self.config] if arguments is None else arguments, now)
        return code, out.getvalue(), err.getvalue()

    def parse(self, raw):
        lines = raw[:-1].split("\n")
        return lines[0].split("\t"), [line.split("\t") for line in lines[1:]]

    def build_samples(self, count, seconds, prefix, place="a", success=True, kind="local"):
        for index in range(count):
            build_id = "%s-%d" % (prefix, index)
            at_ms = (NOW - 2 * DAY if prefix == "old" else NOW - HOUR) - index * MINUTE
            self.add_build(build_id, "build", at_ms, seconds, place, success)
            self.add_action("root//lib:app", place, at_ms, 1, kind, "c_compile", 0, build_id)


class SlowerTests(InventedLake):
    def test_a_slower_test_is_one_line(self):
        self.runs("root//lib:one", "a", (100, 10), (150, 10))
        code, out, err = self.run_slower()
        expected = (
            "look-1\tslower\t%d\t1\n"
            "alarm-1\ttest-slower\troot//lib:one\t%d\t\t\troot//lib:one became slower\t"
            "Middle of the last 24 hours 150.0 s, of the 7 days before 100.0 s. 10 and 10 runs on a.\n"
        ) % (NOW, TODAY)
        self.assertEqual((code, err), (0, ""))
        self.assertEqual(out, expected)

    def test_a_busy_machine_is_no_slow_test(self):
        self.runs("root//lib:one", "a", (100, 10), (200, 10))
        self.runs("root//lib:one", "b", (100, 10), (100, 10))
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0))

        self.reset()
        self.runs("root//lib:one", "a", (100, 10), (200, 10))
        self.runs("root//lib:one", "b", (100, 3), (100, 0))
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0))

        self.reset()
        self.runs("root//lib:one", "a", (100, 10), (200, 10))
        self.runs("root//lib:one", "b", (100, 10), (200, 10))
        code, out, _ = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, int(head[3])), (0, 1))
        self.assertIn("10 and 10 runs on b.", alarms[0][7])
        self.assertTrue(alarms[0][7].endswith(" Slower on 1 more."))

    def test_the_farm_is_one_machine(self):
        self.runs("root//lib:one", "a", (100, 5), (150, 5), kind="remote")
        self.runs("root//lib:one", "b", (100, 5), (150, 5), kind="remote")
        code, out, _ = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, int(head[3])), (0, 1))
        self.assertIn("10 and 10 runs on remote.", alarms[0][7])

    def test_a_cached_run_is_no_fast_run(self):
        self.runs("root//lib:one", "a", (100, 10), (100, 10))
        self.runs("root//lib:one", "a", (1, 30), (1, 0), kind="action_cache")
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0))

        self.reset()
        self.runs("root//lib:one", "a", (100, 10), (150, 9))
        self.runs("root//lib:one", "a", (150, 0), (150, 5), kind="local_action_cache")
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0))

    def test_ten_runs_and_not_nine(self):
        for old_n, new_n, want in ((10, 9, 0), (9, 10, 0), (10, 10, 1)):
            self.reset()
            self.runs("root//lib:one", "a", (100, old_n), (150, new_n))
            code, out, _ = self.run_slower()
            self.assertEqual((code, int(self.parse(out)[0][3])), (0, want), (old_n, new_n))

    def test_half_as_long_again_and_ten_seconds(self):
        for old_s, new_s, want in ((100, 149, 0), (100, 150, 1), (10, 19.9, 0), (10, 20, 1), (200, 100, 0)):
            self.reset()
            self.runs("root//lib:one", "a", (old_s, 10), (new_s, 10))
            code, out, _ = self.run_slower()
            self.assertEqual((code, int(self.parse(out)[0][3])), (0, want), (old_s, new_s))

    def test_the_ends_of_the_two_times(self):
        for at_ms, want in ((NOW - 8 * DAY, 1), (NOW - 8 * DAY - 1, 0)):
            self.reset()
            self.runs("root//lib:one", "a", (100, 9), (150, 10))
            self.add_action("root//lib:one", "a", at_ms, 100)
            code, out, _ = self.run_slower()
            self.assertEqual((code, int(self.parse(out)[0][3])), (0, want), at_ms)

        for at_ms, want in ((NOW - DAY, 1), (NOW, 0)):
            self.reset()
            self.runs("root//lib:one", "a", (100, 10), (150, 9))
            self.add_action("root//lib:one", "a", at_ms, 150)
            code, out, _ = self.run_slower()
            self.assertEqual((code, int(self.parse(out)[0][3])), (0, want), at_ms)

    def test_failed_and_unknown_runs_do_not_count(self):
        cases = (
            dict(ran_s=150, exit_code=1, category="ctest_results"),
            dict(ran_s=None, exit_code=0, category="ctest_results"),
            dict(ran_s=150, exit_code=0, category="c_compile"),
        )
        for extra in cases:
            self.reset()
            self.runs("root//lib:one", "a", (100, 10), (150, 9))
            self.add_action("root//lib:one", "a", NOW - 30 * MINUTE, **extra)
            code, out, _ = self.run_slower()
            self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0), extra)

    def test_builds_are_judged_by_their_command(self):
        self.build_samples(10, 100, "old")
        self.build_samples(10, 150, "new")
        code, out, _ = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, int(head[3])), (0, 1))
        self.assertEqual(alarms[0][1:3], ["build-slower", "buck2 build"])

        self.reset()
        self.build_samples(10, 100, "old", kind="action_cache")
        self.build_samples(10, 150, "new", kind="action_cache")
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0))

        self.reset()
        self.build_samples(10, 100, "old")
        self.build_samples(10, 150, "new", success=False)
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 0))

    def test_everything_slower_is_one_alarm(self):
        for index in range(8):
            self.runs("root//lib:t%d" % index, "a", (100, 10), (150 if index < 3 else 100, 10))
        self.build_samples(10, 100, "old")
        self.build_samples(10, 150, "new")
        code, out, _ = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, int(head[3])), (0, 1))
        self.assertEqual(alarms[0][1:4], ["all-slower", "all tests", str(TODAY)])
        self.assertEqual(alarms[0][6], "Everything became slower")
        self.assertEqual(alarms[0][7], "3 of 8 tests that can be judged became slower. One cause for all is likely.")

        self.reset()
        for index in range(12):
            self.runs("root//lib:t%d" % index, "a", (100, 10), (150 if index < 3 else 100, 10))
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 3))

        self.reset()
        for index in range(2):
            self.runs("root//lib:t%d" % index, "a", (100, 10), (150, 10))
        code, out, _ = self.run_slower()
        self.assertEqual((code, int(self.parse(out)[0][3])), (0, 2))

    def test_the_first_slow_day(self):
        for mid_s, want in ((150, YESTERDAY), (100, TODAY)):
            self.reset()
            self.runs("root//lib:one", "a", (100, 30), (150, 10), old_at=NOW - 7 * DAY)
            self.runs("root//lib:one", "a", (mid_s, 10), (0, 0), old_at=NOW - 30 * HOUR)
            code, out, _ = self.run_slower()
            head, alarms = self.parse(out)
            self.assertEqual((code, int(head[3]), int(alarms[0][3])), (0, 1, want), mid_s)

    def test_a_long_name_has_a_short_subject(self):
        long_name = "root//lib/" + "x" * 60 + ":one"
        self.runs(long_name, "a", (100, 10), (150, 10))
        code, out, _ = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, int(head[3])), (0, 1))
        self.assertEqual(alarms[0][2], "aed9b7af~" + "x" * 51 + ":one")
        self.assertEqual(len(alarms[0][2]), 64)
        self.assertTrue(alarms[0][7].endswith(" Whole name: " + long_name))

    def test_forty_lines_and_the_rest(self):
        for index in range(1, 201):
            new_s = 150 + index if index <= 41 else 100
            self.runs("root//lib:t%03d" % index, "a", (100, 10), (new_s, 10))
        code, out, _ = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, int(head[3])), (0, 41))
        self.assertEqual(alarms[0][2], "root//lib:t041")
        self.assertEqual(alarms[-1][2], "more tests")
        self.assertEqual(alarms[-1][7], "1 more became slower and stand in no line of their own.")

    def test_without_builds_there_is_no_look(self):
        self.fresh_build = False
        self.add_build("other", "query", NOW - 25 * HOUR, 1, "a", True)
        code, out, _ = self.run_slower()
        self.assertEqual((code, out), (3, ""))

        self.reset()
        code, out, _ = self.run_slower()
        self.assertEqual((code, out), (2, ""))

        self.reset()
        pathlib.Path(self.config).write_text("lake %s\nfree 1\nwrong 1\n" % self.lake_dir, encoding="utf-8")
        code, out, _ = self.run_slower()
        self.assertEqual((code, out), (2, ""))

        self.reset()
        code, out, _ = self.run_slower([self.config, "--at", "yesterday"])
        self.assertEqual((code, out), (1, ""))

    def test_looking_back(self):
        self.runs("root//lib:one", "a", (100, 10), (150, 10))
        code, first, _ = self.run_slower()
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code_back = slower.main([self.config, "--at", "2023-11-14T12:00:00Z"], NOW + 3 * DAY)
        self.assertEqual((code, code_back, err.getvalue()), (0, 0, ""))
        self.assertEqual(out.getvalue(), first)

    def test_future_actions_do_not_count(self):
        self.build_samples(10, 100, "old")
        for index in range(10):
            build_id = "new-%d" % index
            self.add_build(build_id, "build", NOW - HOUR - index * MINUTE, 150, "a", True)
            self.add_action("root//lib:app", "a", NOW + 10 * MINUTE + index * MINUTE, 1, "local", "c_compile", 0, build_id)
        code, out, err = self.run_slower()
        self.assertEqual((code, err), (0, ""))
        self.assertEqual(int(self.parse(out)[0][3]), 0)

    def test_null_fields_do_not_count(self):
        self.build_samples(5, 100, "old")
        self.build_samples(5, 150, "new")
        self.build_samples(5, None, "old-null")
        self.build_samples(5, None, "new-null")
        code, out, err = self.run_slower()
        self.assertEqual((code, err, int(self.parse(out)[0][3])), (0, "", 0))

        self.reset()
        self.build_samples(10, None, "old")
        self.build_samples(10, None, "new")
        code, out, err = self.run_slower()
        self.assertEqual((code, err, int(self.parse(out)[0][3])), (0, "", 0))

        self.reset()
        for index in range(10):
            self.add_build("old-%d" % index, None, NOW - 2 * DAY - index * MINUTE, 100, "a", True)
            self.add_action("root//lib:app", "a", NOW - 2 * DAY - index * MINUTE, 1, "local", "c_compile", 0, "old-%d" % index)
            self.add_build("new-%d" % index, None, NOW - HOUR - index * MINUTE, 150, "a", True)
            self.add_action("root//lib:app", "a", NOW - HOUR - index * MINUTE, 1, "local", "c_compile", 0, "new-%d" % index)
        code, out, err = self.run_slower()
        self.assertEqual((code, err, int(self.parse(out)[0][3])), (0, "", 0))

        self.reset()
        self.runs(None, "a", (100, 10), (150, 10))
        code, out, err = self.run_slower()
        self.assertEqual((code, err, int(self.parse(out)[0][3])), (0, "", 0))

    def test_submillisecond_end_of_day_stays_on_its_day(self):
        self.runs("root//lib:one", "a", (100, 30), (150, 10), old_at=NOW - 7 * DAY)
        for index in range(10):
            self.add_action("root//lib:one", "a", 0, 150, at_us=TODAY * 1000 - 1 - index)
        code, out, err = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, err, int(head[3]), int(alarms[0][3])), (0, "", 1, YESTERDAY))

    def test_long_and_non_ascii_names(self):
        long_command = "c" * 60
        for prefix, seconds, base in (("old", 100, NOW - 2 * DAY), ("new", 150, NOW - HOUR)):
            for index in range(10):
                build_id = "%s-%d" % (prefix, index)
                at_ms = base - index * MINUTE
                self.add_build(build_id, long_command, at_ms, seconds, "a", True)
                self.add_action("root//lib:app", "a", at_ms, 1, "local", "c_compile", 0, build_id)
        code, out, err = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, err, int(head[3])), (0, "", 1))
        self.assertEqual(alarms[0][2], "6b15af55~" + "c" * 55)
        self.assertTrue(alarms[0][7].endswith(" Whole name: buck2 " + long_command))
        check_alarmline(self, out)

        self.reset()
        utf8_name = "root//lib/" + "x" * 46 + "\u00e9" * 4 + ":one"
        self.runs(utf8_name, "a", (100, 10), (150, 10))
        code, out, err = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, err, int(head[3])), (0, "", 1))
        self.assertEqual(alarms[0][2], "root//lib/" + "x" * 46 + "????:one")
        self.assertNotIn(" Whole name:", alarms[0][7])
        check_alarmline(self, out)

        self.reset()
        self.runs("root//lib/caf\u00e9:one", "a", (100, 10), (150, 10))
        code, out, err = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, err, int(head[3])), (0, "", 1))
        self.assertEqual(alarms[0][2], "root//lib/caf?:one")
        self.assertNotIn(" Whole name:", alarms[0][7])
        check_alarmline(self, out)

        self.reset()
        huge_name = "root//lib/" + "x" * 400 + ":one"
        self.runs(huge_name, "a", (100, 10), (150, 10))
        code, out, err = self.run_slower()
        head, alarms = self.parse(out)
        self.assertEqual((code, err, int(head[3])), (0, "", 1))
        self.assertTrue(alarms[0][7].endswith(" Whole name: " + huge_name[:200]))
        check_alarmline(self, out)

    def test_the_form_is_that_of_alarmline(self):
        def check_case():
            code, out, err = self.run_slower()
            self.assertEqual((code, err), (0, ""))
            check_alarmline(self, out)

        self.runs("root//lib:one", "a", (100, 10), (150, 10))
        check_case()

        self.reset()
        self.runs("root//lib:one", "a", (100, 10), (200, 10))
        self.runs("root//lib:one", "b", (100, 10), (200, 10))
        check_case()

        self.reset()
        self.build_samples(10, 100, "old")
        self.build_samples(10, 150, "new")
        check_case()

        self.reset()
        for index in range(8):
            self.runs("root//lib:t%d" % index, "a", (100, 10), (150 if index < 3 else 100, 10))
        check_case()

        self.reset()
        self.runs("root//lib/" + "x" * 60 + ":one", "a", (100, 10), (150, 10))
        check_case()

        self.reset()
        for index in range(1, 45):
            self.runs("root//lib:t%03d" % index, "a", (100, 10), (150 + index, 10))
        check_case()


if __name__ == "__main__":
    unittest.main()
