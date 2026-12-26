import os
import pathlib
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import world

import processes
from command_answer import Answers
from world import MINUTE, NOW, opened

BUILD = "make 'all of it' | tee log"


class Invented(unittest.TestCase):
    def setUp(self):
        self.world = world.World(self)
        self.answers = Answers()
        self.commands = {"c": opened(BUILD)}
        self.strange = False

    def look(self, second, source=None):
        self.world.at = second * 1000
        sights, self.strange = (source or self.world.source).look(self.commands, list(self.commands))
        return self.answers.look(sights)

    def minute(self, used=0, group="one"):
        """The answer for the command after a minute in which the group used so many seconds."""
        self.answers = Answers()
        self.look(0)
        self.world.group(group, int(used * 1000000))
        return self.look(60)["c"]

    def idle(self, **more):
        self.world.group("one")
        self.world.shell(10, BUILD, **more)


class Finding(Invented):
    def test_an_idle_shell_is_stuck_and_one_with_work_is_not(self):
        self.idle()
        self.assertEqual(self.minute(0), "stuck")
        self.idle(state="R")
        self.assertEqual(self.minute(0), "cannot tell: little work")
        self.assertEqual(self.minute(12), "working slowly")

    def test_a_process_that_started_three_minutes_later_is_found(self):
        for minutes in (3, -3):
            self.idle(start=self.commands["c"].start + minutes * MINUTE)
            self.assertEqual(self.minute(), "stuck")

    def test_a_command_without_a_process_is_gone_not_stuck(self):
        later = self.commands["c"].start + MINUTE
        self.commands["other"] = opened("other", later)
        self.world.group("one")
        self.world.shell(10, "other", start=later)
        self.assertEqual(self.look(0)["c"], "cannot tell: not seen at this look")
        self.assertEqual(self.look(30), {"c": "gone", "other": "cannot tell: watched for less than a minute"})

    def test_a_younger_group_of_the_session_that_fits_nothing_keeps_it(self):
        self.commands["other"] = opened("other")
        self.world.group("one")
        self.world.shell(10, "other")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start + 10)
        self.look(0)
        self.assertEqual(self.look(30)["c"], "cannot tell: no process found")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start - 10)
        self.assertEqual(self.look(60)["c"], "gone")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start + 10, session="t")
        self.assertEqual(self.look(90)["c"], "gone")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start + 10, parent=1)
        self.assertEqual(self.look(120)["c"], "gone")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start + 10, parent=10)
        self.assertEqual(self.look(150)["c"], "gone")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start + 10)
        self.world.shell(11, "not in the transcript yet", group="two", start=self.commands["c"].start + 10)
        self.assertEqual(self.look(165)["c"], "gone")
        self.world.process(11, ["/bin/vim"], group="two", start=self.commands["c"].start + 10, parent=10)
        self.world.shell(10, "other", session="t")
        self.commands["other"] = opened("other", session="t")
        self.assertEqual(self.look(180)["c"], "cannot tell: no process found")

    def test_a_process_that_does_not_show_its_session_keeps_it(self):
        self.commands["other"] = opened("other")
        self.world.group("one")
        self.world.shell(10, "other")
        self.world.process(11, ["/bin/sudo"], group="two", start=self.commands["c"].start + 10)
        os.unlink(self.world.proc / "11" / "environ")
        self.look(0)
        self.assertEqual(self.look(30)["c"], "cannot tell: no process found")

    def test_the_session_must_be_the_same(self):
        self.commands["other"] = opened("other")
        self.world.shell(11, "other", group="two")
        self.idle(session="t")
        self.look(0)
        self.assertEqual(self.look(30)["c"], "gone")

    def test_shells_that_fit_nothing_are_not_recognised(self):
        self.world.shell(10, "something else")
        self.look(0)
        self.assertEqual((self.look(30)["c"], self.strange), ("cannot tell: processes not recognised", True))
        self.world.end(10)
        self.look(60)
        self.assertEqual((self.look(90)["c"], self.strange), ("gone", False))

    def test_processes_that_cannot_be_read_say_nothing(self):
        for source in (processes.Processes(None), processes.Processes(str(self.world.root / "agents"), str(self.world.home / "none"))):
            self.look(0, source)
            self.assertEqual(self.look(30, source)["c"], "cannot tell: processes cannot be read")

    def test_a_text_that_is_not_known_fits_nothing(self):
        self.idle()
        self.commands["lost"] = processes.Open("s", NOW, 0, "")
        self.look(0)
        self.assertEqual(self.look(30)["lost"], "cannot tell: its text is not known")

    def test_of_two_equal_commands_time_decides_only_when_it_is_clear(self):
        start = self.commands["c"].start
        for apart, answers in ((MINUTE, ["cannot tell: two commands fit"] * 2), (MINUTE + 1, ["stuck", "gone"])):
            self.commands["again"] = opened(BUILD, start + apart)
            self.idle(start=start)
            self.look(0)
            self.assertEqual(list(self.look(60).values()), answers)

    def test_of_two_groups_time_decides_only_when_it_is_clear(self):
        start = self.commands["c"].start
        self.world.group("two", 1)
        for apart, answer in ((MINUTE, "cannot tell: two processes fit"), (MINUTE + 1000, "stuck")):
            self.world.shell(11, BUILD, group="two", start=start + apart)
            self.idle(start=start)
            self.assertEqual(self.minute(), answer)

    def test_a_group_with_a_second_command_cannot_tell(self):
        self.idle()
        self.commands["other"] = opened("other")
        self.world.shell(11, "other")
        self.assertEqual(self.minute(), "cannot tell: two commands fit")

    def test_a_shell_outside_of_the_groups_cannot_tell(self):
        self.idle(group="/session")
        self.assertEqual(self.minute(), "cannot tell: it has no control group of its own")

    def test_a_process_with_an_odd_name_hides_no_other_one(self):
        """The kernel writes the name as it is, also a line end."""
        self.idle()
        for name in ("a\nb", "a) S 1 (b\n", "a\x0bb\x0c\x1c\x1d\x1e\x85\u2028", "", ")"):
            with self.subTest(name=name):
                self.world.process(11, ["/bin/cc"], name=name, parent=10, group="two\x0bx")
                self.world.group("two\x0bx")
                self.assertEqual(self.minute(60, "two\x0bx"), "working slowly")

    def test_a_process_that_cannot_be_understood_is_left_out(self):
        self.idle()
        self.world.process(11, ["/bin/cc"], group="two")
        for text in ("", "11 (cc", "11 (cc) S 2", "11 (cc) S 2 %s soon 0\n" % " ".join("0" * 17)):
            with self.subTest(text=text):
                (self.world.proc / "11" / "stat").write_text(text)
                self.assertEqual(self.minute(), "stuck")

    def test_a_folder_below_the_group_belongs_to_it(self):
        self.idle(group="one/inner")
        self.assertEqual(self.minute(), "stuck")


class Reasons(Invented):
    def test_a_child_in_a_second_group_is_work(self):
        self.idle()
        self.world.process(11, ["/bin/slot"], name="slot", parent=10)
        self.world.process(12, ["/bin/cc"], name="cc) x (", parent=11, group="two")
        self.world.group("two")
        self.assertEqual(self.minute(60, "two"), "working slowly")

    def test_a_group_that_vanishes_between_two_readings_cannot_tell(self):
        self.idle()
        self.world.process(11, ["/bin/cc"], parent=10, group="two")
        self.world.group("two", 900000000)
        self.look(0)
        self.world.drop_group("two")
        self.assertEqual(self.look(30)["c"], "cannot tell: a control group vanished")
        self.world.group("two", 900000000)
        self.look(60)
        self.world.end(11)
        self.assertEqual(self.look(120)["c"], "cannot tell: a control group vanished")

    def test_a_program_that_works_elsewhere_cannot_tell(self):
        self.idle()
        for args in (["/usr/bin/ssh", "host"], ["claude"], ["node", "/x/bin/opencode"]):
            self.world.process(11, args, parent=10)
            self.assertEqual(self.minute(), "cannot tell: elsewhere")
        for args in (["/bin/less", "ssh"], ["/bin/sshx"]):
            self.world.process(11, args, parent=10)
            self.assertEqual(self.minute(), "stuck")

    def test_an_established_connection_cannot_tell(self):
        self.idle()
        for number in range(8):
            (self.world.proc / "10" / "fd" / str(number)).write_text("closed meanwhile")
        self.idle(files=((40, "pipe:[1]"), (41, "socket:[701]")))
        for states, answer in ((("01", "0A"), "stuck"), (("0A", "01"), "cannot tell: elsewhere")):
            self.world.sockets(*states)
            self.assertEqual(self.minute(), answer)

    def test_a_lock_the_disk_and_a_sleep_are_told(self):
        self.idle()
        self.world.locks("1: FLOCK  ADVISORY  WRITE 10 08:01:5 0 EOF\n")
        self.assertEqual(self.minute(), "stuck")
        self.world.locks("1: FLOCK  ADVISORY  WRITE 9 08:01:5 0 EOF\n1: -> FLOCK  ADVISORY  WRITE 10 08:01:5 0 EOF\n")
        self.assertEqual(self.minute(), "waiting: lock")
        self.world.locks("")
        self.world.process(11, ["/bin/cp"], parent=10, state="D")
        self.assertEqual(self.minute(), "waiting: disk")
        self.world.process(11, ["/bin/sleep", "9"], parent=10)
        self.assertEqual(self.minute(), "waiting: sleep")
        self.world.process(11, ["/bin/sleep", "9"], parent=10, state="Z")
        self.assertEqual(self.minute(), "stuck")

    def test_an_output_file_that_grows_is_work(self):
        log = self.world.home / "log"
        for number, answer in ((1, "working slowly"), (2, "working slowly"), (5, "stuck")):
            log.write_text("one")
            self.answers = Answers()
            self.idle()
            self.world.process(11, ["/bin/cc"], parent=10, files=((number, log),))
            self.look(0)
            log.write_text("one two")
            self.assertEqual(self.look(60)["c"], answer)
            self.world.end(11)
            os.rename(self.world.home / "ended-11", self.world.home / ("old-%d" % number))


class Real(unittest.TestCase):
    """The kernel's own /proc and control groups. Needs a user session of systemd, which gives a group."""

    def test_a_real_shell_on_a_pipe_nobody_writes_is_stuck(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        pipe = pathlib.Path(folder.name) / "pipe"
        os.mkfifo(pipe)
        text = "read line < '%s'" % pipe
        unit = "alarms-test-%d.scope" % os.getpid()
        command = ["systemd-run", "--user", "--scope", "--quiet", "--unit", unit, "/bin/bash", "-c", text + " && pwd"]
        try:
            shell = subprocess.Popen(command, env=dict(os.environ, CLAUDE_CODE_SESSION_ID="invented"), stderr=subprocess.DEVNULL)
        except OSError:
            self.skipTest("no systemd-run")
        self.addCleanup(shell.wait)
        self.addCleanup(shell.kill)
        time.sleep(1)
        path = pathlib.Path("/proc/%d/cgroup" % shell.pid).read_text().strip().partition("::")[2] if shell.poll() is None else ""
        if not path.endswith(unit):
            self.skipTest("no control group for a test")
        source, answers = processes.Processes(os.path.dirname("/sys/fs/cgroup" + path)), Answers()
        commands = {"c": opened(text, int(time.time() * 1000), "invented")}
        for at in (0, MINUTE):
            source.clock = lambda at=at: at
            answer = answers.look(source.look(commands, ["c"])[0])
        print("a real shell that reads from a pipe nobody writes to: " + answer["c"])
        self.assertEqual(answer["c"], "stuck")

    def test_the_clock_is_one_that_nobody_sets(self):
        self.assertLess(abs(processes.Processes(None).clock() - time.monotonic() * 1000), MINUTE)

    def test_a_real_process_with_a_line_end_in_its_name_is_read(self):
        program = "open('/proc/self/comm', 'w').write('a\\nb'); print(flush=True); input()"
        with subprocess.Popen([sys.executable, "-I", "-c", program], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as child:
            child.stdout.readline()
            table = processes.Processes("/sys/fs/cgroup/none").processes()
            child.stdin.write(b"\n")
        self.assertEqual((table[str(child.pid)].name, table[str(child.pid)].parent), ("a\nb", str(os.getpid())))
        self.assertLess(abs(table[str(child.pid)].began - time.time() * 1000), MINUTE)


if __name__ == "__main__":
    unittest.main()
