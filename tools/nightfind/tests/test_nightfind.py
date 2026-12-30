#!/usr/bin/env python3
"""nightfind with invented programs, on an invented memory."""

import fcntl
import os
import pathlib
import signal
import subprocess
import sys
import tempfile
import time
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "nightfind"


class NightfindTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="nightfind-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.state, self.fuzz = self.room / "state", self.room / "fuzz"
        self.fuzz.mkdir()
        self.memory(64)

    def memory(self, gigabytes):
        (self.room / "meminfo").write_text(f"MemTotal: 1 kB\nMemAvailable:   {gigabytes * 1_000_000} kB\n", encoding="ascii")

    def program(self, name, text):
        path = self.fuzz / name
        path.write_text(f"#!{sys.executable}\nimport os, sys, time\n{text}", encoding="utf-8")
        path.chmod(0o755)

    def command(self, *words, rules=""):
        settings = self.room / "settings"
        settings.write_text(f"state {self.state}\nfuzz {self.fuzz}\nseconds 1\nworkers 2\nthreads -999\n{rules}", encoding="utf-8")
        return [sys.executable, "-I", "-B", str(TOOL), words[0], str(settings), *words[1:]]

    def run_tool(self, *words, rules=""):
        environment = {**os.environ, "NIGHTFIND_MEMINFO": str(self.room / "meminfo")}
        return subprocess.run(self.command(*words, rules=rules), capture_output=True, text=True, timeout=60, env=environment, check=False)

    def finds(self):
        return sorted((path / "FIND").read_text(encoding="utf-8").splitlines() for path in (self.state / "finds").iterdir())

    def test_a_planted_fault_is_kept_once_with_its_seed_and_files(self):
        self.program("bad__bin", """seed = int(sys.argv[1].removeprefix("-seed="))
out = sys.argv[-1].removeprefix("-artifact_prefix=")
open(out + "crash-1", "w").write("input")
print(f"==77== ERROR at 0x{seed:x}\\nSUMMARY: AddressSanitizer: heap-buffer-overflow part.c:{12} in part_read")
sys.exit(77)
""")
        self.program("good__bin", "pass\n")
        ran = self.run_tool("run", "3")
        self.assertEqual((ran.returncode, ran.stderr), (0, ""))
        finds = self.finds()
        self.assertEqual(len(finds), 1)
        self.assertEqual(finds[0][0], "bad heap-buffer-overflow part.c:N in part_read")
        self.assertIn(f"-seed={finds[0][1].removeprefix('seed ')} ", finds[0][2])
        folder = next((self.state / "finds").iterdir())
        self.assertEqual((folder / "out" / "crash-1").read_text(encoding="ascii"), "input")
        self.assertIn("ERROR", (folder / "log").read_text(encoding="utf-8"))
        self.assertEqual(list(self.state.glob("run-*")), [])
        count = self.run_tool("count")
        self.assertEqual((count.returncode, count.stdout), (1, "1 finds wait: bad heap-buffer-overflow part.c:N in part_read\n"))

    def test_two_places_are_two_finds(self):
        texts = ["    #0 0x5571 in __sanitizer::Print x.cpp:1\n    #1 0x5572 in abort (/lib/libc.so+0x12)\n    #2 0x5573 in part_one /src/a.c:7:3\nSUMMARY: libFuzzer: deadly signal",
                 "    #0 0x9571 in __sanitizer::Print x.cpp:1\n    #1 0x9572 in abort (/lib/libc.so+0x12)\n    #2 0x9573 in part_two /src/a.c:9:3\nSUMMARY: libFuzzer: deadly signal",
                 "    #0 0x5571  (/bin/x+0x111) (BuildId: 1)\nSUMMARY: libFuzzer: deadly signal",
                 "    #0 0x5571  (/bin/x+0x222) (BuildId: 1)\nSUMMARY: libFuzzer: deadly signal",
                 "x: src/a.c:12: f: Assertion `size > 0' failed.", "x: src/b.c:12: f: Assertion `size > 0' failed."]
        for number, text in enumerate(texts):
            self.program(f"p{number}", f"print({text!r})\nsys.exit(77)\n")
        settings = "".join(f"work same {self.fuzz}/p{number}\n" for number in range(6))
        self.fuzz = self.room / "none"
        self.fuzz.mkdir()
        self.run_tool("run", "4", rules=settings + "workers 6\n")
        self.assertEqual([find[0] for find in self.finds()], [
            "same deadly signal 0x111", "same deadly signal 0x222", "same deadly signal part_one", "same deadly signal part_two",
            "same src/a.c:N: f: Assertion `size > N' failed", "same src/b.c:N: f: Assertion `size > N' failed"])

    def test_what_a_run_said_before_much_text_or_before_it_hung(self):
        self.program("talks", "print('found rule on Text x at step 1: y')\nfor _ in range(9000): print('z' * 79)\n")
        self.program("hangs", "print('found rule on Box x at step 1: y', flush=True)\nos.mkfifo('pipe')\ntime.sleep(50)\n")
        self.run_tool("run", "6", rules="grace 1\n")
        self.assertEqual([find[0] for find in self.finds()], ["hangs rule on Box", "talks rule on Text"])

    def test_a_run_that_hangs_makes_room_for_the_next(self):
        self.program("hangs", f"open('{self.room}/begun', 'a').write('x')\ntime.sleep(50)\n")
        self.run_tool("run", "8", rules="grace 1\nworkers 1\n")
        self.assertGreater(len((self.room / "begun").read_text(encoding="ascii")), 1)

    def test_a_program_that_empties_its_folder(self):
        self.program("empties", "import shutil\nprint('found rule on Text x', flush=True)\nshutil.rmtree(os.getcwd())\n")
        self.assertIn("new=1", self.run_tool("run", "2").stdout)

    def test_a_line_cut_by_the_end_is_no_find(self):
        self.program("cut", "print('found rule on Text x\\nfound rule on Bu', end='', flush=True)\ntime.sleep(50)\n")
        self.run_tool("run", "4", rules="grace 1\n")
        self.assertEqual([find[0] for find in self.finds()], ["cut rule on Text"])

    def test_no_file_grows_without_end(self):
        self.program("writes", "while True: print('z' * 99999)\n")
        self.assertIn("new=0", self.run_tool("run", "3").stdout)
        self.program("writes", "print('found rule on Text x', flush=True)\nwhile True: print('z' * 99999)\n")
        self.run_tool("run", "3")
        self.assertLessEqual(next((self.state / "finds").glob("*/log")).stat().st_size, 20_000_000)

    def test_the_lowest_priority(self):
        self.program("nice", f"open('{self.room}/nice', 'w').write(str(os.nice(0)))\n")
        self.run_tool("run", "2")
        self.assertEqual((self.room / "nice").read_text(encoding="ascii"), "19")

    def test_twenty_finds_are_enough(self):
        for number in range(25):
            self.program(f"bad-{chr(97 + number)}", "sys.exit(1)\n")
        self.assertIn("waiting=20 ", self.run_tool("run", "20", rules="workers 25\n").stdout)

    def test_a_child_that_a_run_leaves_is_ended(self):
        self.program("leaves", f"if os.fork() == 0:\n    open('{self.room}/pids', 'a').write(f'{{os.getpid()}} ')\n    time.sleep(50)\nelse: time.sleep(0.5)\n")
        _, pid = self.begin()
        self.assertTrue(self.gone(pid))

    def test_seeds_are_new_each_time(self):
        self.program("seeds__bin", f"open('{self.room}/seeds', 'a').write(sys.argv[1] + '\\n')\n")
        self.run_tool("run", "4")
        seeds = (self.room / "seeds").read_text(encoding="ascii").split()
        self.assertGreater(len(seeds), 1)
        self.assertEqual(len(set(seeds)), len(seeds))

    def test_it_stops_when_enough_finds_wait(self):
        for number in range(6):
            self.program(f"bad{'abcdef'[number]}", "sys.exit(1)\n")
        begun = time.monotonic()
        ran = self.run_tool("run", "40", rules="most 3\n")
        self.assertIn("waiting=3", ran.stdout)
        self.assertIn("3 finds wait for a person", ran.stdout)
        self.assertLess(time.monotonic() - begun, 30)
        self.assertIn("runs=0", self.run_tool("run", "5", rules="most 3\n").stdout)

    def test_a_find_that_a_person_knows_does_not_come_again(self):
        self.program("bad", "sys.exit(1)\n")
        self.run_tool("run", "2")
        folder = next((self.state / "finds").iterdir())
        (self.state / "known").write_text(folder.name + "\n", encoding="ascii")
        folder.rename(self.room / "seen")
        self.assertIn("new=0 waiting=0", self.run_tool("run", "2").stdout)

    def test_the_lines_of_an_explorer_are_finds_also_when_it_ends_well(self):
        self.program("quiet", "pass\n")
        words = f"work screen {sys.executable} -c \"print('found one_line on Text a at step 12: x'); print('found hover on Button b at step 3: y')\"\n"
        self.run_tool("run", "2", rules=words)
        self.assertEqual([find[0] for find in self.finds()], ["screen hover on Button", "screen one_line on Text"])

    def test_nothing_begins_without_memory_threads_or_with_a_stop(self):
        self.program("any", f"open('{self.room}/ran', 'w')\n")
        self.memory(10)
        self.run_tool("run", "2")
        self.memory(64)
        self.run_tool("run", "2", rules="threads 100000\n")
        (self.room / "stop").touch()
        self.run_tool("run", "2", rules=f"stop {self.room}/stop\n")
        self.assertFalse((self.room / "ran").exists())

    def begin(self, seconds="40", rules=""):
        environment = {**os.environ, "NIGHTFIND_MEMINFO": str(self.room / "meminfo")}
        child = subprocess.Popen(self.command("run", seconds, rules=rules), env=environment, stdout=subprocess.DEVNULL)
        self.addCleanup(child.wait)
        self.addCleanup(child.terminate)
        for _ in range(100):
            if (self.room / "pids").exists():
                return child, int((self.room / "pids").read_text(encoding="ascii").split()[0])
            time.sleep(0.1)
        self.fail("nothing began")

    def gone(self, pid):
        for _ in range(60):
            state = pathlib.Path(f"/proc/{pid}/stat")
            if not state.exists() or ") Z " in state.read_text(encoding="ascii"):
                return True
            time.sleep(0.1)
        return False

    def test_a_run_makes_room_when_the_memory_goes(self):
        self.program("long", f"open('{self.room}/pids', 'a').write(f'{{os.getpid()}} ')\ntime.sleep(50)\n")
        _, pid = self.begin(rules="seconds 50\n")
        self.memory(13)
        self.assertFalse(self.gone(pid))
        self.memory(11)
        self.assertTrue(self.gone(pid))
        self.assertEqual(self.finds(), [])

    def test_a_stop_ends_the_programs_and_leaves_no_rest(self):
        self.program("long", f"open('{self.room}/pids', 'a').write(f'{{os.getpid()}} ')\ntime.sleep(50)\n")
        child, pid = self.begin(rules="seconds 50\n")
        child.send_signal(signal.SIGTERM)
        self.assertEqual(child.wait(20), 0)
        self.assertTrue(self.gone(pid))
        self.assertEqual((self.finds(), list(self.state.glob("run-*"))), ([], []))
        self.assertIn("it was stopped", (self.state / "nights").read_text(encoding="utf-8"))

    def test_a_program_killed_from_outside_is_no_find(self):
        self.program("killed", "os.kill(os.getpid(), 9)\n")
        self.program("shell", "sys.exit(137)\n")
        self.program("interrupted", "sys.exit(72)\n")
        self.assertIn("new=0", self.run_tool("run", "2").stdout)

    def test_a_program_that_cannot_start_does_not_stop_the_others(self):
        (self.fuzz / "broken").write_text("#!/nowhere/at/all\n", encoding="ascii")
        (self.fuzz / "broken").chmod(0o755)
        self.program("bad", "sys.exit(1)\n")
        ran = self.run_tool("run", "3")
        self.assertIn("broken=1", ran.stdout)
        self.assertEqual(len(self.finds()), 1)

    def test_two_at_once_and_wrong_settings(self):
        self.run_tool("count")
        with open(self.state / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.run_tool("run", "1").returncode, 3)
        for rules in ("word 5\n", "most\n", "work name\n", "most x\n"):
            self.assertEqual(self.run_tool("count", rules=rules).returncode, 2, rules)


if __name__ == "__main__":
    unittest.main()
