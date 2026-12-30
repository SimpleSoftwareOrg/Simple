#!/usr/bin/env python3
"""machinewatch on invented processes, folders and machines, with a clock of its own."""

import fcntl
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "machinewatch"
NOW = 1_800_000_000
UPTIME = 1_000_000
TICKS = os.sysconf("SC_CLK_TCK")


class MachinewatchTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="machinewatch-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.proc = self.room / "proc"
        self.proc.mkdir()
        (self.proc / "uptime").write_text(f"{UPTIME}.00 0.00\n", encoding="ascii")
        self.state = self.room / "state"

    def process(self, pid, words, age=10, spent=0, short=None):
        folder = self.proc / str(pid)
        (folder / "fd").mkdir(parents=True)
        fields = ["S"] + ["0"] * 40
        fields[11], fields[19] = str(int(spent * TICKS)), str(int((UPTIME - age) * TICKS))
        (folder / "stat").write_text(f"{pid} ({short or os.path.basename(words[0])[:15]}) {' '.join(fields)}\n", encoding="utf-8")
        (folder / "cmdline").write_bytes(b"".join(word.encode() + b"\0" for word in words))
        return folder

    def run_tool(self, command, settings, now=NOW, **more):
        path = self.room / f"settings-{command}"
        path.write_text(settings, encoding="utf-8")
        environment = {**os.environ, "MACHINEWATCH_NOW": str(now), "MACHINEWATCH_PROC": str(self.proc), **more}
        return subprocess.run([sys.executable, "-I", "-B", str(TOOL), command, str(path)], capture_output=True, text=True, timeout=60, env=environment, check=False)

    def look(self, rules, now=NOW):
        ran = self.run_tool("look", f"state {self.state}\n{rules}\n", now)
        self.assertEqual((ran.returncode, ran.stderr), (0, ""))
        lines = (self.state / "now").read_text(encoding="utf-8").splitlines()
        self.assertEqual(lines[0], f"look-1\tmachinewatch\t{now * 1000}\t{len(lines) - 1}")
        return [line.split("\t") for line in lines[1:]]

    def kinds(self, rules, now=NOW):
        return [(row[1], row[2]) for row in self.look(rules, now)]

    def test_a_calm_machine_has_an_empty_list(self):
        self.process(5, ["/bin/sleep", "9"])
        self.assertEqual(self.look(f"floor {self.room} 0\nheld 1\nlate sleep 60\nspent 60\nask fine true"), [])

    def test_a_disk_below_its_floor(self):
        rows = self.look(f"floor {self.room} 1000000")
        self.assertEqual(rows[0][1:3], ["disk-low", str(self.room)[:64]])
        self.assertIn("the floor is 1000000 GB", rows[0][7])

    def test_a_folder_that_is_gone_is_not_a_good_disk(self):
        self.assertEqual(self.kinds("floor /nowhere/at/all 1"), [("disk-unknown", "/nowhere/at/all")])

    def test_a_deleted_file_that_is_still_held_counts_once(self):
        first, second = self.process(5, ["/bin/writer"]), self.process(6, ["/bin/other"])
        gone, still = self.room / "gone (deleted)", self.room / "still-there"
        for file in (gone, still):
            file.write_bytes(b"x" * 3_000_000)
        for folder in (first, second):
            (folder / "fd" / "3").symlink_to(gone)
            (folder / "fd" / "4").symlink_to(still)
            (folder / "fd" / "5").symlink_to("/memfd:x (deleted)")
        rows = self.look("held 0.002")
        self.assertEqual([row[1] for row in rows], ["deleted-file"])
        self.assertIn("0.0 GB, freed when process ", rows[0][7])
        self.assertEqual(self.look("held 0.1"), [])

    def test_a_command_past_its_limit_is_named_without_its_words(self):
        self.process(5, ["/usr/bin/clang", "--token=abc"], age=1900)
        self.process(6, ["/usr/bin/clang"], age=1700)
        rows = self.look("late clang 1800")
        self.assertEqual([row[1:3] for row in rows], [["command-long", "clang 5"]])
        self.assertNotIn("abc", "".join(rows[0]))
        self.assertIn("open for 31 min 40 s, the limit is 30 min 0 s", rows[0][7])

    def test_a_script_is_known_by_its_own_name(self):
        self.process(5, ["/usr/bin/python3", "-I", "/srv/slow.py", "x"], age=100)
        self.assertEqual(self.kinds("late slow.py 60"), [("command-long", "slow.py 5")])

    def test_the_words_behind_a_script_are_no_names(self):
        self.process(5, ["/bin/bash", "build.sh", "clang"], age=100, spent=99)
        self.assertEqual(self.kinds("late clang 60\nspent 60\nfine clang"), [("command-busy", "bash 5")])

    def test_much_processor_time_is_told_but_not_of_fine_programs(self):
        self.process(5, ["/bin/loop"], spent=7300)
        self.process(6, ["/bin/server"], spent=9999)
        self.assertEqual(self.kinds("spent 7200\nfine server"), [("command-busy", "loop 5")])

    def test_a_check_that_says_no_or_cannot_run(self):
        rows = self.look("ask good true\nask bad sh -c 'echo too old; exit 1'\nask gone /nowhere/program")
        self.assertEqual([(row[2], row[7]) for row in rows], [("bad", "too old"), ("gone", "does not start: No such file or directory")])

    def test_the_list_of_another_watcher_is_taken_over(self):
        other = self.room / "other"
        other.write_text("look-1\thwwarn\t5\t1\nalarm-1\tdisk-fills\tone disk 0\t7\t9\t\tA disk fills\tsoon\n", encoding="utf-8")
        self.assertEqual(self.look(f"look cat {other}"), [["alarm-1", "disk-fills", "one disk 0", "7", "9", "", "A disk fills", "soon"]])

    def test_a_watcher_that_fails_or_gives_a_cut_list_is_an_alarm(self):
        cut = self.room / "cut"
        for text in ("look-1\thwwarn\t5\t\n", "look-1\thwwarn\t5\t2\nalarm-1\tdisk-fills\tone\t7\t\t\tA\t\n", "", "look-1\thwwarn\t5\t0"):
            cut.write_text(text, encoding="utf-8")
            self.assertEqual(self.kinds(f"look cat {cut}"), [("watcher-fails", "cat")])
        self.assertEqual(self.kinds("look false"), [("watcher-fails", "false")])

    def test_the_begin_of_an_alarm_stays(self):
        self.process(5, ["/bin/slow"], age=100)
        self.look("late slow 60")
        self.assertEqual(self.look("late slow 60", NOW + 500)[0][3], str(NOW * 1000))

    def test_every_alarm_is_listed_and_too_many_are_said(self):
        for pid in range(1, 301):
            self.process(pid, ["/bin/slow"], age=100)
        rows = self.look("late slow 60")
        self.assertEqual((len(rows), rows[255][1]), (256, "too-many"))
        self.assertEqual(len({row[2] for row in rows}), 256)

    def test_no_word_of_a_command_gets_into_an_alarm(self):
        self.process(5, ["/bin/bash", "-c", "TOKEN=hunter2 ./serve"], age=100, spent=99)
        self.process(6, ["nodetool", "-pw", "hunter3", "repair"], age=100, spent=99)
        self.process(7, ["/usr/bin/python3", "/srv/hunter4"], spent=99)
        rows = self.look("late bash 60\nspent 60")
        self.assertEqual(sorted(row[2] for row in rows), ["bash 5", "nodetool 6", "python3 7"])
        self.assertNotIn("hunter", str(rows))

    def test_a_check_that_does_not_end_is_ended_with_its_children(self):
        child = self.room / "child"
        rows = self.look(f"answer 1\nask slow sh -c 'sleep 50 & echo $! > {child}; wait'")
        self.assertEqual(rows[0][7], "no answer within 1 seconds")
        state = pathlib.Path("/proc") / child.read_text(encoding="ascii").strip() / "stat"
        self.assertTrue(not state.exists() or ") Z " in state.read_text(encoding="ascii"))

    def test_nobody_asks(self):
        rules = "asked 600"
        self.assertEqual(self.kinds(rules), [])
        self.assertEqual(self.kinds(rules, NOW + 700), [("nobody-asks", "gather")])
        self.assertEqual(self.run_tool("tell", f"state {self.state}\n").returncode, 0)
        os.utime(self.state / "asked", (NOW, NOW))
        self.assertEqual(self.kinds(rules, NOW + 500), [])
        self.assertEqual(self.kinds(rules, NOW + 700), [("nobody-asks", "gather")])

    def test_more_rules_from_a_second_file_that_may_be_missing(self):
        self.process(5, ["/bin/slow"], age=100)
        self.assertEqual(self.kinds("also extra"), [])
        (self.room / "extra").write_text("late slow 60\n", encoding="utf-8")
        self.assertEqual(self.kinds("also extra"), [("command-long", "slow 5")])

    def test_wrong_settings_are_refused(self):
        for text in ("floor /\n", "state x y\n", "unknown 5\n", "", f"state {self.state}\nask name\n"):
            self.assertEqual(self.run_tool("look", text).returncode, 2, text)

    # ---- all machines together

    def told(self, name, at_s, *alarms):
        rows = "".join(f"alarm-1\t{kind}\t{subject}\t1\t\t\tA title\t\n" for kind, subject in alarms)
        (self.room / name).write_text(f"look-1\tmachinewatch\t{at_s * 1000}\t{len(alarms)}\n{rows}", encoding="utf-8")

    def gather(self, now, *names, rules=""):
        rules += f"state {self.state}\nlog {self.room}/log\n" + "".join(f"from {name} cat {self.room}/{name}\n" for name in names or ("one",))
        ran = self.run_tool("gather", rules, now)
        self.assertEqual((ran.returncode, ran.stderr), (0, ""))
        log = self.room / "log"
        lines = [line.split("\t") for line in log.read_text(encoding="utf-8").splitlines()]
        log.write_text("", encoding="utf-8")
        return [line[1:5] for line in lines]

    def test_an_alarm_is_told_once_and_its_end_once(self):
        self.told("one", NOW, ("disk-low", "/"))
        self.assertEqual(self.gather(NOW), [["one", "open", "disk-low", "/"]])
        self.assertEqual(self.gather(NOW + 60), [])
        self.told("one", NOW + 120)
        self.assertEqual(self.gather(NOW + 120), [["one", "over", "disk-low", "/"]])
        self.assertEqual(self.gather(NOW + 180), [])

    def test_an_alarm_that_comes_and_goes_is_told_again_only_after_half_an_hour(self):
        for minute, lines in ((0, 1), (2, 0), (31, 1)):
            now = NOW + 60 * minute
            self.told("one", now, ("disk-low", "/"))
            self.assertEqual(len(self.gather(now)), lines, minute)
            self.told("one", now)
            self.gather(now)

    def test_a_machine_that_is_silent_for_ten_minutes_is_told_once(self):
        self.told("one", NOW)
        self.gather(NOW)
        self.assertEqual(self.gather(NOW + 590), [])
        self.assertEqual(self.gather(NOW + 610), [["one", "open", "machine-silent", "one"]])
        self.assertEqual(self.gather(NOW + 700), [])
        self.told("one", NOW + 800)
        self.assertEqual(self.gather(NOW + 800), [["one", "over", "machine-silent", "one"]])

    def test_a_wrong_clock_does_not_hide_silence(self):
        for hours in (24, -24):
            self.told("one", NOW + hours * 3600)
            start = NOW + hours
            self.gather(start)
            self.assertEqual(self.gather(start + 500), [])
            self.assertEqual(self.gather(start + 700), [["one", "open", "machine-silent", "one"]])
            self.told("one", NOW + hours * 3600 + 5)
            self.assertEqual(len(self.gather(start + 800)), 1)
            (self.state / "told").unlink()

    def test_the_limits_can_be_set(self):
        self.told("one", NOW)
        self.gather(NOW)
        self.assertEqual(len(self.gather(NOW + 90, rules="silent 60\nquiet 60\n")), 1)
        self.told("one", NOW + 91)
        self.gather(NOW + 91)
        self.assertEqual(len(self.gather(NOW + 170, rules="silent 60\nquiet 60\n")), 1)

    def test_one_bad_list_does_not_hide_the_others(self):
        (self.room / "one").write_text("look-1\tw\t5\t\n", encoding="utf-8")
        self.told("two", NOW, ("disk-low", "/"))
        self.assertEqual(self.gather(NOW, "one", "two"), [["two", "open", "disk-low", "/"]])

    def test_after_a_list_that_is_too_long_nothing_is_over(self):
        self.told("one", NOW, ("disk-low", "/"))
        self.gather(NOW)
        self.told("one", NOW + 60, ("too-many", "machinewatch"))
        self.assertEqual(self.gather(NOW + 60), [["one", "open", "too-many", "machinewatch"]])

    def test_no_line_is_written_when_the_memory_cannot_be(self):
        self.told("one", NOW, ("disk-low", "/"))
        (self.state / "told.next").mkdir(parents=True)
        rules = f"state {self.state}\nlog {self.room}/log\nfrom one cat {self.room}/one\n"
        self.assertEqual(self.run_tool("gather", rules).returncode, 2)
        self.assertFalse((self.room / "log").exists())
        (self.state / "told.next").rmdir()
        self.assertEqual(len(self.gather(NOW)), 1)

    def test_a_half_line_of_a_killed_run_is_left_alone(self):
        self.told("one", NOW, ("disk-low", "/"))
        (self.room / "log").write_text("2027-", encoding="utf-8")
        self.assertEqual(self.gather(NOW), [[], ["one", "open", "disk-low", "/"]])

    def test_lines_that_do_not_fit_leave_nothing_behind(self):
        self.told("one", NOW, *(("disk-low", f"/{number}") for number in range(100)))
        log = self.room / "log"
        log.write_text("x" * 99 + "\n", encoding="utf-8")
        rules = self.room / "small"
        rules.write_text(f"state {self.state}\nlog {log}\nfrom one cat {self.room}/one\n", encoding="utf-8")
        # the tables stay below this size, the lines do not
        ran = subprocess.run(["bash", "-c", f"trap '' XFSZ; ulimit -f 4; exec {sys.executable} -I -B {TOOL} gather {rules}"],
                             capture_output=True, text=True, timeout=60, env={**os.environ, "MACHINEWATCH_NOW": str(NOW)}, check=False)
        self.assertEqual((ran.returncode, log.stat().st_size), (2, 100), ran.stderr)

    def test_a_list_that_stays_the_same_ends_nothing(self):
        self.told("one", NOW, ("disk-low", "/"))
        self.gather(NOW)
        self.told("one", NOW)
        self.assertEqual(self.gather(NOW + 700), [["one", "open", "machine-silent", "one"]])

    def test_two_at_once(self):
        self.told("one", NOW)
        self.gather(NOW)
        with open(self.state / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            rules = f"state {self.state}\nlog {self.room}/log\nfrom one cat {self.room}/one\n"
            self.assertEqual(self.run_tool("gather", rules).returncode, 3)

    def test_a_machine_that_never_answered_is_silent_too(self):
        self.told("two", NOW)
        self.assertEqual(self.gather(NOW, "one", "two"), [])
        self.told("two", NOW + 610)
        self.assertEqual(self.gather(NOW + 610, "one", "two"), [["one", "open", "machine-silent", "one"]])

    def test_the_alarms_of_a_silent_machine_are_not_over(self):
        self.told("one", NOW, ("disk-low", "/"))
        self.gather(NOW)
        (self.room / "one").unlink()
        self.assertEqual(self.gather(NOW + 60), [])
        self.assertEqual(self.gather(NOW + 700), [["one", "open", "machine-silent", "one"]])

    def test_gather_needs_a_log_and_a_machine(self):
        self.assertEqual(self.run_tool("gather", f"state {self.state}\nlog {self.room}/log\n").returncode, 2)


if __name__ == "__main__":
    unittest.main()
