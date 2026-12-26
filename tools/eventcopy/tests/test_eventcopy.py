#!/usr/bin/env python3
"""Both sides of eventcopy with real folders, a stand-in for the program that opens the file, and a stand-in for the scan."""

import fcntl
import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "eventcopy"
PROVE = """#!/usr/bin/env python3
import hashlib, os, sys
data = open(os.path.join(sys.argv[1], "events.raw"), "rb").read()
whole = data[:data.rfind(b"\\n") + 1]
if b"broken" in whole: sys.exit(1)
print(f"records={whole.count(10)} torn={len(data) - len(whole)} skipped=0 digest={hashlib.sha256(whole).hexdigest()}")
"""
SCAN = """#!/usr/bin/env python3
import sys
sys.exit(1 if b"secret-word" in open(sys.argv[1], "rb").read() else 0)
"""


class EventcopyTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="eventcopy-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.source, self.home = self.room / "source", self.room / "home"
        (self.source / "blobs").mkdir(parents=True)
        self.prove = self.program("prove", PROVE)
        self.scan = self.program("scan", SCAN)
        self.give_words = f"--prove {self.prove} --scan {self.scan}"
        self.put(b"one\ntwo\n")

    def program(self, name, text):
        path = self.room / name
        path.write_text(text, encoding="utf-8")
        path.chmod(0o755)
        return path

    def put(self, data):
        (self.source / "events.raw").write_bytes(data)

    def blob(self, data, name=None):
        name = name or hashlib.sha256(data).hexdigest()
        (self.source / "blobs" / name).write_bytes(data)
        return name

    def run_tool(self, *words, **more):
        environment = {**os.environ, **more}
        return subprocess.run([sys.executable, "-I", "-B", str(TOOL), *map(str, words)], capture_output=True, text=True, timeout=60, env=environment, check=False)

    def copy(self, path=None):
        settings = self.room / "settings"
        tool = f"{sys.executable} -I -B {TOOL}"
        settings.write_text(f"# a comment\ngive {tool} give {self.source} {self.give_words}\ntake {tool} take {self.home} --prove {self.prove}\n",
                            encoding="utf-8")
        return self.run_tool("join", settings, PATH=path or os.environ["PATH"])

    def status(self):
        return (self.home / "STATUS").read_text(encoding="utf-8")

    def copied(self):
        return (self.home / "events.raw").read_bytes()

    def assert_same(self):
        self.assertEqual(self.copied(), (self.source / "events.raw").read_bytes())

    def test_a_first_copy_has_all_and_proves_itself(self):
        name = self.blob(b"text")
        ran = self.copy()
        self.assertEqual(ran.returncode, 0, ran.stderr)
        self.assert_same()
        self.assertEqual((self.home / "blobs" / name).read_bytes(), b"text")
        self.assertRegex(self.status(), r"^ok good=\S+Z events=8 new=8 blobs=1 new_blobs=1 held=0 odd=0 aside=0 proof=same records=2 ")

    def test_a_second_copy_brings_only_what_is_new(self):
        self.blob(b"text")
        self.copy()
        self.put(b"one\ntwo\nthree\n")
        self.blob(b"more")
        self.assertEqual(self.copy().returncode, 0)
        self.assert_same()
        self.assertIn("new=6 blobs=2 new_blobs=1 ", self.status())

    def test_nothing_new_is_a_good_copy_too(self):
        self.copy()
        self.assertEqual(self.copy().returncode, 0)
        self.assertIn(" new=0 ", self.status())
        self.assertIn("proof=same", self.status())

    def test_an_unfinished_end_that_the_source_cut_is_replaced(self):
        self.put(b"one\ntwo\nthr")
        self.assertEqual(self.copy().returncode, 0)
        self.put(b"one\ntwo\nfour\n")
        self.assertEqual(self.copy().returncode, 0)
        self.assert_same()
        self.assertIn("aside=0", self.status())

    def test_another_history_keeps_the_old_copy_aside(self):
        self.copy()
        self.put(b"new\n")
        self.assertEqual(self.copy().returncode, 0)
        self.assert_same()
        self.assertIn("aside=1", self.status())
        self.assertEqual([path.read_bytes() for path in self.home.glob("events.raw.aside-*")], [b"one\ntwo\n"])

    def test_a_changed_byte_in_the_past_is_another_history(self):
        self.copy()
        self.put(b"onE\ntwo\n")
        self.copy()
        self.assertIn("aside=1", self.status())

    def test_the_sixth_history_is_refused(self):
        for number in range(6):
            self.put(b"%d\n" % number)
            self.assertEqual(self.copy().returncode, 0)
            for path in self.home.glob("events.raw.aside-*Z"):
                path.rename(path.with_name(f"events.raw.aside-{number}"))
        self.put(b"last\n")
        self.assertEqual(self.copy().returncode, 1)
        self.assertEqual(self.copied(), b"5\n")
        self.assertIn("another history", self.status())

    def test_a_blob_with_a_secret_stays_and_is_counted(self):
        names = [self.blob(b"text %d" % number) for number in range(9)]
        secret = self.blob(b"a secret-word here")
        self.assertEqual(self.copy().returncode, 0)
        self.assertEqual(sorted(path.name for path in (self.home / "blobs").iterdir()), sorted(names))
        self.assertNotIn(secret, [path.name for path in self.home.rglob("*")])
        self.assertIn("blobs=9 new_blobs=9 held=1", self.status())

    def test_a_secret_in_a_long_blob_is_found_over_the_edge_of_a_piece(self):
        self.blob(b"x" * 899_995 + b"secret-word" + b"x" * 500_000)
        self.copy()
        self.assertIn("held=1", self.status())

    def test_a_secret_in_new_events_stops_the_copy(self):
        self.copy()
        self.put(b"one\ntwo\nsecret-word\n")
        self.assertEqual(self.copy().returncode, 1)
        self.assertEqual(self.copied(), b"one\ntwo\n")
        self.assertRegex(self.status(), r"^FAIL at=\S+Z good=\S+Z the scan finds a secret")

    def test_a_scan_that_cannot_run_holds_everything(self):
        self.give_words = "--scan /nowhere/scan"
        self.assertEqual(self.copy().returncode, 1)
        self.assertFalse(self.copied())

    def test_a_blob_that_does_not_fit_its_name_is_left_out(self):
        self.blob(b"half", "0" * 64)
        self.assertEqual(self.copy().returncode, 1)
        self.assertRegex(self.status(), r"^FAIL .*blobs=0 new_blobs=0 held=0 odd=1")

    def test_a_blob_that_cannot_be_read_is_no_good_copy(self):
        (self.source / "blobs" / self.blob(b"text")).chmod(0)
        self.assertEqual(self.copy().returncode, 1)
        self.assertIn("odd=1", self.status())

    def test_bytes_that_change_during_the_proof_are_not_sent(self):
        self.put(b"one\ntw")
        swap = self.program("swap", PROVE.replace("whole = ", f"open('{self.source}/events.raw', 'wb').write(b'one\\nsecret-word\\n')\nwhole = "))
        self.give_words = f"--prove {swap} --scan {self.scan}"
        self.assertEqual(self.copy().returncode, 0)
        self.assertEqual(self.copied(), b"one\ntw")
        self.assertIn("proof=alone", self.status())

    def test_a_source_that_grows_during_the_proof_is_still_the_same(self):
        path = self.source / "events.raw"
        self.prove.write_text(PROVE.replace("whole = ", f"open('{path}', 'ab').write(b'more\\n')\nwhole = "), encoding="utf-8")
        self.assertEqual(self.copy().returncode, 0)
        self.assertIn("proof=same records=2 ", self.status())

    def test_nothing_is_left_in_the_room_and_old_rests_go(self):
        room = self.room / "scan-room"
        room.mkdir()
        old = room / "eventcopy-old"
        old.touch()
        os.utime(old, (1, 1))
        (room / "eventcopy-link").symlink_to("nowhere")
        self.give_words += f" --room {room}"
        self.blob(b"text")
        self.assertEqual(self.copy().returncode, 0)
        self.assertEqual([entry.name for entry in room.iterdir()], ["eventcopy-link"])

    def test_a_secret_over_the_edge_of_two_runs_is_found(self):
        self.put(b"one\nsecret")
        self.assertEqual(self.copy().returncode, 0)
        self.put(b"one\nsecret-word\n")
        self.assertEqual(self.copy().returncode, 1)
        self.assertNotIn(b"-word", self.copied())

    def test_a_program_is_found_by_its_name_and_behind_other_words(self):
        path = f"{self.room}:{os.environ['PATH']}"
        self.prove, self.give_words = "'env prove'", "--prove prove"
        self.assertEqual(self.copy(path=path).returncode, 0)
        self.assertIn("proof=same", self.status())

    def test_a_second_run_leaves_the_first_alone(self):
        self.copy()
        part = self.home / "part" / "at-work"
        part.touch()
        with open(self.home / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.copy().returncode, 3)
        self.assertTrue(part.exists())

    def test_a_source_that_ends_at_once_is_a_failure(self):
        settings = self.room / "dead-settings"
        settings.write_text(f"give false\ntake {sys.executable} -I -B {TOOL} take {self.home}\n", encoding="utf-8")
        self.assertEqual({self.run_tool("join", settings).returncode for _ in range(4)}, {1})

    def test_a_file_that_does_not_open_is_no_good_copy(self):
        self.copy()
        good = self.status().split()[1]
        self.put(b"one\ntwo\nbroken\n")
        self.assertEqual(self.copy().returncode, 1)
        self.assertRegex(self.status(), rf"^FAIL at=\S+Z {good} the copy does not prove itself: .*proof=fails")

    def test_another_digest_at_the_source_is_no_good_copy(self):
        other = self.program("other", PROVE.replace("whole).hexdigest()", "whole + b'x').hexdigest()"))
        self.give_words = f"--prove {other}"
        self.assertEqual(self.copy().returncode, 0)
        self.assertIn("proof=alone", self.status())
        text = PROVE.replace("whole).hexdigest()", "whole + sys.argv[1][-6:].encode()).hexdigest()")
        self.prove.write_text(text, encoding="utf-8")
        self.give_words = f"--prove {self.prove}"
        self.assertEqual(self.copy().returncode, 1)
        self.assertIn("proof=differs", self.status())

    def test_a_side_that_ends_early_changes_nothing(self):
        self.copy()
        cut = self.program("cut", f"#!/bin/sh\n{sys.executable} -I -B {TOOL} give {self.source} | head -c 700\n")
        self.put(b"one\ntwo\n" + b"more\n" * 500)
        settings = self.room / "cut-settings"
        settings.write_text(f"give {cut}\ntake {sys.executable} -I -B {TOOL} take {self.home}\n", encoding="utf-8")
        self.assertEqual(self.run_tool("join", settings).returncode, 1)
        self.assertEqual(self.copied(), b"one\ntwo\n")
        self.assertEqual(self.copy().returncode, 0)
        self.assert_same()

    def test_a_source_that_is_silent_ends_with_the_time(self):
        settings = self.room / "slow-settings"
        settings.write_text(f"give sleep 50\ntake {sys.executable} -I -B {TOOL} take {self.home}\nseconds 1\n", encoding="utf-8")
        begun = time.monotonic()
        ran = self.run_tool("join", settings)
        self.assertEqual(ran.returncode, 1)
        self.assertIn("not done within 1 seconds", ran.stderr)
        self.assertLess(time.monotonic() - begun, 20)

    def test_the_age_is_told_after_half_an_hour(self):
        self.assertEqual(self.run_tool("age", self.home).returncode, 1)
        self.copy()
        later = lambda seconds: self.run_tool("age", self.home, EVENTCOPY_NOW=str(int(time.time()) + seconds))
        self.assertEqual(later(1700).returncode, 0)
        old = later(1900)
        self.assertEqual(old.returncode, 1)
        self.assertRegex(old.stdout, r"^old: the last good copy is 19\d\d seconds old")

    def test_a_failed_run_does_not_make_the_copy_younger(self):
        self.copy()
        self.put(b"one\ntwo\nbroken\n")
        self.copy()
        self.assertEqual(self.run_tool("age", self.home, EVENTCOPY_NOW=str(int(time.time()) + 1900)).returncode, 1)

    def test_a_failed_run_keeps_the_time_of_the_last_good_copy(self):
        self.copy()
        path = self.home / "STATUS"
        path.write_text(re.sub("good=[^ ]*", "good=2020-01-02T03:04:05Z", self.status()), encoding="utf-8")
        self.put(b"one\ntwo\nbroken\n")
        self.assertEqual(self.copy().returncode, 1)
        self.assertRegex(self.status(), "^FAIL .*good=2020-01-02T03:04:05Z ")

    def test_bytes_that_differ_from_their_digest_are_taken_back(self):
        self.copy()
        answer = json.dumps({"answer": "more", "size": 12, "sum": "0" * 64, "proof": None, "program": ""})
        liar = self.program("liar", f"#!/bin/sh\nread -r line\necho '{answer}'\necho new\necho '{{\"end\": true, \"there\": 0, \"held\": 0, \"odd\": 0}}'\n")
        settings = self.room / "liar-settings"
        settings.write_text(f"give {liar}\ntake {sys.executable} -I -B {TOOL} take {self.home}\n", encoding="utf-8")
        self.assertEqual(self.run_tool("join", settings).returncode, 1)
        self.assertIn("differs from the source", self.status())
        self.assertEqual(self.copied(), b"one\ntwo\n")

    def test_a_secret_at_the_end_of_a_long_blob_is_found(self):
        self.blob(b"x" * 3_000_000 + b"secret-word")
        self.copy()
        self.assertIn("blobs=0 new_blobs=0 held=1", self.status())

    def test_the_check_reads_every_blob_again(self):
        name = self.blob(b"text")
        self.copy()
        self.assertEqual(self.run_tool("check", self.home, "--prove", self.prove).returncode, 0)
        path = self.home / "blobs" / name
        path.chmod(0o600)
        path.write_bytes(b"rot!")
        ran = self.run_tool("check", self.home, "--prove", self.prove)
        self.assertEqual(ran.returncode, 1)
        self.assertIn("blobs=1 bad=1", ran.stdout)

    def test_wrong_settings_are_refused(self):
        settings = self.room / "wrong"
        for text in ("give x\n", "give x\ntake y\nother z\n", "give x\ngive x\ntake y\n"):
            settings.write_text(text, encoding="utf-8")
            self.assertEqual(self.run_tool("join", settings).returncode, 2, text)


if __name__ == "__main__":
    unittest.main()
