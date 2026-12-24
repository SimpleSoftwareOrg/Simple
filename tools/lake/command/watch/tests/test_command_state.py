import contextlib
import io
import os
import pathlib
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import world

import alarms
import command_state
from world import MINUTE, NOW, answer, call

HOUR = 60 * MINUTE
DAY = 24 * HOUR
PROGRAMS = os.environ.get("COMMAND_PROGRAMS", "")
STEPS = ("open", "write", "fsync", "ftruncate", "replace", "makedirs")


def setUpModule():
    if not os.path.isfile(os.path.join(PROGRAMS, "command-rows")):
        raise RuntimeError("set COMMAND_PROGRAMS to the folder of the built program command-rows")


def stamp(at):
    return time.strftime("%Y-%m-%dT%H:%M:%S.000Z", time.gmtime(at // 1000))


class Killed(BaseException):
    pass


class Killer:
    """Stands for the module `os`: the power goes before step number `left`. Of a write half is done, and what was not synced is lost."""

    def __init__(self, left):
        self.left = left
        self.names, self.safe = {}, {}

    def __getattr__(self, name):
        real = getattr(os, name)
        if name not in STEPS:
            return real

        def step(*arguments, **more):
            self.left -= 1
            if self.left < 0:
                if name == "write" and self.left == -1:
                    real(arguments[0], arguments[1][:len(arguments[1]) // 2])
                elif self.left == -1:
                    self.lose()
                raise Killed
            result = real(*arguments, **more)
            if name == "open":
                self.names[result] = arguments[0]
                self.safe.setdefault(arguments[0], os.fstat(result).st_size)
            elif name in ("fsync", "ftruncate"):
                self.safe[self.names[arguments[0]]] = os.fstat(arguments[0]).st_size
            elif name == "replace":
                self.safe[arguments[1]] = self.safe.pop(arguments[0])
            return result
        return step

    def lose(self):
        for path, size in self.safe.items():
            if os.path.isfile(path) and os.path.getsize(path) > size:
                os.truncate(path, size)


class Slow:
    """Stands for the module `os`: a write takes only some bytes."""

    def __getattr__(self, name):
        return (lambda file, data: os.write(file, data[:7])) if name == "write" else getattr(os, name)


class Case(unittest.TestCase):
    def setUp(self):
        self.place = world.World(self)
        self.home = self.place.home
        (self.home / "agents").mkdir()
        self.state = self.home / "state"
        self.watch = None
        self.addCleanup(self.stop)

    def stop(self):
        if self.watch is not None and self.watch.state is not None:
            self.watch.state.close()
        self.watch = None

    def start(self):
        self.stop()
        config = alarms.Config([str(self.home / "agents")], [])
        self.watch = alarms.Watch(config, os.path.join(PROGRAMS, "command-rows"), state=command_state.State(str(self.state)))
        self.watch.processes = self.place.source

    def write(self, name, text, changed=NOW):
        path = self.home / "agents" / name
        path.write_text(text, encoding="ascii")
        os.utime(path, (changed // 1000, changed // 1000))

    def look(self, second=0):
        self.place.at = round(second * 1000)
        return self.watch.look(NOW + self.place.at)

    def history(self):
        return {name: tuple(getattr(command, field) for field in command.__slots__)
                for name, command in self.watch.history.commands.items()}

    def rows(self):
        return [line for path in sorted((self.state / "rows").iterdir()) for line in path.read_text().splitlines()]

    def alarms(self):
        path = self.state / "alarms.tsv"
        return [tuple(line.split("\t")[column] for column in (0, 2, 5)) for line in path.read_text().splitlines()] if path.exists() else []

    def late_transcript(self):
        """Four commands that ended after a second, and one of 30 minutes that is open."""
        text = "".join(call("e%d" % number, stamp(NOW - HOUR)) + answer("e%d" % number, stamp(NOW - HOUR + 1000)) for number in range(4))
        return text + call("c", stamp(NOW - 30 * MINUTE), "make all")


class Restart(Case):
    def test_an_open_alarm_opens_once(self):
        self.write("a.jsonl", self.late_transcript())
        self.place.group("one")
        self.place.shell(10, "make all")
        self.start()
        for number in range(20):
            if number == 10:
                self.start()
            self.look(number * 30)
        self.assertEqual(self.alarms(), [("open", "stuck", "c")])
        self.write("a.jsonl", self.late_transcript() + answer("c", stamp(NOW + 10 * MINUTE)), NOW + 10 * MINUTE)
        self.look(600)
        self.assertEqual(self.alarms(), [("open", "stuck", "c"), ("close", "stuck", "c")])

    def test_a_gone_command_stays_gone_and_a_real_end_wins(self):
        self.write("a.jsonl", self.late_transcript())
        self.start()
        self.look()
        self.look(30)
        self.start()
        self.look(60)
        self.assertEqual((dict(self.watch.history.open), self.watch.history.commands["c"].gone), ({}, NOW + 30000))
        self.assertEqual([row.split("\t")[:3] for row in self.rows()].count(["gone", "c", str(NOW + 30000)]), 1)
        self.write("a.jsonl", self.late_transcript() + answer("c", stamp(NOW + MINUTE)), NOW + 2 * MINUTE)
        for _ in range(2):
            self.look(120)
            self.assertEqual(self.watch.history.commands["c"].finish(), NOW // 1000 * 1000 + MINUTE)
            self.start()

    def test_a_stop_between_rows_and_last_changes_no_result(self):
        old = NOW - 3 * HOUR
        parts = (("a.jsonl", call("a", stamp(old - 1000)) + call("c", stamp(old - DAY), "make all")),
                 ("b.jsonl", answer("a", stamp(old)) + self.late_transcript().replace('"c"', '"d"')))
        for name, text in parts:
            self.write(name, text, old)
        self.start()
        self.look()
        self.look(30)
        self.start()
        self.look(60)
        whole, rows, book = self.history(), sorted(self.rows()), self.alarms()
        self.assertEqual((len(whole), len(rows)), (7, 14))
        self.addCleanup(setattr, command_state, "os", os)
        for steps in range(1000):
            self.stop()
            self.state = self.home / ("state%d" % steps)
            command_state.os = Killer(steps)
            try:
                self.start()
                self.look()
                self.look(30)
                break
            except Killed:
                command_state.os = os
            if self.watch is None:
                (self.state / "lock").unlink(missing_ok=True)
            self.start()
            for second in (0, 30, 60):
                self.look(second)
            self.assertEqual((self.history(), sorted(set(self.rows())), self.alarms()), (whole, rows, book), steps)
        self.assertGreater(steps, 20)

    def test_a_stopped_command_stays_stopped(self):
        old = NOW - 3 * HOUR
        stop = world.line_of("assistant", [{"type": "tool_use", "id": "h", "name": "TaskStop", "input": {"task_id": "b7"}}], stamp(old))
        moved = answer("c", stamp(old - 4000), "Command running in background with ID: b7. Output")
        self.write("a.jsonl", call("c", stamp(old - 5000)) + moved + stop + answer("h", stamp(old)), old)
        for _ in range(2):
            self.start()
            self.look()
            self.assertEqual((dict(self.watch.history.open), self.watch.history.commands["c"].finish()), ({}, old))

    def test_known_rows_are_not_written_again(self):
        self.write("a.jsonl", self.late_transcript())
        for _ in range(3):
            self.start()
            self.look()
        self.assertEqual(len(self.rows()), 9)

    def test_only_transcripts_changed_since_two_hours_before_the_last_look_are_read(self):
        self.write("a.jsonl", call("a", stamp(NOW)))
        self.start()
        self.look()
        self.write("old.jsonl", call("old", stamp(NOW)), NOW - 2 * HOUR - 1000)
        self.write("new.jsonl", call("new", stamp(NOW)), NOW - 2 * HOUR)
        self.start()
        for second in (0, 30):
            self.look(second)
            self.assertEqual(sorted(self.watch.history.commands), ["a", "new"])
        self.write("old.jsonl", call("old", stamp(NOW)), NOW + 30000)
        self.look(60)
        self.assertEqual(sorted(self.watch.history.commands), ["a", "new", "old"])


class SlowLook(Case):
    """The transcripts of the first look need 100 seconds, so the second look follows at once."""

    def setUp(self):
        super().setUp()
        self.write("a.jsonl", self.late_transcript())
        self.start()
        self.read, self.needs = self.watch.transcripts.look, 100000
        self.watch.transcripts.look = self.slowly

    def slowly(self, now, take):
        self.read(now, take)
        self.place.at += self.needs
        self.needs = 300
        self.meanwhile()

    def answers(self, *seconds):
        return [line.split("\t")[-1] for second in seconds for line in self.look(second) if line.startswith("late")]

    def test_a_busy_command_is_not_stuck(self):
        self.place.shell(10, "make all")
        self.meanwhile = lambda: self.place.group("one", self.place.at * 1000)
        early = "cannot tell: watched for less than a minute"
        self.assertEqual(self.answers(0, 100.3, 130.3, 160.3), [early, early, early, "working slowly"])
        self.assertEqual(self.alarms(), [("open", "long", "c")])

    def test_a_step_of_the_clock_is_no_minute(self):
        self.place.shell(10, "make all")
        self.place.group("one")
        self.meanwhile = lambda: None
        self.look()
        late = [line for line in self.watch.look(NOW + HOUR) if line.startswith("late")]
        self.assertEqual([line.split("\t")[-1] for line in late], ["cannot tell: watched for less than a minute"])
        self.assertEqual(self.alarms(), [])

    def test_a_command_that_ended_meanwhile_is_not_gone(self):
        self.meanwhile = lambda: None
        unseen = "cannot tell: not seen at this look"
        self.assertEqual(self.answers(0, 100.3), [unseen, unseen])
        self.assertEqual([row for row in self.rows() if row.startswith("gone")], [])
        self.assertEqual(self.answers(130.3), [])
        self.assertEqual(len([row for row in self.rows() if row.startswith("gone")]), 1)


class Rows(Case):
    def test_rows_are_written_while_many_are_read(self):
        self.addCleanup(setattr, alarms, "SWEEP_ROWS", alarms.SWEEP_ROWS)
        alarms.SWEEP_ROWS = 2
        self.write("a.jsonl", self.late_transcript())
        self.start()
        append, sizes = self.watch.state.append, []
        self.watch.state.append = lambda name, lines: (sizes.append(len(lines)), append(name, lines))
        self.look()
        self.assertEqual(sizes, [2, 2, 2, 2, 1])

    def test_a_write_that_takes_only_a_part_goes_on(self):
        self.addCleanup(setattr, command_state, "os", os)
        command_state.os = Slow()
        self.write("a.jsonl", self.late_transcript())
        self.start()
        self.look()
        self.assertEqual((len(self.rows()), (self.state / "last").read_text()), (9, "%d\n" % NOW))

    def test_lines_that_are_no_rows_are_left_out(self):
        self.write("a.jsonl", self.late_transcript(), NOW - 3 * HOUR)
        self.start()
        self.look()
        with open(next((self.state / "rows").iterdir()), "a", encoding="ascii") as stream:
            stream.write("start\tz\t%d\ts\ta\t0\tmake\td\t1\t\n" % NOW)
            stream.write("\0\0\0\nstart\tx\tsoon\ts\ta\t0\tmake\td\t1\t\t\nstart\ty\t%d\ts\ta\t0\tmake\td\tlong\t\t\n" % NOW)
        (self.state / "last").write_text("soon\n")
        self.write("b.jsonl", call("b", stamp(NOW - 3 * HOUR)), NOW - 3 * HOUR)
        self.start()
        self.look()
        self.assertEqual(sorted(self.watch.history.commands), ["b", "c", "e0", "e1", "e2", "e3"])

    def test_only_questions_of_the_last_minutes_with_a_known_text_count(self):
        history = alarms.History()
        for name, asked, digest in (("a", NOW, "d"), ("b", NOW, ""), ("c", NOW - 10 * MINUTE - 1, "d")):
            history.add(["start", name, str(asked), "s", "a", "0", "make", digest, "1" if digest else "", "", ""], NOW)
            history.add(["end", name, str(NOW), "s", "a", "", "", "same", "4", "0", ""], NOW)
        self.assertEqual([question.asked for question in history.answered], [NOW])

    def test_rows_lie_in_the_file_of_their_day_and_old_ones_are_left_out(self):
        text = "".join(call("c%d" % days, stamp(NOW - days * DAY)) for days in (0, 1, 13, 14))
        self.write("a.jsonl", text + answer("c1", stamp(NOW)))
        self.start()
        self.look()
        names = [time.strftime("commands-%Y%m%d.tsv", time.gmtime((NOW - days * DAY) // 1000)) for days in (13, 1, 0)]
        self.assertEqual(sorted(path.name for path in (self.state / "rows").iterdir()), names)
        self.assertEqual([row.split("\t")[:2] for row in self.rows()], [["start", "c13"], ["start", "c1"], ["start", "c0"], ["end", "c1"]])
        self.start()
        self.write("a.jsonl", "", NOW - 5 * HOUR)
        self.look(15 * 24 * 3600)
        self.assertEqual(self.watch.history.commands, {})

    def test_ends_of_other_tools_are_not_kept_and_an_early_end_is(self):
        self.write("a.jsonl", answer("other", stamp(NOW)) + answer("c", stamp(NOW)))
        self.start()
        self.look()
        self.assertEqual(self.rows(), [])
        self.write("b.jsonl", call("c", stamp(NOW - MINUTE)))
        self.look(30)
        self.assertEqual([row.split("\t")[:2] for row in self.rows()], [["end", "c"], ["start", "c"]])

    def test_a_torn_last_line_is_cut(self):
        self.write("a.jsonl", self.late_transcript())
        self.start()
        self.look()
        self.look(30)
        whole = self.rows()
        self.stop()
        for path in [self.state / "alarms.tsv", *(self.state / "rows").iterdir()]:
            with open(path, "ab") as stream:
                stream.write(b"start\ttorn\t17000")
        self.start()
        self.look(60)
        self.assertEqual(self.rows(), whole)
        self.assertNotIn("torn", (self.state / "alarms.tsv").read_text())

    def test_questions_are_counted_from_the_transcript(self):
        for text, count in ((lambda number: "same", 1), (str, 0), (lambda number: [{"type": "image"}], 0)):
            lines = [call("q%d" % number, stamp(NOW - number * MINUTE), "git status") +
                     answer("q%d" % number, stamp(NOW - number * MINUTE), text(number)) for number in range(9, -1, -1)]
            self.write("a.jsonl", "".join(lines))
            self.state = self.home / ("state-%d" % len(list(self.home.iterdir())))
            self.start()
            self.look()
            self.assertEqual([line[:2] for line in self.alarms()], [("open", "again")] * count)


class Folder(Case):
    def run_main(self, *arguments):
        config = self.home / "alarms.conf"
        config.write_text("claude %s\nstate %s\n" % (self.home / "agents", self.state))
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = alarms.main([str(config) if word == "CONFIG" else word for word in arguments])
        return code, out.getvalue(), err.getvalue()

    def everything(self):
        return {path: (path.stat().st_mtime_ns, path.is_file() and path.read_bytes()) for path in [self.state, *self.state.rglob("*")]}

    def test_a_second_run_ends_and_changes_nothing(self):
        self.write("a.jsonl", self.late_transcript())
        self.start()
        self.look()
        before = self.everything()
        command = [sys.executable, "-I", "-B", alarms.__file__, str(self.home / "alarms.conf"), PROGRAMS, "--once"]
        self.assertEqual(self.run_main("CONFIG", PROGRAMS, "--once"), (alarms.BUSY, "", "alarms: another run works on the state folder\n"))
        other = subprocess.run(command, capture_output=True, text=True, check=False)
        self.assertEqual((other.returncode, other.stderr), (alarms.BUSY, "alarms: another run works on the state folder\n"))
        self.assertEqual(self.everything(), before)
        self.stop()
        self.assertEqual(self.run_main("CONFIG", PROGRAMS, "--once")[0], alarms.DONE)

    def test_the_folder_is_private(self):
        self.start()
        self.assertEqual([path.stat().st_mode & 0o777 for path in (self.state, self.state / "rows")], [0o700, 0o700])
        self.stop()
        self.state.chmod(0o750)
        code, _, err = self.run_main("CONFIG", PROGRAMS, "--once")
        self.assertEqual((code, err), (alarms.STATE, "alarms: the state folder cannot be used: others may read it\n"))

    def test_show_prints_the_open_alarms_of_a_session(self):
        self.assertEqual(self.run_main("show", "CONFIG"), (alarms.DONE, "", ""))
        self.write("a.jsonl", self.late_transcript())
        self.place.group("one")
        self.place.shell(10, "make all")
        self.start()
        self.look()
        self.look(60)
        for arguments, count in (((), 1), (("s",), 1), (("t",), 0)):
            code, out, _ = self.run_main("show", "CONFIG", *arguments)
            self.assertEqual((code, out.count("stuck: make of session s runs for")), (alarms.DONE, count))
        line = (self.state / "alarms.tsv").read_text()
        (self.state / "alarms.tsv").write_text(line + line.replace("open", "close").rstrip("\n"))
        self.assertIn("stuck: make", self.run_main("show", "CONFIG")[1])
        self.assertEqual(self.run_main("show")[0], alarms.USAGE)


if __name__ == "__main__":
    unittest.main()
