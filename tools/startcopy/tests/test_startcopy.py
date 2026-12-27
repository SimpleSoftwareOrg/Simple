#!/usr/bin/env python3
"""startcopy with an invented program. A stand-in makes the box where a user may not make namespaces; the tests of the box itself need a real one."""

import fcntl
import hashlib
import os
import pathlib
import signal
import subprocess
import sys
import tempfile
import time
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "startcopy"
OLD = b"first\nsecond\n"
BLOB = hashlib.sha256(b"one").hexdigest()
PROGRAM = """import os, pathlib, signal, socket, sys, time
state = pathlib.Path("state").resolve()
def end(*_):
    with open(state / "events.raw", "ab") as events:
        events.write(b"ended\\n")
    sys.exit({code})
signal.signal(signal.SIGTERM, end)
{more}
seen = ["events " + str(len((state / "events.raw").read_bytes())), "blobs " + str(len(list((state / "blobs").iterdir()))),
        "secret " + str(len((state / "login").read_text().strip())), "home " + str(os.path.exists("/home") or os.path.exists("/run") or os.path.exists("/etc")),
        "names " + " ".join(sorted(os.environ)), "others " + str(len([one for one in os.listdir("/proc") if one.isdigit()]) > 6),
        "ways " + " ".join(name for _, name in socket.if_nameindex())]
(state / "answer.new").write_text("\\n".join(seen) + "\\n")
(state / "answer.new").rename(state / "answer")
while True:
    time.sleep(0.05)
"""
STAND_IN = """#!{python} -IB
import importlib.machinery, importlib.util, os, sys
os.chdir(sys.argv[-1] + "/work")
loader = importlib.machinery.SourceFileLoader("startcopy", "startcopy")
tool = importlib.util.module_from_spec(importlib.util.spec_from_loader("startcopy", loader))
loader.exec_module(tool)
tool.closed = lambda: ""
sys.exit(tool.inside())
"""
PROVE = """import pathlib, sys
events = (pathlib.Path(sys.argv[1]) / "events.raw").read_bytes()
if b"broken" in events:
    sys.exit("torn")
print(f"records={events.count(bytes([10]))} skipped={events.count(b'newer')} digest={len(events):016x}")
"""


def real_box():
    return subprocess.run(["unshare", "--user", "--map-root-user", "--net", "true"], capture_output=True, check=False).returncode == 0


class Room(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="startcopy-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.copy, self.bin = self.room / "copy", self.room / "bin"
        (self.copy / "blobs").mkdir(parents=True)
        self.bin.mkdir()
        (self.copy / "blobs" / BLOB).write_text("one", encoding="utf-8")
        self.state(OLD, b"an unfinished end")
        self.program()
        (self.room / "prove").write_text(PROVE, encoding="utf-8")

    def state(self, events, rest=b"", digest=None, blobs=1):
        (self.copy / "events.raw").write_bytes(events + rest)
        (self.copy / "whole").write_text(str(len(events)), encoding="ascii")
        digest = digest or format(len(events), "016x")
        said = f"ok good=2026-01-01T00:00:00Z events=1 blobs={blobs} new_blobs=0 held=2 proof=same skipped=0 digest={digest}\n"
        (self.copy / "STATUS").write_text(said, encoding="utf-8")

    def program(self, more="", code=0):
        (self.room / "program").write_text(PROGRAM.format(more=more, code=code), encoding="utf-8")

    def words(self, want="^events ", without="", more="", seconds=20, start="/usr/bin/python3 program"):
        rules = {"copy": self.copy, "room": self.room / "trials", "record": self.room / "record", "bring": self.room / "program",
                 "write": "state/login {secret}", "start": start, "ask": "cat state/answer", "want": f"'{want}'", "prove": f"{sys.executable} -I {self.room}/prove", "seconds": seconds}
        settings = self.room / "settings"
        settings.write_text("".join(f"{name} {value}\n" for name, value in rules.items() if name != without) + more, encoding="utf-8")
        return [sys.executable, "-I", "-B", str(TOOL), str(settings)]

    def environment(self):
        return {**os.environ, "PATH": f"{self.bin}:{os.environ['PATH']}", "MY_LOGIN": "x"}

    def run_tool(self, **more):
        ran = subprocess.run(self.words(**more), capture_output=True, text=True, timeout=120, env=self.environment(), check=False)
        self.assertFalse((self.room / "trials" / "startcopy.trial").exists(), "a trial leaves nothing")
        return ran

    def begin(self):
        ran = subprocess.Popen(self.words(), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=self.environment())
        self.addCleanup(ran.communicate)
        self.addCleanup(ran.kill)
        return ran

    def wait_for(self, what, words):
        until = time.monotonic() + 20
        while not what():
            self.assertLess(time.monotonic(), until, words)
            time.sleep(0.02)

    def stand_in(self, text):
        (self.bin / "unshare").write_text(text, encoding="utf-8")
        (self.bin / "unshare").chmod(0o755)

    def assert_fails(self, words, **more):
        ran = self.run_tool(**more)
        self.assertEqual((ran.returncode, ran.stdout[:5]), (1, "FAIL "), ran.stdout + ran.stderr)
        self.assertIn(words, ran.stdout)


class TrialTest(Room):
    def setUp(self):
        super().setUp()
        self.stand_in(STAND_IN.replace("{python}", sys.executable))

    def test_the_program_starts_from_the_whole_copy_and_the_copy_stays_as_it_is(self):
        before = {path: path.read_bytes() for path in self.copy.rglob("*") if path.is_file()}
        ran = self.run_tool(want=f"^events {len(OLD)}$|^blobs 1$|^secret 64$")
        self.assertEqual((ran.returncode, ran.stderr), (0, ""), ran.stdout)
        said = r"^ok at=\S+Z good=2026-01-01T00:00:00Z events=13 new=6 blobs=1 held=2 digest=000000000000000d ready_ms=\d+ lines=3 seconds=\d+\n$"
        self.assertRegex(ran.stdout, said)
        self.assertEqual((self.room / "record").read_text(encoding="utf-8"), ran.stdout)
        self.assertEqual({path: path.read_bytes() for path in self.copy.rglob("*") if path.is_file() and path.name != "lock"}, before)

    def test_a_program_that_does_not_come_up_fails_with_its_last_words(self):
        self.program(more="sys.exit('cannot read event 7')")
        self.assert_fails("cannot read event 7")

    def test_a_wrong_answer_fails(self):
        self.assert_fails("no wanted answer in 2 s: ", want="^run 1", seconds=2)

    def test_a_bad_end_fails(self):
        self.program(code=3)
        self.assert_fails("ended with 3")

    def test_changed_old_events_are_seen(self):
        self.program(more="(state / 'events.raw').write_bytes(b'FIRST' + (state / 'events.raw').read_bytes()[5:])")
        self.assert_fails("changed old events")

    def test_events_that_nobody_can_open_afterwards_are_seen(self):
        for word in ("broken", "newer"):
            with self.subTest(word):
                self.program(more=f"open(state / 'events.raw', 'ab').write(b'{word}')")
                self.assert_fails("cannot be opened")

    def test_a_copy_that_is_not_what_it_says_is_not_started(self):
        self.state(OLD, digest="00000000000000ff")
        self.assert_fails("its STATUS says 00000000000000ff")
        self.state(OLD)
        (self.copy / "whole").write_text("9000", encoding="ascii")
        self.assert_fails("shorter")
        (self.copy / "STATUS").write_text("FAIL at=x good=y no way\n", encoding="utf-8")
        self.assert_fails("was not good")

    def test_a_copy_without_all_its_blobs_is_not_started(self):
        self.state(OLD, blobs=2)
        self.assert_fails("the copy has 1 blobs, its STATUS says 2")
        self.state(OLD)
        (self.copy / "blobs" / BLOB).write_text("two", encoding="utf-8")
        self.assert_fails("does not fit its name")

    def test_one_trial_at_a_time_and_only_its_own_folder_goes(self):
        mine, left = self.room / "trials" / "start-page" / "mine", self.room / "trials" / "startcopy.trial" / "work"
        mine.mkdir(parents=True)
        with open(self.room / "trials" / "startcopy.lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.run_tool().returncode, 3)
        left.mkdir(parents=True)
        self.assertEqual(self.run_tool().returncode, 0)
        self.assertTrue(mine.exists())

    def test_a_folder_that_the_program_closed_goes_too(self):
        self.program(more="(state / 'shut' / 'in').mkdir(parents=True); (state / 'shut').chmod(0o500)")
        self.assertEqual(self.run_tool().returncode, 0)

    def test_it_waits_while_the_copy_is_at_work(self):
        with open(self.copy / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            ran = self.begin()
            self.wait_for((self.room / "trials" / "startcopy.trial" / "work" / "state").exists, "no trial began")
            time.sleep(0.5)
            self.assertEqual(os.listdir(self.room / "trials" / "startcopy.trial" / "work" / "state"), [])
        self.assertEqual(ran.communicate(timeout=60)[0][:3], "ok ")

    def test_a_signal_while_it_tidies_leaves_nothing(self):
        self.program(more="""(state / "many").mkdir()
for number in range(6000):
    (state / "many" / str(number)).touch()""")
        ran, many = self.begin(), self.room / "trials" / "startcopy.trial" / "work" / "state" / "many"
        self.wait_for(lambda: (many.parent / "answer").exists(), "the program did not start")
        self.wait_for(lambda: not many.exists() or len(os.listdir(many)) < 6000, "it does not tidy")
        ran.send_signal(signal.SIGTERM)
        self.assertEqual((ran.communicate(timeout=60)[0][:3], (self.room / "trials" / "startcopy.trial").exists()), ("ok ", False))

    def test_a_signal_ends_all_of_it_and_is_written_down(self):
        self.program(more="""signal.signal(signal.SIGTERM, signal.SIG_IGN)
(state / "pid").write_text(open("/proc/self/stat").read().split()[0])
(state / "pid").rename(state / "number")""")
        ran, number = self.begin(), self.room / "trials" / "startcopy.trial" / "work" / "state" / "number"
        self.wait_for(number.exists, "the program did not start")
        program = pathlib.Path("/proc") / number.read_text(encoding="ascii") / "stat"
        ran.send_signal(signal.SIGTERM)
        said = ran.communicate(timeout=60)[0]
        self.assertRegex(said, "^FAIL at=\\S+ ended by SIGTERM$")
        self.assertEqual((ran.returncode, (self.room / "record").read_text(encoding="utf-8")), (1, said))
        self.assertFalse((self.room / "trials" / "startcopy.trial").exists())
        self.wait_for(lambda: not program.exists() or ") Z " in program.read_text(encoding="ascii"), "the program lives on")

    def test_wrong_settings_are_refused(self):
        self.assertIn("need a line want", self.run_tool(without="want").stderr)
        self.assertIn("stands twice", self.run_tool(more="start again\n").stderr)
        self.assertEqual(self.run_tool(want="(").returncode, 2)
        self.assertIn("wrong number of words", self.run_tool(without="want", more="want ^events [0-9]\n").stderr)


@unittest.skipUnless(real_box(), "a user may not make namespaces here")
class BoxTest(Room):
    def test_the_box_shows_no_way_out_and_nothing_of_the_machine(self):
        ran = self.run_tool(want=r"^home False$|^others False$|^ways lo$|^names HOME LANG(?: LC_CTYPE)? PATH(?: PWD)?(?: SHLVL)?(?: _)?$")
        self.assertIn("lines=4 ", ran.stdout)

    def test_the_program_has_no_rights_and_no_keys(self):
        self.program(more="""import ctypes, subprocess
libc = ctypes.CDLL(None, use_errno=True)
def said(*words):
    return str(subprocess.run(words, capture_output=True).returncode != 0)
keys = [libc.syscall(250 if os.uname().machine == "x86_64" else 219, 0, -4, 0), ctypes.get_errno()]
again = ("mount", "-o", "remount,bind,rw", "/usr")
lines = ["mount " + said(*again), "nested " + said("unshare", "--user", "--map-root-user", "--mount", *again), "keys " + str(keys)]
(state / "answer").write_text("\\n".join(lines) + "\\n")
time.sleep(3)""")
        ran = self.run_tool(want=r"^mount True$|^nested True$|^keys \[-1, 1\]$")
        self.assertIn("lines=3 ", ran.stdout)

    def test_an_open_box_starts_nothing(self):
        real = subprocess.run(["which", "unshare"], capture_output=True, text=True, check=True).stdout.strip()
        for left_out, words in (("--net", "the box is not closed: there is a network"), ("--pid", "the box ended with")):
            with self.subTest(left_out):
                self.stand_in(f'#!/bin/bash\nwords=()\nfor one; do [ "$one" = {left_out} ] || words+=("$one"); done\nexec {real} "${{words[@]}}"\n')
                self.assert_fails(words)

    def test_a_box_that_shows_the_machine_starts_nothing(self):
        words = ["unshare", "--user", "--map-root-user", "--net", sys.executable, "-I", "-B", str(TOOL), "inside"]
        ran = subprocess.run(words, capture_output=True, text=True, timeout=60, check=False)
        self.assertEqual(ran.returncode, 1)
        self.assertRegex(ran.stdout, "not closed: it shows .*etc")


if __name__ == "__main__":
    unittest.main()
