import contextlib
import importlib.util
import io
import json
import os
import pathlib
import random
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import world

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "alarms.py"
SECOND = 1000
MINUTE = 60 * SECOND
HOUR = 60 * MINUTE
DAY = 24 * HOUR
NOW = 1700006400000 + 12 * HOUR
TIME = "2023-11-15T%02d:%02d:%02d.000Z"
PROGRAMS = os.environ.get("COMMAND_PROGRAMS", "")


def load():
    specification = importlib.util.spec_from_file_location("alarms", SCRIPT)
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    return module


alarms = load()


def setUpModule():
    if not os.path.isfile(os.path.join(PROGRAMS, "command-rows")):
        raise RuntimeError("set COMMAND_PROGRAMS to the folder of the built program command-rows")


def start(name, at, kind="make", asked="0"):
    return ["start", name, str(at), "s", "a", asked, kind, "d", "1", "", ""]


def moved(name, at, task):
    return ["moved", name, str(at), "s", "a", "", "", "", "", "", task]


def end(name, at, exit_word="0"):
    return ["end", name, str(at), "s", "a", "", "", "d", "1", exit_word, ""]


def halt(name, at, task):
    return ["stop", name, str(at), "s", "a", "", "", "", "", "", task]


def gone(name, at):
    return ["gone", name, str(at), "s", "a", "", "", "", "", "", ""]


def history_of(*rows, most=alarms.HISTORY_COMMANDS, now=NOW):
    history = alarms.History(most)
    for row in rows:
        history.add(row, now)
    return history


def ended(count, ran, kind="make", asked="0", prefix="e"):
    """Rows of `count` ended commands; the first ran `ran` ms, each other one a second longer."""
    rows = []
    for number in range(count):
        name = "%s-%s-%d" % (prefix, kind, number)
        rows += [start(name, NOW - HOUR, kind, asked), end(name, NOW - HOUR + ran + number * SECOND)]
    return rows


class Joining(unittest.TestCase):
    def test_an_end_before_its_start_is_one_command(self):
        history = history_of(end("c", NOW - MINUTE))
        history.expire(NOW + HOUR - 1)
        history.add(start("c", NOW - 3 * MINUTE), NOW + HOUR - 1)
        self.assertEqual((history.started, len(history.open)), (1, 0))
        self.assertEqual(alarms.Limits(history).rungs["kind", "make", False].median, 2 * MINUTE)

    def test_an_end_without_a_start_is_dropped_after_one_hour(self):
        history = history_of(end("c", NOW))
        history.expire(NOW + HOUR - 1)
        self.assertEqual(len(history.commands), 1)
        history.expire(NOW + HOUR)
        self.assertEqual((len(history.commands), len(history.waiting), history.started), (0, 0, 0))

    def test_any_order_of_the_rows_gives_the_same(self):
        rows = [start("c", NOW - HOUR), moved("c", NOW - 50 * MINUTE, "b7"), halt("h", NOW - 10 * MINUTE, "b7"),
                end("h", NOW - 9 * MINUTE)]
        for seed in range(50):
            mixed = rows + rows
            random.Random(seed).shuffle(mixed)
            history = history_of(*mixed)
            self.assertEqual((history.started, len(history.open)), (1, 0))
            limit = alarms.Limits(history).rungs["kind", "make", True]
            self.assertEqual((limit.ends, limit.stopped, limit.median), (1, 1, 51 * MINUTE))

    def test_the_first_row_of_a_phase_wins(self):
        history = history_of(start("c", NOW - 3 * MINUTE), end("c", NOW - 2 * MINUTE), end("c", NOW), start("c", NOW - HOUR, "git"))
        self.assertEqual(alarms.Limits(history).rungs["kind", "make", False], (1, 0, MINUTE, MINUTE, MINUTE))

    def test_a_stop_that_failed_leaves_its_command_open(self):
        rows = [start("c", NOW - HOUR, asked="1"), moved("c", NOW - HOUR, "b7"), halt("h", NOW - MINUTE, "b7")]
        self.assertEqual(list(history_of(*rows).open), ["c"])
        self.assertEqual(list(history_of(*rows, end("h", NOW, "error")).open), ["c"])
        self.assertEqual(list(history_of(*rows, end("h", NOW, "0")).open), [])
        self.assertEqual(list(history_of(*rows, end("h", NOW, "error"), halt("i", NOW, "b7"), end("i", NOW)).open), [])

    def test_a_real_end_wins_over_a_stop(self):
        rows = [start("c", NOW - HOUR), moved("c", NOW - HOUR, "b7"), halt("h", NOW - 2 * MINUTE, "b7"), end("h", NOW - 2 * MINUTE)]
        for real in (rows + [end("c", NOW, "")], rows[:2] + [end("c", NOW, "")] + rows[2:]):
            self.assertEqual(alarms.Limits(history_of(*real)).rungs["kind", "make", True], (1, 0, HOUR, HOUR, HOUR))


class Ladder(unittest.TestCase):
    def rung(self, rows, kind="git log+make", asked="0"):
        history = history_of(*rows, start("open", NOW - HOUR, kind, asked))
        return alarms.Limits(history).rung_of(history.open["open"])

    def test_ninety_nine_ends_use_the_next_rung(self):
        others = ended(1, SECOND, "git diff") + ended(50, SECOND, "ninja")
        self.assertEqual(self.rung(ended(98, SECOND, "git log+make") + others)[0], ("all", ""))
        self.assertEqual(self.rung(ended(99, SECOND, "git log+make") + others)[0], ("program", "git"))
        rung, limit = self.rung(ended(100, SECOND, "git log+make") + others)
        self.assertEqual((rung, limit), (("kind", "git log+make"), (100, 0, 50 * SECOND, 90 * SECOND, 99 * SECOND)))

    def test_the_mark_of_a_waiting_loop_is_kept(self):
        rows = ended(100, SECOND, "git diff")
        self.assertEqual(self.rung(rows, "sleep:git log")[0], ("all", ""))
        self.assertEqual(self.rung(rows + ended(100, SECOND, "sleep:git"), "sleep:git log")[0], ("program", "sleep:git"))

    def test_the_background_has_its_own_limits(self):
        rows = ended(100, SECOND, "make") + ended(3, HOUR, "ninja", asked="1")
        self.assertEqual(self.rung(rows, "make")[0], ("kind", "make"))
        self.assertEqual(self.rung(rows, "make", asked="1"), (("all", ""), (3, 0, HOUR + SECOND, HOUR + 2 * SECOND, HOUR + 2 * SECOND)))
        self.assertEqual(self.rung([], "make"), (("all", ""), None))
        history = history_of(start("c", NOW - HOUR), moved("c", NOW, "b7"), end("c", NOW))
        self.assertIn(("kind", "make", True), alarms.Limits(history).rungs)

    def test_a_command_that_never_ran_is_left_out(self):
        rows = ended(1, SECOND) + [start("r", NOW - HOUR), end("r", NOW, "error"), start("f", NOW - HOUR), end("f", NOW, "2")]
        self.assertEqual(alarms.Limits(history_of(*rows)).rungs["kind", "make", False].ends, 2)

    def test_percentiles_agree_with_a_slow_count(self):
        source = random.Random(1)
        for _ in range(1000):
            values = sorted(source.randrange(source.choice((3, 50, 100000))) for _ in range(source.randint(1, 250)))
            for share in (50, 90, 99):
                slow = next(value for value in values if sum(other <= value for other in values) * 100 >= share * len(values))
                self.assertEqual(alarms.percentile(values, share), slow)


class Late(unittest.TestCase):
    def late(self, rows, now):
        history = history_of(*rows)
        return [alarms.late_line(one, "why").split("\t") for one in alarms.late_commands(history, alarms.Limits(history), now)]

    def test_late_is_longer_than_the_limit_and_a_minute(self):
        rows = ended(100, 2 * MINUTE) + [start("c", NOW)]
        limit = 2 * MINUTE + 98 * SECOND
        self.assertEqual(self.late(rows, NOW + limit), [])
        self.assertEqual(self.late(rows, NOW + limit + 1),
                         [["late", "218.0", "218.0", "kind", "make", "100", "make", "foreground", "s", "a", "c", "", "why"]])
        self.assertEqual(self.late(ended(3, SECOND) + [start("c", NOW)], NOW + MINUTE), [])
        self.assertEqual(len(self.late(ended(3, SECOND) + [start("c", NOW)], NOW + MINUTE + 1)), 1)

    def test_an_ended_or_stopped_command_is_not_late(self):
        rows = ended(3, SECOND) + [start("c", NOW - HOUR), moved("c", NOW, "b7"), start("d", NOW - 2 * HOUR), start("e", NOW - HOUR)]
        self.assertEqual([line[10] for line in self.late(rows, NOW)], ["d", "e"])
        rows += ended(3, SECOND, asked="1", prefix="b")
        self.assertEqual([line[10] for line in self.late(rows, NOW)], ["d", "e", "c"])
        rows += [end("d", NOW, "error"), halt("h", NOW, "b7"), end("h", NOW)]
        self.assertEqual([line[10] for line in self.late(rows, NOW)], ["e"])


class Gone(unittest.TestCase):
    def test_a_command_that_is_gone_is_not_late_and_in_no_limit(self):
        history = history_of(*ended(3, SECOND), start("c", NOW - HOUR), gone("c", NOW))
        limits = alarms.Limits(history)
        self.assertEqual((list(history.open), limits.rungs["all", "", False].ends), ([], 3))
        self.assertEqual(alarms.late_commands(history, limits, NOW), [])

    def test_a_real_end_wins_over_gone(self):
        rows = [start("c", NOW - HOUR), gone("c", NOW - MINUTE), end("c", NOW)]
        for mixed in (rows, rows[::-1], [rows[1], rows[0], rows[2]]):
            history = history_of(*mixed)
            self.assertEqual(alarms.Limits(history).rungs["kind", "make", False].median, HOUR)
            history.sweep(NOW + 15 * DAY)
            self.assertEqual((history.commands, history.started), ({}, 0))


class Full(unittest.TestCase):
    def test_a_full_history_drops_the_oldest_day_and_no_open_command(self):
        rows = [start("open", NOW - 3 * DAY)]
        for day, count in ((3, 4), (2, 3), (1, 2)):
            for number in range(count):
                name = "c%d-%d" % (day, number)
                rows += [start(name, NOW - day * DAY), end(name, NOW - day * DAY + SECOND)]
        history = history_of(*rows, most=10)
        history.sweep(NOW)
        self.assertEqual((history.started, dict(history.dropped)), (10, {}))
        history.add(start("one-more", NOW), NOW)
        history.sweep(NOW)
        self.assertEqual((history.started, list(history.open)), (7, ["open", "one-more"]))
        self.assertEqual(list(history.dropped.values()), [4])
        history.most = 1
        history.sweep(NOW)
        self.assertEqual((history.started, list(history.open), history.days), (2, ["open", "one-more"], {}))
        history.add(start("later", NOW), NOW)
        history.sweep(NOW)
        self.assertEqual(history.started, 3)

    def test_a_dropped_day_does_not_come_back(self):
        rows = [start("a", NOW - 2 * DAY), end("a", NOW - 2 * DAY), start("b", NOW), end("b", NOW)]
        history = history_of(*rows, most=1)
        history.sweep(NOW)
        history.most = 5
        for row in rows:
            history.add(row, NOW)
        history.sweep(NOW)
        self.assertEqual(list(history.commands), ["b"])

    def test_what_is_read_later_of_a_dropped_day_is_told_too(self):
        history = alarms.History(12)
        for block in range(3):
            for day in (3, 0):
                for number in range(4):
                    name = "c%d-%d-%d" % (block, day, number)
                    history.add(start(name, NOW - day * DAY), NOW)
                    history.add(end(name, NOW - day * DAY + SECOND), NOW)
            history.sweep(NOW)
        self.assertEqual((history.started, dict(history.dropped)), (12, {(NOW - 3 * DAY) // DAY: 12}))

    def test_fourteen_days_are_kept(self):
        rows = []
        for day in range(16):
            rows += [start("c%d" % day, NOW - day * DAY), end("c%d" % day, NOW - day * DAY)]
        history = history_of(*rows, start("open", NOW - 15 * DAY))
        history.sweep(NOW)
        self.assertEqual(sorted(history.commands), sorted(["c%d" % day for day in range(14)] + ["open"]))
        self.assertEqual(dict(history.dropped), {})


def line_of(kind, content, at, **members):
    return json.dumps({"type": kind, "message": {"content": content}, "timestamp": at, "sessionId": "s", **members}) + "\n"


def call(name, at, command="make", **more):
    return line_of("assistant", [{"type": "tool_use", "id": name, "name": "Bash", "input": {"command": command, **more}}], at)


def answer(name, at, text="done", failed=False):
    return line_of("user", [{"type": "tool_result", "tool_use_id": name, "content": text, "is_error": failed}], at)


class Files(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        (self.home / "agents").mkdir()
        self.file = self.home / "agents" / "one.jsonl"
        self.watch = self.new_watch()

    def new_watch(self, **more):
        return alarms.Watch(alarms.Config([str(self.home)], ["lane.sh"]), os.path.join(PROGRAMS, "command-rows"), **more)

    def write(self, text, path=None):
        path = path or self.file
        path.write_text(text, encoding="ascii")
        os.utime(path, (NOW // 1000, NOW // 1000))

    def look(self, after=0):
        return self.watch.look(NOW + after)

    def state(self):
        return {name: tuple(getattr(command, field) for field in command.__slots__)
                for name, command in self.watch.history.commands.items()}

    def test_a_cut_line_that_is_completed_gives_the_same_rows(self):
        first, line = call("a", TIME % (11, 0, 0)), answer("a", TIME % (11, 1, 0), "one\ntwo")
        self.write(first + line)
        self.look()
        whole = self.state()
        self.assertEqual((len(whole), len(self.watch.history.open)), (1, 0))
        for cut in range(len(line)):
            self.watch = self.new_watch()
            self.write(first + line[:cut])
            self.look()
            self.assertEqual(len(self.watch.history.open), 1)
            self.write(first + line)
            self.look()
            self.assertEqual((self.state(), self.watch.rows, self.watch.transcripts.odd), (whole, 2, 0))

    def test_a_shorter_file_is_read_from_the_start(self):
        self.write(call("a", TIME % (11, 0, 0)) + answer("a", TIME % (11, 1, 0)) + call("b", TIME % (11, 2, 0)))
        self.look()
        self.write(call("a", TIME % (11, 0, 0)) + answer("c", TIME % (11, 1, 0)))
        self.look()
        self.assertEqual((self.watch.history.started, sorted(self.watch.history.commands)), (2, ["a", "b", "c"]))
        self.assertEqual(self.watch.rows, 5)

    def test_a_file_with_a_new_inode_is_read_from_the_start(self):
        text = call("a", TIME % (11, 0, 0)) + answer("a", TIME % (11, 1, 0))
        self.write(text)
        self.look()
        other = self.home / "other"
        self.write(call("z", TIME % (11, 0, 0)) + text, other)
        os.replace(other, self.file)
        self.look()
        self.assertEqual((self.watch.history.started, list(self.watch.history.open), self.watch.rows), (2, ["z"], 5))

    def test_only_new_lines_of_changed_files_are_read(self):
        self.write(call("a", TIME % (11, 0, 0)))
        self.look()
        self.look()
        self.assertEqual(self.watch.rows, 1)
        self.write(call("a", TIME % (11, 0, 0)) + answer("a", TIME % (11, 1, 0)))
        self.look()
        self.assertEqual(self.watch.rows, 2)

    def test_two_files_and_a_notice_in_another_one(self):
        notice = ("<task-notification><task-id>b7</task-id><tool-use-id>a</tool-use-id><status>completed</status>"
                  "<summary>\"x\" completed (exit code 0)</summary></task-notification>")
        self.write(json.dumps({"type": "queue-operation", "content": notice, "timestamp": TIME % (11, 30, 0)}) + "\n",
                   self.home / "0.jsonl")
        self.look()
        self.write(call("a", TIME % (11, 0, 0), run_in_background=True) +
                   answer("a", TIME % (11, 0, 1), "Command running in background with ID: b7. Output"))
        lines = self.look(HOUR - 1)
        self.assertEqual((self.watch.history.started, len(self.watch.history.open)), (1, 0))
        self.assertEqual(lines[-1], "look\t2023-11-15T12:59:59Z\t1\t0\t0\t0")
        self.assertIn("kind\tall\t\tbackground\t1\t0\t1800.0\t1800.0\t1800.0", self.look(HOUR))

    def test_a_command_that_moves_after_some_output_runs_on(self):
        self.write(call("a", TIME % (11, 0, 0)) +
                   answer("a", TIME % (11, 2, 0), "one\nCommand did not complete within its 120s timeout and was moved to the background "
                                                  "(ID: b7). Output\nSession cwd remains /a"))
        self.look()
        command = self.watch.history.open["a"]
        self.assertEqual((command.task, command.background()), ("b7", True))

    def test_the_limits_are_worked_out_once_an_hour(self):
        self.write(call("a", TIME % (11, 0, 0)) + answer("a", TIME % (11, 1, 0)))
        self.assertTrue(self.look()[0].startswith("kind\tall\t\tforeground\t1\t"))
        self.assertEqual(len(self.look(HOUR - 1)), 1)
        self.assertEqual(len(self.look(HOUR)), 2)

    def test_a_format_that_changed_is_told(self):
        asked = call("a", TIME % (11, 0, 0), run_in_background=True)
        self.write(asked + answer("a", TIME % (11, 0, 1), "It runs elsewhere now"))
        self.assertTrue(any(line.startswith("note\tcommands were asked") for line in self.look()))
        self.assertTrue(any(line.startswith("note\tcommands were asked") for line in self.look(1)))
        for text, failed in (("Command running in background with ID: b7. Output", False), ("Permission denied", True)):
            self.watch = self.new_watch()
            self.write(asked + answer("a", TIME % (11, 0, 1), text, failed))
            self.assertFalse(any(line.startswith("note") for line in self.look()))

    def test_a_full_history_is_told(self):
        self.watch = self.new_watch(most=1)
        self.write(call("a", "2023-11-13T11:00:00.000Z") + answer("a", "2023-11-13T11:00:01.000Z") + call("b", TIME % (11, 0, 0)))
        self.assertIn("note\tthe history is full: 1 ended commands of 2023-11-13 are dropped", self.look())
        self.assertFalse(any(line.startswith("note") for line in self.look()))

    def test_a_late_command_gets_an_answer_until_it_is_gone(self):
        place = world.World(self)
        text = "make 'MARKERCOMMAND' MARKER=1"
        self.write(call("a", TIME % (11, 0, 0), text) + call("b", TIME % (11, 0, 0), "other") + call("e", TIME % (11, 0, 0)) +
                   answer("e", TIME % (11, 0, 1)))
        self.watch.processes = place.source
        place.group("one")
        place.group("two")
        place.shell(10, text, start=NOW - HOUR)
        place.process(11, ["/bin/MARKERNAME", "MARKERARGUMENT"], parent=10)
        place.shell(12, "other", start=NOW - HOUR, group="two")
        (place.proc / "10" / "environ").write_text("MARKERSECRET=1\0CLAUDE_CODE_SESSION_ID=s\0MARKERLAST=1\0")
        seen = []
        for second in (0, 60):
            seen.append(self.look(second * SECOND))
        self.assertEqual([line.split("\t")[-3:] for line in seen[-1] if line.startswith("late")], [["b", "", "stuck"], ["a", "", "stuck"]])
        place.end(10)
        place.end(11)
        place.drop_group("one")
        for second in (90, 120):
            seen.append(self.look(second * SECOND))
        self.assertEqual([line.split("\t")[-3:] for line in seen[-2] if line.startswith("late")][1],
                         ["a", "", "cannot tell: not seen at this look"])
        self.assertEqual([line.split("\t")[-3] for line in seen[-1] if line.startswith("late")], ["b"])
        place.shell(12, "not known", group="two")
        seen.append(self.look(150 * SECOND))
        self.assertTrue(any(line.startswith("note\tprocesses not recognised") for line in seen[-1]))
        self.assertNotIn("MARKER", "\n".join(line for lines in seen for line in lines))

    def test_a_program_that_fails_ends_the_run(self):
        self.write(call("a", TIME % (11, 0, 0)))
        for program in ("/bin/false", "/nonexistent"):
            watch = alarms.Watch(alarms.Config([str(self.home)], []), program)
            with self.assertRaises(alarms.Stop) as caught:
                watch.look(NOW)
            self.assertEqual(caught.exception.code, alarms.OUTPUT)


class Settings(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.config = self.home / "alarms.conf"

    def run_with(self, text, *arguments):
        self.config.write_text(text.replace("HOME", str(self.home)), encoding="utf-8")
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = alarms.main([str(self.config), PROGRAMS, *arguments])
        return code, out.getvalue(), err.getvalue()

    def test_one_look(self):
        code, out, err = self.run_with("# invented\n\nclaude HOME\npass lane.sh\ngroups /sys/fs/cgroup/invented\n", "--once")
        self.assertEqual((code, err), (alarms.DONE, ""))
        self.assertRegex(out, r"\Alook\t\S+Z\t0\t0\t0\t0\n\Z")

    def test_a_wrong_configuration_is_refused(self):
        for text, line in (("claude HOME/none\n", "line 1"), ("claude HOME\npass a/b\n", "line 2"), ("other HOME\n", "line 1"),
                           ("", "names no folder"), ("claude HOME\n" + "pass a\n" * 17, "line 18"),
                           ("claude HOME\ngroups HOME\n", "line 2"),
                           ("claude HOME\n" + "groups /sys/fs/cgroup/a\n" * 2, "line 3")):
            code, out, err = self.run_with(text, "--once")
            self.assertEqual((code, out), (alarms.CONFIG, ""))
            self.assertIn(line, err)
        self.assertEqual(self.run_with("claude HOME\n", "--twice")[0], alarms.USAGE)


if __name__ == "__main__":
    unittest.main()
