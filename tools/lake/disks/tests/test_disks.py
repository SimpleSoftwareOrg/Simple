"""python3 -B tools/lake/disks/tests/test_disks.py -v: an invented lake, disk watch and reports. DuckDB comes through uv, offline."""

import contextlib
import copy
import io
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    os.execvp(os.environ.get("LAKE_UV") or "uv", [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                                                  "python", "-I", "-B", str(HERE / "test_disks.py")] + sys.argv[1:])

import disks

README = HERE.parent / "README.md"
NOW = 1768910400
LOOKED = NOW - 7200
DAY = 86400
MARKER = "secretmarker"
FOLDERS = ("folder caches 0 build-out", "folder caches 1 store", "folder photos 0 photo%20album", "folder logs 1 logs",
           "limit caches 5", "limit logs 1", "limit other 1")
ROOTS = ["dk1 F 0 0 53687091200 107374182400 10737418240 /srv/%s ." % MARKER, "dk1 F 1 0 53687091200 107374182400 0 /srv/r1 ."]
SEEN = ["dk1 N 0 0000000000000001 0 0 build-out .", "dk1 N 0 0000000000000002 0 0 photo%20album .", "dk1 N 1 0000000000000003 0 0 store .",
        "dk1 N 1 0000000000000004 0 0 logs .", "dk1 N 1 0000000000000005 0 0 " + MARKER + " ."]
SIZES = ["dk1 S 0 0 0000000000000001 3000000000 0 1200 1768860000000000 12 0 0 build-out .",
         "dk1 S 0 0 0000000000000002 700000000 0 300 1768860000000000 12 0 0 photo%20album .",
         "dk1 S 1 0 0000000000000003 2000000001 0 800 1768860000000000 12 0 0 store .",
         "dk1 S 1 1 0000000000000004 400000000 0 50 1768860000000000 12 0 0 logs .",
         "dk1 S 1 0 0000000000000005 250000000 0 20 1768860000000000 12 0 0 " + MARKER + " ."]
NVME = {"json_format_version": [1, 0], "smartctl": {"version": [7, 5], "exit_status": 0}, "local_time": {"time_t": LOOKED},
        "device": {"name": "/dev/" + MARKER}, "model_name": MARKER, "serial_number": MARKER, "smart_status": {"passed": True},
        "nvme_smart_health_information_log": {
            "critical_warning": 0, "temperature": 41, "available_spare": 100, "available_spare_threshold": 10, "percentage_used": 3,
            "data_units_written": 1000000, "power_on_hours": 4100, "media_errors": 0}}
SATA = {"json_format_version": [1, 0], "smartctl": {"version": [7, 5], "exit_status": 0}, "local_time": {"time_t": LOOKED},
        "serial_number": MARKER, "wwn": {"id": 7}, "smart_status": {"passed": True}, "logical_block_size": 512,
        "endurance_used": {"current_percent": 12}, "power_on_time": {"hours": 20500}, "temperature": {"current": 33},
        "ata_device_statistics": {"pages": [
            {"number": 1, "table": [{"offset": 16, "value": 20500, "flags": {"valid": True}}, {"offset": 24, "value": 3000000000, "flags": {"valid": True}}]},
            {"number": 4, "table": [{"offset": 8, "value": 5, "flags": {"valid": False}}]}]}}
CLOSED = {"json_format_version": [1, 0], "smartctl": {"exit_status": 2, "messages": [{"string": "cannot open " + MARKER, "severity": "error"}]},
          "local_time": {"time_t": LOOKED}}
GOOD_NVME = ("nvme0", 3, 512000000000, 0, 4100, 41, 100, 10, True)
BAD_NVME = ("nvme1", 104, 512000000000, 7, 4100, 41, 9, 10, False)
GOOD_SATA = ("sata0", 12, 1536000000000, None, 20500, 33, None, None, True)


def failing():
    report = copy.deepcopy(NVME)
    report["smartctl"]["exit_status"] = 8
    report["smart_status"]["passed"] = False
    report["nvme_smart_health_information_log"].update(percentage_used=104, media_errors=7, available_spare=9)
    return report


def looked_at(report, at_s):
    report = copy.deepcopy(report)
    report["local_time"]["time_t"] = at_s
    return report


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        (self.home / "reports").mkdir(parents=True)
        self.lake, self.wear = self.home / "lake", self.home / "wear"
        (self.home / "lake.conf").write_text("lake %s\nfree 1\nmachine barn\n" % self.lake, encoding="utf-8")

    def configure(self, *lines):
        (self.home / "disks.conf").write_text("\n".join(("# invented", "lake %s/lake.conf" % self.home) + lines) + "\n", encoding="utf-8")

    def for_disks(self, *labels):
        self.configure("reports %s/reports" % self.home, "wear %s" % self.wear, *["disk " + label for label in labels])

    def report(self, name, value):
        (self.home / "reports" / name).write_text(value if isinstance(value, str) else json.dumps(value), encoding="utf-8")

    def watch(self, *lines, done=1, count=None, changed=NOW - 3600, folders=FOLDERS):
        """An END line stands at the end, with the right number of folder lines unless `count` says another one."""
        count = sum(line[4] in "SNG" for line in lines) if count is None else count
        path = self.home / "watch"
        path.write_text("\n".join(lines + ("dk1 E 1 %d %d ." % (count, done),)) + "\n", encoding="utf-8")
        os.utime(path, (changed, changed))
        self.configure("watch %s" % path, *folders)

    def run_it(self, now=NOW):
        """(exit code, lines of standard output)."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = disks.main([str(self.home / "disks.conf"), "import"], now)
        self.err = err.getvalue()
        return code, out.getvalue().splitlines()

    def rows(self, table, columns="* EXCLUDE (machine, run, ticket, time)"):
        return duckdb.sql("SELECT %s FROM read_parquet('%s/%s/*/*.parquet') ORDER BY ALL" % (columns, self.lake, table)).fetchall()

    def files(self):
        return {str(path.relative_to(self.lake)): (path.stat().st_ino, path.stat().st_mtime_ns) for path in self.lake.rglob("*.parquet")}


class Folders(Home):
    def test_each_label_has_its_sum_and_its_limit(self):
        self.watch(*ROOTS, *SEEN, *SIZES)
        code, lines = self.run_it()
        self.assertEqual((code, lines), (0, [
            "folder\tcaches\t5000000001\t5000000000\tover", "folder\tlogs\t400000000\t1000000000\tnot-known",
            "folder\tother\t250000000\t1000000000\tbelow", "folder\tphotos\t700000000\t\tno-limit", "folders: 4 rows, 1 files written"]))
        self.assertEqual(self.rows("folders"), [
            ("caches", 5000000001, 2000, 5000000000, True), ("logs", 400000000, 50, 1000000000, False),
            ("other", 250000000, 20, 1000000000, True), ("photos", 700000000, 300, None, True)])
        self.assertEqual(self.rows("folders", "DISTINCT machine, run, ticket, epoch_ms(time)"), [("barn", None, None, (NOW - 3600) * 1000)])

    def test_exactly_the_limit_is_not_over(self):
        self.watch(*ROOTS, *SEEN, *SIZES[:2], SIZES[2].replace("2000000001", "2000000000"), *SIZES[3:])
        self.assertEqual(self.run_it()[1][0], "folder\tcaches\t5000000000\t5000000000\tbelow")

    def test_a_folder_that_was_not_measured_is_not_empty(self):
        self.watch(*ROOTS, *SEEN, SIZES[0], SIZES[1], SIZES[4])
        self.assertEqual(self.run_it(), (4, [
            "folder\tcaches\t3000000000\t5000000000\tnot-known", "folder\tother\t250000000\t1000000000\tbelow",
            "folder\tphotos\t700000000\t\tno-limit", "folder\tlogs\t\t1000000000\tnot-measured", "folders: 3 rows, 1 files written"]))

    def test_one_folder_of_a_label_that_was_not_measured_is_said(self):
        self.watch(*ROOTS, *SEEN, *SIZES[:2], *SIZES[3:])
        self.assertEqual(self.run_it(), (4, [
            "folder\tcaches\t3000000000\t5000000000\tnot-known", "folder\tlogs\t400000000\t1000000000\tnot-known",
            "folder\tother\t250000000\t1000000000\tbelow", "folder\tphotos\t700000000\t\tno-limit", "folders: 4 rows, 1 files written"]))
        self.assertEqual(self.err, "disks: not all folders of caches were measured\n")
        self.watch(*ROOTS, *SEEN, SIZES[0].replace("3000000000", "5000000001"), SIZES[1], *SIZES[3:])
        code, lines = self.run_it()
        self.assertEqual((code, lines[0]), (4, "folder\tcaches\t5000000001\t5000000000\tover"))
        self.assertEqual(self.err, "disks: not all folders of caches were measured\n")

    def test_a_limit_for_other_that_cannot_be_checked_is_said(self):
        self.watch(*ROOTS, *SEEN, *SIZES[:4])
        self.assertEqual(self.run_it(), (4, [
            "folder\tcaches\t5000000001\t5000000000\tover", "folder\tlogs\t400000000\t1000000000\tnot-known",
            "folder\tphotos\t700000000\t\tno-limit", "folder\tother\t\t1000000000\tnot-measured", "folders: 3 rows, 1 files written"]))
        self.assertEqual(self.err, "disks: not all folders of other were measured\n")
        self.watch(*ROOTS, *SEEN, *SIZES[:4], folders=FOLDERS[:-1])
        code, lines = self.run_it()
        self.assertEqual((code, len(lines), self.err), (0, 4, ""))

    def test_a_folder_that_is_gone_is_said_and_one_nobody_could_look_for_too(self):
        self.watch(*ROOTS, *SEEN[:3], *SIZES[:3])
        code, lines = self.run_it()
        self.assertEqual((code, lines[2:4]), (0, ["folder\tlogs\t\t1000000000\tnot-there", "folder\tother\t\t1000000000\tnot-there"]))
        self.watch(*ROOTS, *SEEN[:3], *SIZES[:3], done=0)
        self.assertEqual((self.run_it()[0], self.run_it()[1][2]), (4, "folder\tlogs\t\t1000000000\tnot-measured"))
        self.watch(ROOTS[0], "dk1 F 1 2 0 0 0 /srv/r1 .", *SEEN[:2], *SIZES[:2])
        code, lines = self.run_it()
        self.assertEqual((code, lines[0], lines[2]), (4, "folder\tcaches\t3000000000\t5000000000\tnot-known", "folder\tlogs\t\t1000000000\tnot-measured"))

    def test_a_label_with_all_folders_measured_is_whole_though_the_run_was_not_done(self):
        unreadable = (ROOTS[0], "dk1 F 1 2 0 0 0 /srv/r1 .")
        for roots, done, changed in ((ROOTS, 0, NOW - 3600), (unreadable, 1, NOW - 1800)):
            self.watch(*roots, *SEEN, *SIZES, done=done, changed=changed)
            self.assertEqual(self.run_it()[0], 4)
            self.assertEqual(self.err, "disks: not all folders of other were measured\n")
        self.assertEqual(self.rows("folders", "epoch_ms(time) // 1000, folder, whole"), [
            (at_s, label, whole) for at_s in (NOW - 3600, NOW - 1800)
            for label, whole in (("caches", True), ("logs", False), ("other", False), ("photos", True))])

    def test_the_query_of_the_readme_means_one_day_in_each_time_zone(self):
        now = int(time.time())
        for minutes, size in ((3 * 60, "3000000000"), (22 * 60 + 30, "4000000000"), (25 * 60, "5000000000")):
            self.watch(*ROOTS, *SEEN, SIZES[0].replace("3000000000", size), *SIZES[1:], changed=now - minutes * 60)
            self.run_it(now)
        query, = re.findall(r"```sql\n(.*?)```", README.read_text(encoding="utf-8"), re.S)
        (self.home / "over.sql").write_text(query.replace("LAKE", str(self.lake)), encoding="utf-8")
        call = [sys.executable, "-I", "-B", disks.lake.__file__, str(self.home / "lake.conf"), "ask", str(self.home / "over.sql")]
        for zone in ("UTC", "Asia/Tokyo", "America/New_York"):
            answer = subprocess.run(call, env=os.environ | {"TZ": zone}, capture_output=True, text=True, timeout=60, check=False)
            self.assertEqual((answer.returncode, answer.stdout.splitlines()), (0, [
                "folder\tbytes\tlimit_bytes", "caches\t6000000001\t5000000000", "caches\t5000000001\t5000000000"]), zone + answer.stderr)

    def test_a_file_that_is_not_whole_is_not_used(self):
        self.watch(*ROOTS, *SEEN, *SIZES)
        whole = (self.home / "watch").read_text(encoding="utf-8")
        cases = ("", whole[:-1], whole.rpartition("dk1 E")[0], whole + whole, whole.replace(SIZES[1] + "\n", ""),
                 whole.replace("dk1 S 1 1", "dk1 S 1 4"), whole.replace(" 1200 ", " 01200 "), whole.replace("4 0 0 logs", "4 0 0 lo%2fgs"))
        for text in cases:
            (self.home / "watch").write_text(text, encoding="utf-8")
            os.utime(self.home / "watch", (NOW, NOW))
            self.assertEqual(self.run_it(), (4, []), text[-60:])
        self.assertEqual(self.files(), {})

    def test_an_old_file_of_the_watch_is_said(self):
        for changed, code in ((NOW - 129600, 0), (NOW - 129601, 4), (NOW + 2, 4)):
            self.watch(*ROOTS, *SEEN, *SIZES, changed=changed)
            self.assertEqual(self.run_it()[0], code, changed)


class Disks(Home):
    def test_reports_of_three_disks(self):
        self.for_disks("nvme0", "nvme1", "sata0")
        self.report("nvme0.json", NVME)
        self.report("nvme1.json", failing())
        self.report("sata0.json", SATA)
        self.assertEqual(self.run_it(), (0, ["disk\t%s\t2026-01-20T10:00:00Z\tfresh" % name for name in ("nvme0", "nvme1", "sata0")] +
                                         ["disks: 3 rows, 1 files written"]))
        self.assertEqual(self.rows("disks"), [GOOD_NVME, BAD_NVME, GOOD_SATA])
        self.assertEqual(self.wear.read_text(encoding="ascii"), "disk nvme0 1768903200 3 100 10 0\ndisk nvme1 1768903200 104 9 10 7\n"
                                                                "disk sata0 1768903200 12 - - -\n")

    def test_a_field_that_a_disk_does_not_give_is_empty(self):
        self.for_disks("nvme0")
        report = copy.deepcopy(NVME)
        report["nvme_smart_health_information_log"] = {"percentage_used": 0, "media_errors": True, "power_on_hours": -1, "data_units_written": 2**62}
        del report["smart_status"]
        self.report("nvme0.json", report)
        self.assertEqual(self.run_it()[0], 0)
        self.assertEqual(self.rows("disks"), [("nvme0", 0) + (None,) * 7])
        self.assertEqual(self.wear.read_text(encoding="ascii"), "disk nvme0 1768903200 0 - - -\n")

    def test_the_general_fields_win_and_0_is_a_value(self):
        self.for_disks("nvme0")
        report = NVME | {"endurance_used": {"current_percent": 0}, "spare_available": {"current_percent": 0, "threshold_percent": 0}}
        self.report("nvme0.json", report)
        self.run_it()
        self.assertEqual(self.wear.read_text(encoding="ascii"), "disk nvme0 1768903200 0 0 0 0\n")

    def test_a_report_that_is_two_days_old_is_not_today(self):
        self.for_disks("nvme0")
        self.report("nvme0.20260120.json", looked_at(NVME, NOW - 2 * DAY))
        self.assertEqual(self.run_it(), (4, ["disk\tnvme0\t2026-01-18T12:00:00Z\told", "disks: 1 rows, 1 files written"]))
        self.assertEqual(list(self.files()), ["disks/2026-01/disks-20260118.parquet"])
        self.assertEqual(self.wear.read_text(encoding="ascii"), "disk nvme0 1768737600 3 100 10 0\n")

    def test_a_disk_without_a_good_report_is_said(self):
        self.for_disks("nvme0")
        self.assertEqual(self.run_it(), (4, ["disk\tnvme0\t\tnone"]))
        self.assertEqual(self.wear.read_text(encoding="ascii"), "")
        empty = {key: NVME[key] for key in ("json_format_version", "smartctl", "local_time", "smart_status")}
        for value in (CLOSED, empty, "", "[]", "{", NVME | {"json_format_version": [2, 0]}, NVME | {"local_time": {}}, looked_at(NVME, NOW + 1)):
            self.report("nvme0.json", value)
            self.assertEqual(self.run_it(), (4, ["disk\tnvme0\t\tnone"]), str(value)[:60])
            self.assertNotIn(MARKER, self.err)

    def test_the_words_of_a_day_and_of_two_weeks(self):
        self.for_disks("nvme0")
        for at_s, used in ((LOOKED - 14 * DAY, 1), (LOOKED - 13 * DAY, 2), (LOOKED - DAY, 3), (LOOKED - 60, 4), (LOOKED, 5)):
            report = looked_at(NVME, at_s)
            report["nvme_smart_health_information_log"]["percentage_used"] = used
            self.report("nvme0.json", report)
            self.run_it()
        self.assertEqual(self.rows("disks", "used_percent"), [(1,), (2,), (3,), (4,), (5,)])
        self.assertEqual(self.wear.read_text(encoding="ascii"), "disk nvme0 1767780000 2 100 10 0\ndisk nvme0 1768816800 3 100 10 0\n"
                                                                "disk nvme0 1768903200 5 100 10 0\n")

    def test_a_second_run_writes_no_file(self):
        self.for_disks("nvme0", "sata0")
        self.report("nvme0.json", NVME)
        self.report("sata0.json", SATA)
        self.run_it()
        before, wear = self.files(), self.wear.stat().st_ino
        self.assertEqual(self.run_it()[1][-1], "disks: 2 rows, 0 files written")
        self.assertEqual((self.files(), self.wear.stat().st_ino), (before, wear))

    def test_no_serial_number_and_no_path_is_stored_or_said(self):
        self.watch(*ROOTS, *SEEN, *SIZES)
        text = (self.home / "disks.conf").read_text(encoding="utf-8")
        (self.home / "disks.conf").write_text(text + "reports %s/reports\nwear %s\ndisk nvme0\ndisk sata0\n" % (self.home, self.wear), encoding="utf-8")
        self.report("nvme0.json", NVME)
        self.report("sata0.json", SATA)
        self.report(MARKER + ".json", NVME)
        code, lines = self.run_it()
        self.assertEqual((code, self.err), (4, "disks: 1 reports belong to no `disk` line\n"))
        stored = str(self.rows("folders", "*")) + str(self.rows("disks", "*")) + self.wear.read_text(encoding="ascii") + "\n".join(lines)
        self.assertIn("nvme0", stored)
        self.assertNotIn(MARKER, stored)
        self.assertEqual(list((self.lake / "work").iterdir()), [])


class Program(Home):
    def test_wrong_configurations(self):
        reports, watch = "reports %s/reports" % self.home, "watch %s/watch" % self.home
        for lines in ((), (reports,), ("disk nvme0",), (watch, "wear /a"), (watch, "limit caches 5"), (watch, "folder other 0 a"),
                      (watch, "folder a 0 -"), (watch, "folder a 8 b"), (watch, "folder a 0 b c"), (watch, "folder a 0 b", "folder c 0 b"),
                      (watch, "folder a 0 b", "limit a 0"), (watch, "folder a 0 b", "limit a 1", "limit a 2"), (reports, "disk NVME"),
                      (reports, "disk a", "disk a"), (reports, "disk a", "x 1"), (reports, reports, "disk a")):
            self.configure(*lines)
            self.assertEqual(self.run_it(), (2, []), lines)
        self.assertFalse(self.lake.exists())

    def test_a_wrong_call_and_a_program_that_does_not_start(self):
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(disks.main(["x"], NOW), 1)
            self.assertEqual(disks.main(["x", "export"], NOW), 1)
        self.for_disks("nvme0")
        with unittest.mock.patch.object(disks.lake, "has_duckdb", lambda: False), unittest.mock.patch.dict(os.environ, {"LAKE_UV": "/no/such/uv"}):
            self.assertEqual(self.run_it(), (6, []))


if __name__ == "__main__":
    unittest.main()
