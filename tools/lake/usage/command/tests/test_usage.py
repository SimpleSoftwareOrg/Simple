import contextlib
import importlib.util
import io
import json
import os
import pathlib
import stat
import subprocess
import sys
import tempfile
import time
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "usage.py"
START = 1700000000000
MINUTE = 60000
HOUR = 60 * MINUTE
DAY = 24 * HOUR
MARKER = "secretmarker"
WAITING = """#!/bin/sh
cat > /dev/null
: > "%s/started"
while [ ! -e "%s/go" ]; do sleep 0.05; done
"""


def load():
    specification = importlib.util.spec_from_file_location("usage", SCRIPT)
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    return module


usage = load()


def setUpModule():
    os.environ["TZ"] = "UTC"
    time.tzset()
    if not os.path.isfile(os.path.join(os.environ.get("USAGE_PROGRAMS", ""), "usage-windows")):
        raise RuntimeError("set USAGE_PROGRAMS to the folder of the built program usage-windows")


def sample(after, **shares):
    return {"t": START + after, "org": MARKER + "-org", "note": MARKER, "u": shares}


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.state = self.home / "state"
        self.config = self.home / "usage.conf"
        self.programs = os.environ["USAGE_PROGRAMS"]

    def history(self, name, samples):
        text = json.dumps({"version": 2, "title": MARKER, "samples": samples})
        (self.home / name).write_text(text, encoding="utf-8")

    def configure(self, *lines):
        self.config.write_text("".join(line.replace("HOME", str(self.home)) + "\n" for line in lines), encoding="utf-8")

    def run_at(self, after):
        """The exit code of a run at START + after; what it printed is kept in out and err."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                code = usage.run([str(self.config), str(self.state), self.programs], START + after)
            except usage.Stop as stop:
                usage.say(str(stop))
                code = stop.code
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def lines(self, name):
        return (self.state / name).read_text(encoding="ascii").splitlines()

    def row(self, account, window):
        found = [line.split("\t") for line in self.lines("windows.tsv") if line.startswith(account + "\t" + window + "\t")]
        self.assertEqual(len(found), 1)
        return found[0][2:]


class Tables(Home):
    def test_a_drop_a_flat_top_and_two_names_give_the_expected_lines(self):
        self.history("one.json", [sample(0, sd=65, fh=10), sample(HOUR, sd=7, fh=20), sample(2 * HOUR, sd=10, fh=30)])
        self.history("two.json", [sample(0, sd=100), sample(HOUR, sd=100), sample(2 * HOUR, sd=100, extra=1.5)])
        self.configure("# invented", "", "history amber HOME/one.json", "history birch HOME/two.json",
                       "reset amber seven_day 2023-11-21T22:13:20Z")
        self.assertEqual(self.run_at(2 * HOUR), usage.DONE)
        two = START + 2 * HOUR
        self.assertEqual(self.lines("windows.tsv"), [
            "amber\tfive_hour\t300000\t\t\t100000\t%d\t%d\tunknown-reset\t%d" % (two + 24000000, two + 26526315, two),
            "amber\tseven_day\t100000\t%d\t0\t30000\t%d\t%d\tempties\t%d" % (START + 7 * DAY, two + 81000000,
                                                                             two + 162000000, two),
            "birch\textra\t15000\t\t\t\t\t\tno-rate\t%d" % two,
            "birch\tseven_day\t1000000\t\t\t\t\t\tempty\t%d" % two])
        self.assertEqual(self.lines("limits.tsv")[0], "amber\t\tfive_hour\t%d\t100000\t\t0\thistory" % START)
        self.assertEqual(len(self.lines("limits.tsv")), 10)
        self.assertRegex(self.out, r"amber +seven_day +10% +2023-11-21 22:13 +3 +2023-11-15 22:43 to 2023-11-16 21:13 +empties")

    def test_an_old_sample_survives_a_shorter_history(self):
        self.history("one.json", [sample(0, sd=10), sample(HOUR, sd=20)])
        self.configure("history amber HOME/one.json")
        self.assertEqual(self.run_at(HOUR), usage.DONE)
        self.history("one.json", [sample(2 * HOUR, sd=30)])
        self.assertEqual(self.run_at(2 * HOUR), usage.DONE)
        self.assertEqual([line.split("\t")[4] for line in self.lines("limits.tsv")], ["100000", "200000", "300000"])
        self.assertEqual(self.row("amber", "seven_day")[3], "100000")

    def test_the_second_run_changes_nothing_in_limits(self):
        self.history("one.json", [sample(0, sd=10, fh=1), sample(HOUR, sd=20, fh=2)])
        self.configure("history amber HOME/one.json", "reset amber seven_day 2026-01-02T03:04:05Z")
        self.assertEqual(self.run_at(HOUR), usage.DONE)
        before = (self.state / "limits.tsv").read_bytes(), os.stat(self.state / "limits.tsv")
        self.assertEqual(self.run_at(HOUR + MINUTE), usage.DONE)
        after = (self.state / "limits.tsv").read_bytes(), os.stat(self.state / "limits.tsv")
        self.assertEqual(before[0], after[0])
        self.assertEqual((before[1].st_ino, before[1].st_mtime_ns), (after[1].st_ino, after[1].st_mtime_ns))

    def test_a_missing_source_does_not_stop_the_others(self):
        self.history("two.json", [sample(0, sd=20)])
        (self.home / "broken.json").write_text('{"samples": [', encoding="ascii")
        (self.home / "other.json").write_text('[1, 2]', encoding="ascii")
        self.configure("history amber HOME/missing.json", "history amber HOME/broken.json",
                       "history amber HOME/other.json", "history birch HOME/two.json")
        self.assertEqual(self.run_at(0), usage.SOURCE)
        self.assertEqual(self.row("birch", "seven_day")[0], "200000")
        self.assertIn("history 1 (amber) cannot be read", self.err)
        self.assertIn("history 3 (amber) cannot be read", self.err)
        self.assertFalse((self.home / "missing.json").exists())

    def test_a_marker_in_another_field_appears_in_no_output(self):
        odd = {"t": START, "org": MARKER + "-org", "u": {"sd": MARKER, MARKER + "\n": 5}}
        self.history("one.json", [sample(0, sd=10), odd, MARKER, sample(HOUR, sd=20)])
        self.configure("history amber HOME/one.json")
        self.assertEqual(self.run_at(HOUR), usage.DONE)
        self.assertIn("history 1 (amber): 3 odd values left out", self.err)
        written = "".join(path.read_text(encoding="ascii") for path in self.state.iterdir())
        self.assertEqual(sorted(path.name for path in self.state.iterdir()), ["limits.tsv", "lock", "windows.tsv"])
        self.assertNotIn(MARKER, written + self.out + self.err)
        self.assertEqual(len(self.lines("limits.tsv")), 2)

    def test_values_that_are_no_share_are_left_out(self):
        odd = [sample(1, sd=True), sample(2, sd=-1), sample(3, sd=float("nan")), sample(4, sd=10**400), sample(5, sd=None),
               {"t": 1.5, "u": {"sd": 1}}, {"t": -1, "u": {"sd": 1}}, {"t": 2**63, "u": {"sd": 1}}, {"t": 1, "u": [1]}]
        self.history("one.json", odd + [sample(6, sd=0), sample(7, sd=120)])
        self.configure("history amber HOME/one.json")
        self.assertEqual(self.run_at(HOUR), usage.DONE)
        self.assertIn("9 odd values left out", self.err)
        self.assertEqual([line.split("\t")[4] for line in self.lines("limits.tsv")], ["0", "1200000"])

    def test_a_history_of_two_owners_is_not_mixed(self):
        other = dict(sample(HOUR, sd=5), org="another")
        self.history("one.json", [sample(0, sd=50), other])
        self.configure("history amber HOME/one.json")
        self.assertEqual(self.run_at(HOUR), usage.SOURCE)
        self.assertIn("more than one account", self.err)
        self.assertEqual(self.lines("limits.tsv") if (self.state / "limits.tsv").exists() else [], [])


class Anchors(Home):
    def test_a_configured_reset_is_inferred_and_not_stored(self):
        self.history("one.json", [sample(20 * DAY, sd=10)])
        self.configure("history amber HOME/one.json", "reset amber sd 2023-11-14T22:13:20Z")
        self.assertEqual(self.run_at(20 * DAY), usage.DONE)
        self.assertEqual(self.row("amber", "seven_day")[1:3], [str(START + 21 * DAY), "1"])
        self.assertIn("2023-12-05 22:13 inferred", self.out)
        self.assertEqual(len(self.lines("limits.tsv")), 1)
        self.configure("history amber HOME/one.json", "reset amber seven_day 2023-11-15T22:13:20Z")
        self.assertEqual(self.run_at(20 * DAY), usage.DONE)
        self.assertEqual(self.row("amber", "seven_day")[1:3], [str(START + 22 * DAY), "1"])

    def test_a_wrong_line_stops_with_its_number(self):
        for line in ("histories amber x", "history amber", "history " + "a" * 33 + " x", "reset amber seven_day",
                     "reset amber seven_day tomorrow", "reset amber seven_day 1969-01-01T00:00:00Z",
                     "reset amber seven_day 2026-01-02T03:04:05"):
            self.configure("# first", line)
            self.assertEqual(self.run_at(0), usage.CONFIG, line)
            self.assertIn("configuration line 2: ", self.err)
            self.assertFalse(self.state.exists())

    def test_a_file_name_with_a_space_works(self):
        self.history("one two.json", [sample(0, sd=10)])
        self.configure("history amber HOME/one two.json")
        self.assertEqual(self.run_at(0), usage.DONE)


class State(Home):
    def setUp(self):
        super().setUp()
        self.history("one.json", [sample(0, sd=10)])
        self.configure("history amber HOME/one.json")

    def test_the_state_folder_is_private(self):
        self.assertEqual(self.run_at(0), usage.DONE)
        self.assertEqual(stat.S_IMODE(os.stat(self.state).st_mode), 0o700)
        self.assertEqual({stat.S_IMODE(os.stat(path).st_mode) for path in self.state.iterdir()}, {0o600})
        os.chmod(self.state, 0o755)
        self.assertEqual(self.run_at(0), usage.STATE)
        self.assertIn("mode 0700", self.err)

    def test_damaged_limits_stay_as_they_are(self):
        good = "amber\t\tseven_day\t5\t10\t\t0\thistory\n"
        self.state.mkdir(mode=0o700)
        for text in (good + "amber\t\tseven_day\t05\t10\t\t0\thistory\n", good + "x\n", good[:-1], good + "\n",
                     good.replace("\t10\t", "\t4294967296\t"), good.replace("\t0\t", "\t2\t")):
            (self.state / "limits.tsv").write_text(text, encoding="ascii")
            self.assertEqual(self.run_at(0), usage.STATE, text)
            self.assertEqual((self.state / "limits.tsv").read_text(encoding="ascii"), text)
        (self.state / "limits.tsv").write_text(good, encoding="ascii")
        self.assertEqual(self.run_at(0), usage.DONE)
        self.assertEqual(len(self.lines("limits.tsv")), 2)

    def test_a_failing_program_keeps_the_last_windows(self):
        self.assertEqual(self.run_at(0), usage.DONE)
        before = self.lines("windows.tsv")
        self.programs = str(self.home / "none")
        self.assertEqual(self.run_at(HOUR), usage.OUTPUT)
        program = self.home / "usage-windows"
        program.write_text("#!/bin/sh\necho half\nexit 2\n", encoding="ascii")
        program.chmod(0o700)
        self.programs = str(self.home)
        self.assertEqual(self.run_at(HOUR), usage.OUTPUT)
        self.assertIn("ended with code 2", self.err)
        self.assertEqual(self.lines("windows.tsv"), before)

    def start(self):
        command = [sys.executable, "-I", "-B", str(SCRIPT), str(self.config), str(self.state), str(self.home)]
        return subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

    def test_a_second_start_during_a_run_changes_nothing(self):
        program = self.home / "usage-windows"
        program.write_text(WAITING % (self.home, self.home), encoding="ascii")
        program.chmod(0o700)
        first = self.start()
        self.addCleanup(first.communicate)
        self.addCleanup((self.home / "go").touch)
        deadline = time.monotonic() + 30
        while not (self.home / "started").exists() and time.monotonic() < deadline:
            time.sleep(0.02)
        before = {path.name: (path.read_bytes(), path.stat().st_mtime_ns) for path in self.state.iterdir()}
        self.history("one.json", [sample(0, sd=10), sample(HOUR, sd=20)])
        second = self.start()
        err = second.communicate(timeout=30)[1]
        self.assertEqual((second.returncode, err), (usage.BUSY, "usage: another run is at work; nothing is changed\n"))
        self.assertEqual({path.name: (path.read_bytes(), path.stat().st_mtime_ns) for path in self.state.iterdir()}, before)
        (self.home / "go").touch()
        self.assertEqual(first.wait(timeout=30), usage.DONE)


class Command(unittest.TestCase):
    def test_wrong_arguments_say_how_to_call_it(self):
        done = subprocess.run([sys.executable, "-I", "-B", str(SCRIPT)], capture_output=True, text=True, check=False)
        self.assertEqual((done.returncode, done.stdout), (usage.USAGE, ""))
        self.assertIn("CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY", done.stderr)


if __name__ == "__main__":
    unittest.main()
