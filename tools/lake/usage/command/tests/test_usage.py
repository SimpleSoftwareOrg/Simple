import contextlib
import importlib.util
import io
import json
import os
import pathlib
import re
import sqlite3
import stat
import subprocess
import sys
import tempfile
import time
import unittest
import unittest.mock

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
    for name in ("usage-windows", "usage-collect", "usage-report", "usage-gaps"):
        if not os.path.isfile(os.path.join(os.environ.get("USAGE_PROGRAMS", ""), name)):
            raise RuntimeError("set USAGE_PROGRAMS to the folder of the built programs; %s is not there" % name)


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

    def run_at(self, after, parquet=False):
        """The exit code of a run at START + after; what it printed is kept in out and err."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                code = usage.run([str(self.config), str(self.state), self.programs], START + after, parquet)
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


def moment(after):
    return time.strftime("%Y-%m-%dT%H:%M:%S.000Z", time.gmtime((START + after) // 1000))


def answer(number, after, session, output=100, **more):
    usage_block = {"input_tokens": 10, "cache_read_input_tokens": 2000, "cache_creation_input_tokens": 300,
                   "cache_creation": {"ephemeral_5m_input_tokens": 200, "ephemeral_1h_input_tokens": 100},
                   "output_tokens": output, "output_tokens_details": {"thinking_tokens": 40}, "service_tier": "standard"}
    message = {"id": "msg_%d" % number, "model": more.pop("model", "model-a"), "usage": usage_block,
               "content": [{"type": "text", "text": MARKER}]}
    return dict({"type": "assistant", "timestamp": moment(after), "sessionId": session, "cwd": "/" + MARKER,
                 "message": message}, **more)


def refusal(after, session, reset):
    return {"type": "assistant", "timestamp": moment(after), "sessionId": session, "error": MARKER,
            "message": {"id": "x", "model": "<synthetic>", "usage": {"input_tokens": 0}},
            "quotaLimits": {"status": "rejected", "rateLimitType": "seven_day", "resetsAt": (START + reset) // 1000}}


def duckdb_run(test, code, *arguments):
    """Runs Python code with the pinned DuckDB; the test is skipped without LAKE_UV."""
    if not os.environ.get("LAKE_UV"):
        test.skipTest("set LAKE_UV and UV_CACHE_DIR to run the tests with DuckDB")
    command = [os.environ["LAKE_UV"], "run", "--offline", "--no-project", "--with", usage.DUCKDB_PIN, "python", "-I", "-c"]
    done = subprocess.run(command + [code] + [str(argument) for argument in arguments], capture_output=True, text=True,
                          check=False)
    test.assertEqual(done.returncode, 0, done.stderr)
    return json.loads(done.stdout)


class Transcripts(Home):
    def setUp(self):
        super().setUp()
        self.transcripts = self.home / "my projects"
        self.apps = {name: self.home / ("app " + name) for name in ("one", "two")}
        for folder in [self.transcripts] + list(self.apps.values()):
            folder.mkdir()
        self.lines_of = ["claude HOME/my projects", "owners amber HOME/app one", "owners birch HOME/app two"]
        self.configure(*self.lines_of)
        prices = self.home / "prices.tsv"
        prices.write_text("model-a\t2023-01-01\t0\t4000000\t200000\t5000000\t8000000\t20000000\tinvented\n", encoding="ascii")
        patch = unittest.mock.patch.object(usage, "PRICES", str(prices))
        patch.start()
        self.addCleanup(patch.stop)

    def transcript(self, name, *lines):
        path = self.transcripts / name
        path.parent.mkdir(exist_ok=True)
        path.write_text("".join(json.dumps(line, separators=(",", ":")) + "\n" for line in lines), encoding="utf-8")
        return path

    def owner(self, app, name, session):
        text = json.dumps({"title": MARKER, "cwd": "/" + MARKER, "cliSessionId": session, "lastAssistantCliSessionId": session})
        (self.apps[app] / ("local_%s.json" % name)).write_text(text, encoding="utf-8")

    def tables(self):
        return {path.name: path.read_bytes() for path in self.state.iterdir() if path.suffix == ".tsv"}

    def token_row(self, dimension, key):
        found = [line.split("\t")[2:] for line in self.lines("tokens.tsv") if line.startswith(dimension + "\t" + key + "\t")]
        self.assertEqual(len(found), 1)
        return found[0]

    def two_sessions(self):
        self.transcript("a/s-1.jsonl", {"type": "user", "message": MARKER}, answer(1, 0, "s-1"), answer(1, 0, "s-1"),
                        answer(2, DAY, "s-1", 200))
        self.transcript("a/copy.jsonl", answer(1, 0, "s-1"))
        self.transcript("b b/s-2.jsonl", answer(3, DAY, "s-2", agentId="a-1", attributionAgent="reader"),
                        refusal(DAY, "s-2", 3 * DAY))
        self.owner("one", "x", "s-1")
        self.owner("two", "y", "s-2")


class Tokens(Transcripts):
    def test_a_second_run_gives_the_same_tables(self):
        self.two_sessions()
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        first = self.tables()
        self.assertEqual(sorted(first), ["answers.tsv", "gaps.tsv", "limits.tsv", "owners.tsv", "refusals.tsv", "tokens.tsv",
                                         "windows.tsv"])
        self.assertEqual(len(self.lines("answers.tsv")), 3)
        self.assertEqual(self.token_row("account", "amber"), ["2", "20", "4000", "400", "200", "220", "80", "10480", "0", "0"])
        self.assertEqual(self.token_row("account", "birch")[0], "1")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.tables(), first)
        self.assertEqual(self.err, "")

    def test_a_pin_beats_the_app(self):
        self.two_sessions()
        self.configure(*self.lines_of, "pin cedar s-1")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.lines("owners.tsv"), ["s-1\tcedar\tpin", "s-2\tbirch\tapp"])
        self.assertEqual(self.token_row("account", "cedar")[0], "2")
        self.configure(*self.lines_of)
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.lines("owners.tsv"), ["s-1\tamber\tapp", "s-2\tbirch\tapp"])

    def test_the_first_app_stays_and_an_old_owner_is_kept(self):
        self.two_sessions()
        self.owner("two", "z", "s-1")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertIn("1 sessions have more than one account in the apps; the first stays", self.err)
        self.assertEqual(self.lines("owners.tsv")[0], "s-1\tamber\tapp")
        (self.apps["one"] / "local_x.json").unlink()
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.lines("owners.tsv")[0], "s-1\tamber\tapp")
        self.assertIn("1 sessions have more than one account", self.err)

    def test_a_refusal_sets_the_reset_of_the_right_account_once(self):
        self.two_sessions()
        self.history("one.json", [sample(DAY, sd=50)])
        self.configure(*self.lines_of, "history amber HOME/one.json", "history birch HOME/one.json")
        for _ in range(2):
            self.assertEqual(self.run_at(DAY), usage.DONE)
            self.assertEqual(self.row("birch", "seven_day")[1:3], [str(START + 3 * DAY), "0"])
            self.assertEqual(self.row("amber", "seven_day")[1], "")
            self.assertEqual(len([line for line in self.lines("limits.tsv") if line.endswith("\ttranscript")]), 1)
            self.assertEqual(len(self.lines("refusals.tsv")), 1)

    def test_a_refusal_follows_the_pin_of_its_session(self):
        self.transcript("s-9.jsonl", refusal(0, "s-9", DAY))
        self.assertEqual(self.run_at(0), usage.DONE)
        self.assertIn("1 refused calls belong to no known account", self.err)
        self.assertFalse((self.state / "limits.tsv").exists())
        for account in ("cedar", "amber"):
            self.configure(*self.lines_of, "pin %s s-9" % account)
            self.assertEqual(self.run_at(0), usage.DONE)
            self.assertEqual([line.split("\t")[:2] for line in self.lines("limits.tsv")], [[account, "s-9"]])
            self.assertEqual(self.err, "")

    def test_torn_tables_of_a_stopped_collector_are_repaired(self):
        self.two_sessions()
        self.assertEqual(self.run_at(DAY), usage.DONE)
        first = self.tables()
        for name in ("answers.tsv", "refusals.tsv"):
            (self.state / name).write_bytes(first[name][:-9])
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        self.assertEqual(self.tables(), first)

    def test_damaged_marks_are_told_and_every_transcript_is_read_again(self):
        self.two_sessions()
        self.assertEqual(self.run_at(DAY), usage.DONE)
        first = self.tables()
        (self.state / "marks").write_bytes(b"x")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.err, "usage: the marks could not be used; all transcripts were read again\n")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual((self.err, self.tables()), ("", first))

    def run_with_only(self, tables):
        """The tables after a run that finds only these tables in the state folder."""
        for path in self.state.glob("*.tsv"):
            path.unlink()
        for name, text in tables.items():
            (self.state / name).write_bytes(text)
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        return self.tables()

    def test_the_tables_that_the_readme_says_to_keep_are_enough_and_all_needed(self):
        self.two_sessions()
        self.transcript("s-9.jsonl", refusal(DAY, "s-9", 2 * DAY))
        self.history("one.json", [sample(DAY, sd=50)])
        self.configure(*self.lines_of, "history amber HOME/one.json")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        first = self.tables()
        for path in [*self.transcripts.rglob("*.jsonl"), *self.home.glob("app */local_*.json")]:
            path.unlink()
        self.history("one.json", [])
        sentence = re.search(r"\*\*Keep (.*?):\*\*", (SCRIPT.parent / "README.md").read_text(encoding="utf-8"), re.DOTALL)
        kept = {name: first[name] for name in re.findall("`(.+?)`", sentence[1])}
        self.assertEqual(self.run_with_only(kept), first)
        for name in kept:
            self.assertNotEqual(self.run_with_only({other: kept[other] for other in kept if other != name}), first, name)

    def test_a_marker_in_titles_and_texts_appears_in_no_output(self):
        self.two_sessions()
        self.transcript(MARKER + "/s-3.jsonl", answer(5, 0, "s-3"))
        (self.apps["one"] / "local_bad.json").write_text('{"cliSessionId": "%s id"}' % MARKER, encoding="ascii")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertIn("1 session files name no session", self.err)
        for name, text in self.tables().items():
            self.assertNotIn(MARKER.encode("ascii"), text, name)
        self.assertNotIn(MARKER, self.out + self.err)

    def test_a_path_that_cannot_stand_in_the_list_is_counted(self):
        self.two_sessions()
        self.transcript("line\nend/s-4.jsonl", answer(6, 0, "s-4"))
        self.transcript("tab\tone.jsonl", answer(7, 0, "s-4"))
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertIn("2 transcripts left out", self.err)
        self.assertEqual(len(self.lines("answers.tsv")), 3)

    def test_an_unreadable_source_does_not_stop_the_others(self):
        self.two_sessions()
        self.transcript("closed.jsonl", answer(8, 0, "s-5")).chmod(0)
        self.assertEqual(self.run_at(DAY), usage.SOURCE)
        self.assertIn("transcripts: 1 unreadable", self.err)
        self.assertEqual(len(self.lines("answers.tsv")), 3)
        (self.transcripts / "closed.jsonl").unlink()
        self.configure("claude HOME/none", *self.lines_of, "owners cedar HOME/none")
        self.assertEqual(self.run_at(DAY), usage.SOURCE)
        self.assertIn("transcript folder 1 cannot be read", self.err)
        self.assertIn("session folder 3 (cedar) cannot be read", self.err)

    def test_a_folder_whose_files_cannot_be_reached_is_told(self):
        self.two_sessions()
        self.addCleanup((self.transcripts / "a").chmod, 0o700)
        (self.transcripts / "a").chmod(0o400)
        self.assertEqual(self.run_at(DAY), usage.SOURCE)
        self.assertEqual(self.err, "usage: 2 files cannot be reached; the others go on\n")
        self.assertEqual(len(self.lines("answers.tsv")), 1)
        (self.transcripts / "a").chmod(0o700)
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(len(self.lines("answers.tsv")), 3)

    def test_damaged_tables_stop_the_run_unchanged(self):
        self.two_sessions()
        self.assertEqual(self.run_at(DAY), usage.DONE)
        good = self.tables()
        self.transcript("new.jsonl", answer(9, 0, "s-1"))
        for name in ("answers.tsv", "owners.tsv", "refusals.tsv"):
            (self.state / name).write_bytes(b"not a line\n" + good[name])
            before = self.tables()
            self.assertEqual(self.run_at(DAY), usage.STATE, name)
            self.assertEqual(self.tables(), before)
            (self.state / name).write_bytes(good[name])

    def test_the_text_shows_seven_days_and_the_twenty_largest_sessions(self):
        self.transcript("many.jsonl", *[answer(number, number // 3 * DAY, "s-%02d" % number, 100 + number, model="model-x")
                                        for number in range(30)])
        self.assertEqual(self.run_at(9 * DAY), usage.DONE)
        days = [line.split()[0] for line in self.out.splitlines() if line.startswith("2023-11-")]
        self.assertEqual(days, ["2023-11-%d" % day for day in range(17, 24)])
        sessions = [line.split()[0] for line in self.out.splitlines() if line.startswith("s-")]
        self.assertEqual(sessions, ["s-%02d" % number for number in range(29, 9, -1)])
        self.assertRegex(self.out, r"model-x +30 .* - +72735 +0\n")
        self.assertRegex(self.out, r"\(no account\) +30 ")
        self.assertIn("Runs of the factory are not in these numbers", self.out)

    def test_wrong_lines_for_transcripts_are_refused(self):
        for line in ("claude", "owners amber", "pin amber", "pin amber s 1"):
            self.configure("# first", line)
            self.assertEqual(self.run_at(0), usage.CONFIG, line)
        self.configure("pin amber s-1", "pin birch s-1")
        self.assertEqual(self.run_at(0), usage.CONFIG)
        self.assertIn("configuration line 2: this session is pinned to two accounts", self.err)


class Gaps(Transcripts):
    def setUp(self):
        super().setUp()
        self.history("one.json", [sample(10 * HOUR, sd=65, fh=5), sample(11 * HOUR, sd=7, fh=9), sample(20 * HOUR, sd=10)])
        self.lines_of.append("history amber HOME/one.json")
        self.configure(*self.lines_of)

    def test_a_pin_explains_the_use_of_its_session(self):
        self.transcript("s-9.jsonl", answer(1, 10 * HOUR + 5 * MINUTE, "s-9"))
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        self.assertEqual(self.lines("gaps.tsv"), ["amber\tseven_day\t100000\t100000\t70000\tassessed"])
        self.assertRegex(self.out, r"\namber +seven_day +10 +10 +7 +assessed\n")
        for part in ("lower bound", "another\nmachine", "sessions without an owner", "runs of the factory"):
            self.assertIn(part, self.out)
        self.configure(*self.lines_of, "pin amber s-9")
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        self.assertEqual(self.lines("gaps.tsv"), ["amber\tseven_day\t100000\t30000\t0\tassessed"])
        self.assertRegex(self.out, r"\namber +seven_day +10 +3 +0 +assessed\n")
        self.assertEqual(self.err, "")

    def test_an_account_with_streams_of_antigravity_shows_no_unexplained_points(self):
        folder = self.home / "runs"
        folder.mkdir()
        (folder / "events.jsonl").write_text("".join(json.dumps(line) + "\n" for line in (
            agy_init("talk-1"), agy_step("talk-1", 1))), encoding="ascii")
        os.utime(folder / "events.jsonl", (START // 1000, START // 1000))
        self.configure("history amber HOME/one.json", "agy-stream amber HOME/runs")
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        self.assertEqual(self.lines("gaps.tsv"), ["amber\tseven_day\t100000\t\t\tnot-assessed"])
        self.assertRegex(self.out, r"\namber +seven_day +10 +- +- +not-assessed\n")

    def test_answers_older_than_400_days_are_told(self):
        self.transcript("s-9.jsonl", answer(1, 0, "s-9"), answer(2, 402 * DAY, "s-9"))
        self.assertEqual(self.run_at(402 * DAY), usage.DONE)
        self.assertEqual(self.err, "usage: 1 answers lie outside of the last 400 days; they explain no use\n")

    def test_a_failing_program_keeps_the_last_gaps(self):
        self.transcript("s-9.jsonl", answer(1, 0, "s-9"))
        self.assertEqual(self.run_at(DAY), usage.DONE)
        before = self.lines("gaps.tsv")
        folder = self.home / "programs"
        folder.mkdir()
        for name in ("usage-windows", "usage-collect", "usage-report"):
            (folder / name).symlink_to(os.path.join(os.path.abspath(self.programs), name))
        self.programs = str(folder)
        self.assertEqual(self.run_at(2 * DAY), usage.OUTPUT)
        self.assertIn("usage-gaps did not run to its end", self.err)
        self.assertEqual(self.lines("gaps.tsv"), before)


def agy_init(conversation, model="model-g"):
    return {"event": "init", "conversation_id": conversation, "init": {"model": model, "cwd": "/" + MARKER}}


def agy_step(conversation, number, kind="agent_response"):
    counts = {"input_tokens": 70, "output_tokens": 90, "thinking_tokens": 25, "cache_read_tokens": 500, "total_tokens": 160}
    return {"event": "step_update", "step_update": {"conversation_id": conversation, "step_index": number, "state": "DONE",
                                                    "step_type": kind, "text_delta": MARKER, "usage": counts}}


def agy_result(conversation):
    return {"event": "result", "result": {"conversation_id": conversation, "usage": {"input_tokens": 9, "output_tokens": 9}}}


def token_counts(output):
    return {"total": 600 + output, "input": 70, "output": output, "reasoning": 25, "cache": {"read": 500, "write": 0}}


def opencode_step(number, output=90):
    return {"type": "step_finish", "timestamp": START + 7, "sessionID": "ses_1",
            "part": {"messageID": "msg_%d" % number, "text": MARKER, "tokens": token_counts(output)}}


def message(output, **more):
    return dict({"role": "assistant", "modelID": "model-d", "path": {"cwd": "/" + MARKER}, "cost": 5,
                 "time": {"created": START, "completed": START + 5}, "tokens": token_counts(output)}, **more)


BUCKETS = {"command": {"name": "usage", "data": {"description": MARKER, "groups": [
    {"name": "one", "buckets": [
        {"id": "lamp-weekly", "window": "weekly", "remaining_fraction": 0.905, "reset_time": "2023-11-20T00:00:00Z"},
        {"id": "lamp-5h", "window": "5h", "remaining_fraction": 1}]},
    {"name": "two", "buckets": [{"id": "bulb-5h", "disabled": True, "remaining_fraction": 1}]}]}}}


class Others(Transcripts):
    def setUp(self):
        super().setUp()
        self.streams = self.home / "runs"
        self.streams.mkdir()
        self.database = self.home / "open code.db"
        self.both = ["agy-stream amber HOME/runs", "opencode-stream birch model-l HOME/runs"]

    def stream(self, name, *lines):
        path = self.streams / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("".join(json.dumps(line, separators=(",", ":")) + "\n" for line in lines), encoding="utf-8")

    def messages(self, *rows):
        with contextlib.closing(sqlite3.connect(self.database)) as connection, connection:
            connection.execute("CREATE TABLE IF NOT EXISTS message (id text PRIMARY KEY, session_id text NOT NULL, "
                               "time_created integer NOT NULL, time_updated integer NOT NULL, data text NOT NULL)")
            for name, created, data in rows:
                connection.execute("INSERT INTO message VALUES (?, 'ses_1', ?, ?, ?)",
                                   (name, created, created, json.dumps(data)))

    def answers(self):
        return {line.split("\t")[0]: line.split("\t")[1:] for line in self.lines("answers.tsv")}

    def test_one_folder_with_both_kinds_gives_each_stream_to_its_reader(self):
        self.stream("a/events.jsonl", agy_init("talk-1"), agy_step("talk-1", 1), agy_step("talk-1", 2, "checkpoint"),
                    agy_result("talk-1"))
        self.stream("b/events.jsonl", {"type": "step_start", "sessionID": "ses_1"}, opencode_step(1))
        self.stream("c/events.jsonl", {"some": MARKER})
        self.stream("c/copy.jsonl", agy_init("talk-9"), agy_step("talk-9", 1))
        self.configure(*self.both)
        self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        self.assertEqual(self.err, "usage: 1 files events.jsonl begin like no known stream\n")
        found = self.answers()
        self.assertEqual(sorted(found), ["msg_1", "talk-1/1", "talk-1/2"])
        self.assertEqual(found["msg_1"], ["opencode", str(START + 7), "record", "birch", "ses_1", "", "", "model-l",
                                          "70", "500", "0", "0", "90", "25"])
        for name in ("talk-1/1", "talk-1/2"):
            self.assertEqual(found[name][2:], ["file", "amber", "talk-1", "", "", "model-g", "70", "500", "", "", "65", "25"])
        self.assertEqual(self.token_row("account", "amber")[0], "2")
        self.stream("a/events.jsonl", agy_init("talk-1"), agy_step("talk-1", 1), agy_step("talk-1", 2), agy_step("talk-1", 3))
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.answers()["talk-1/3"][7], "model-g")
        self.assertEqual(self.answers()["talk-1/1"], found["talk-1/1"])
        self.assertNotIn(MARKER, self.out + self.err + "".join(self.lines("answers.tsv")))

    def test_only_messages_with_tokens_leave_the_database(self):
        empty = token_counts(0)
        empty.update(input=0, reasoning=0, cache={"read": 0, "write": 0})
        bare = message(1)
        del bare["tokens"]
        self.messages(("msg_1", START, message(90)), ("msg_2", START, message(91, time={"created": START})),
                      ("msg_3", START, message(0, tokens=empty, error={"name": MARKER})), ("msg_4", START, bare),
                      ("msg_5", START, message(5, role="user", text=MARKER)),
                      ("msg_6", START, message(-1)), ("msg_7", START, message(92, modelID=MARKER + "\n")))
        self.configure("opencode-database birch HOME/open code.db")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.err, "usage: opencode-database 1 (birch): 2 odd messages left out\n")
        self.assertEqual(self.lines("answers.tsv"), ["\t".join(
            ("msg_1", "opencode", str(START + 5), "record", "birch", "ses_1", "", "", "model-d", "70", "500", "0", "0", "90", "25"))])
        self.assertEqual(sorted(path.name for path in self.state.iterdir() if path.suffix == ".rows"), [])
        for path in self.state.iterdir():
            self.assertNotIn(MARKER.encode("ascii"), path.read_bytes(), path.name)

    def test_a_message_in_the_database_and_in_a_stream_is_one_row(self):
        self.messages(("msg_1", START, message(90)))
        self.stream("a/events.jsonl", opencode_step(1), opencode_step(2, 30))
        self.configure("opencode-stream birch - HOME/runs", "opencode-database birch HOME/open code.db")
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.err, "")
        self.assertEqual({name: columns[7] for name, columns in self.answers().items()}, {"msg_1": "model-d", "msg_2": ""})

    def test_a_message_that_ends_while_the_database_is_read_waits_for_the_next_run(self):
        self.messages(("msg_1", START, message(90)))
        self.stream("a/events.jsonl", opencode_step(1))
        self.configure("opencode-stream birch - HOME/runs", "opencode-database birch HOME/open code.db")
        read = usage.export_database

        def read_beside_an_agent(*arguments):
            odd = read(*arguments)
            self.messages(("msg_2", START, message(91)), ("msg_3", START, message(92)))
            self.stream("a/events.jsonl", opencode_step(1), opencode_step(2, 91))
            self.stream("b/events.jsonl", opencode_step(3, 92))
            return odd
        with unittest.mock.patch.object(usage, "export_database", read_beside_an_agent):
            self.assertEqual(self.run_at(DAY), usage.DONE, self.err)
        self.assertEqual({name: columns[7] for name, columns in self.answers().items()}, {"msg_1": "model-d"})
        self.assertEqual(self.run_at(DAY + HOUR), usage.DONE, self.err)
        self.assertEqual({name: columns[7] for name, columns in self.answers().items()},
                         {"msg_1": "model-d", "msg_2": "model-d", "msg_3": "model-d"})

    def test_a_stream_that_cannot_be_read_is_told_and_one_that_vanished_is_not(self):
        self.stream("a/events.jsonl", agy_init("talk-1"), agy_step("talk-1", 1))
        self.stream("b/events.jsonl", agy_init("talk-2"), agy_step("talk-2", 1))
        (self.streams / "c").mkdir()
        (self.streams / "c/events.jsonl").symlink_to(self.home / "vanished")
        self.configure(*self.both)
        (self.streams / "b/events.jsonl").chmod(0)
        self.assertEqual(self.run_at(DAY), usage.SOURCE)
        self.assertEqual(self.err, "usage: 1 files events.jsonl cannot be read; the others go on\n")
        self.assertEqual(list(self.answers()), ["talk-1/1"])
        (self.streams / "b/events.jsonl").chmod(0o600)
        self.assertEqual(self.run_at(DAY), usage.DONE)
        self.assertEqual(self.err, "")
        self.assertEqual(sorted(self.answers()), ["talk-1/1", "talk-2/1"])

    def test_a_later_run_reads_the_database_from_two_days_before_the_last(self):
        self.messages(("msg_1", START, message(1)))
        self.configure("opencode-database birch HOME/open code.db")
        self.assertEqual(self.run_at(9 * DAY), usage.DONE)
        self.messages(("msg_2", START + 7 * DAY - 1, message(2)), ("msg_3", START + 7 * DAY, message(3)))
        self.assertEqual(self.run_at(10 * DAY), usage.DONE)
        self.assertEqual(sorted(self.answers()), ["msg_1", "msg_3"])
        self.assertEqual(self.err, "")
        (self.state / "answers.tsv").unlink()
        self.assertEqual(self.run_at(11 * DAY), usage.DONE)
        self.assertEqual(sorted(self.answers()), ["msg_1", "msg_2", "msg_3"])
        self.assertIn("exports.tsv does not fit answers.tsv; the databases are read from their start", self.err)
        (self.state / "exports.tsv").write_text("x", encoding="ascii")
        self.assertEqual(self.run_at(11 * DAY), usage.DONE)
        self.assertIn("exports.tsv does not fit", self.err)
        self.assertEqual(self.run_at(11 * DAY), usage.DONE)
        self.assertEqual(self.err, "")

    def test_after_a_run_with_a_gap_the_database_is_not_taken_as_read(self):
        self.messages(("msg_1", START, message(1)))
        self.stream("a/events.jsonl", opencode_step(1))
        self.configure("opencode-stream birch - HOME/runs", "opencode-database birch HOME/open code.db")
        with unittest.mock.patch.object(usage, "run_collect", return_value=False):
            with contextlib.suppress(FileNotFoundError):
                self.run_at(9 * DAY)
        self.assertFalse((self.state / "exports.tsv").exists())
        self.assertEqual(list(self.state.glob("*.rows")), [])
        self.assertEqual(self.run_at(9 * DAY), usage.DONE)
        self.assertEqual(self.answers()["msg_1"][7], "model-d")

    def test_a_database_that_cannot_be_read_does_not_stop_the_others(self):
        self.messages(("msg_1", START, message(1)))
        (self.home / "text.db").write_text(MARKER * 100, encoding="ascii")
        self.configure("opencode-database amber HOME/none.db", "opencode-database amber HOME/text.db",
                       "opencode-database birch HOME/open code.db", "agy-stream amber HOME/none")
        self.assertEqual(self.run_at(DAY), usage.SOURCE)
        self.assertEqual(list(self.answers()), ["msg_1"])
        for label in ("opencode-database 1 (amber) cannot", "opencode-database 2 (amber) cannot", "stream folder 1 (amber) cannot"):
            self.assertIn(label, self.err)
        self.assertFalse((self.home / "none.db").exists())
        self.assertEqual(list(self.state.glob("*.rows")), [])

    def program(self, name, text):
        path = self.home / name
        path.write_text("#!/bin/sh\n" + text, encoding="ascii")
        path.chmod(0o700)

    def test_the_limits_of_antigravity_are_added(self):
        (self.home / "usage.json").write_text(json.dumps(BUCKETS), encoding="ascii")
        self.program("agy good", '[ "$1 $2" = "usage --json" ] && cat "%s/usage.json"\n' % self.home)
        self.configure("agy-limits amber HOME/agy good")
        self.assertEqual(self.run_at(0), usage.DONE, self.err)
        self.assertEqual(self.lines("limits.tsv"), [
            "amber\t\tlamp-5h\t%d\t0\t\t0\tagy" % START,
            "amber\t\tlamp-weekly\t%d\t95000\t1700438400000\t0\tagy" % START])
        self.assertEqual(self.row("amber", "lamp-weekly")[6], "no-rate")
        BUCKETS["command"]["data"]["groups"][0]["buckets"][0]["remaining_fraction"] = 0.8
        self.addCleanup(BUCKETS["command"]["data"]["groups"][0]["buckets"][0].update, remaining_fraction=0.905)
        (self.home / "usage.json").write_text(json.dumps(BUCKETS), encoding="ascii")
        self.assertEqual(self.run_at(HOUR), usage.DONE)
        self.assertEqual(self.row("amber", "lamp-weekly")[3], "105000")
        self.assertNotIn(MARKER, self.out + self.err + "".join(self.lines("limits.tsv")))

    def test_a_missing_hanging_or_changed_antigravity_does_not_stop_the_run(self):
        self.history("one.json", [sample(0, sd=10)])
        self.program("slow", "exec sleep 30\n")
        self.program("text", "echo hello\n")
        self.program("other", "echo '{\"command\": {\"data\": {\"groups\": [{\"buckets\": [{\"id\": \"a\"}]}]}}}'\n")
        self.program("none", "echo '{\"command\": {\"data\": {\"groups\": []}}}'\n")
        self.configure("history amber HOME/one.json", *["agy-limits birch HOME/" + name
                                                        for name in ("missing", "slow", "text", "other", "none")])
        with unittest.mock.patch.object(usage, "METER_SECONDS", 1):
            self.assertEqual(self.run_at(0), usage.SOURCE)
        self.assertIn("agy-limits 1 (birch) cannot be started", self.err)
        self.assertIn("agy-limits 2 (birch) gave no answer in 1 seconds", self.err)
        for number in (3, 4, 5):
            self.assertIn("agy-limits %d (birch) answered in another shape" % number, self.err)
        self.assertEqual(self.row("amber", "seven_day")[0], "100000")

    def test_wrong_lines_for_other_programs_are_refused(self):
        for line in ("agy-stream amber", "opencode-stream amber model", "opencode-stream amber HOME", "opencode-database amber",
                     "agy-limits amber"):
            self.configure("# first", line)
            self.assertEqual(self.run_at(0), usage.CONFIG, line)


class Parquet(Transcripts):
    ROWS = """
import duckdb, json, sys
rows = duckdb.connect().execute("SELECT parse_filename(filename), count(*), sum(out_text), count(DISTINCT id) FROM "
                                "read_parquet(?, filename = true) GROUP BY ALL ORDER BY ALL", [sys.argv[1] + "/*.parquet"])
print(json.dumps([[str(value) for value in row] for row in rows.fetchall()]))
"""
    CHECK = """
import duckdb, json, sys
connection = duckdb.connect()
for name, value in zip(("transcripts", "answers", "day"), sys.argv[2:]):
    connection.execute("SET VARIABLE %s = '%s'" % (name, value.replace("'", "''")))
rows = connection.execute(open(sys.argv[1], encoding="utf-8").read()).fetchall()
print(json.dumps([[str(value) for value in row] for row in rows]))
"""

    def test_parquet_has_the_rows_of_the_answers(self):
        duckdb_run(self, "print(0)")
        self.two_sessions()
        for _ in range(2):
            self.assertEqual(self.run_at(DAY, parquet=True), usage.DONE, self.err)
            self.assertEqual(duckdb_run(self, self.ROWS, self.state / "parquet"),
                             [["2023-11-14.parquet", "1", "60", "1"], ["2023-11-15.parquet", "2", "220", "2"]])
            self.assertEqual(len(list((self.state / "parquet").iterdir())), 2)

    def test_a_missing_duckdb_stops_before_anything_is_changed(self):
        self.two_sessions()
        with unittest.mock.patch.dict(os.environ, {"LAKE_UV": str(self.home / "none")}):
            self.assertEqual(self.run_at(DAY, parquet=True), usage.DUCKDB)
            self.assertIn("does not start through uv, offline; nothing is changed", self.err)
            self.assertFalse(self.state.exists())
            self.assertEqual(self.run_at(DAY), usage.DONE)
            before = self.tables()
            self.transcript("new.jsonl", answer(9, 0, "s-1"))
            self.assertEqual(self.run_at(DAY, parquet=True), usage.DUCKDB)
            self.assertEqual(self.tables(), before)

    def check(self, day):
        return duckdb_run(self, self.CHECK, SCRIPT.parent / "check.sql", self.transcripts / "**" / "*.jsonl",
                          self.state / "answers.tsv", day)

    def test_the_check_agrees_until_a_row_is_missing(self):
        duckdb_run(self, "print(0)")
        self.two_sessions()
        no_thinking = answer(4, DAY, "s-3")
        del no_thinking["message"]["usage"]["output_tokens_details"]
        self.transcript("s-3.jsonl", no_thinking)
        self.assertEqual(self.run_at(DAY), usage.DONE)
        raw, table = self.check("2023-11-15")
        self.assertEqual((raw[0], table[0], raw[1:]), ("transcripts", "answers.tsv", table[1:]))
        self.assertEqual([table[1]] + table[3:], ["3", "30", "6000", "600", "300", "320", "80"])
        kept = [line for line in self.lines("answers.tsv") if not line.startswith("msg_2\t")]
        (self.state / "answers.tsv").write_text("".join(line + "\n" for line in kept), encoding="ascii")
        raw, table = self.check("2023-11-15")
        self.assertNotEqual(raw[1:], table[1:])
        raw, table = self.check("2023-11-14")
        self.assertEqual(raw[1:], table[1:])


class Command(unittest.TestCase):
    def test_wrong_arguments_say_how_to_call_it(self):
        done = subprocess.run([sys.executable, "-I", "-B", str(SCRIPT)], capture_output=True, text=True, check=False)
        self.assertEqual((done.returncode, done.stdout), (usage.USAGE, ""))
        self.assertIn("CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY", done.stderr)


if __name__ == "__main__":
    unittest.main()
