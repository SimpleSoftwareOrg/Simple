#!/usr/bin/env python3
"""farcopy with real folders and terminals, and a stand-in for restic that knows a key and mixes up all bytes."""

import fcntl
import hashlib
import os
import pathlib
import pty
import re
import subprocess
import sys
import tempfile
import time
import unittest

TOOL = pathlib.Path(__file__).resolve().parent.parent / "farcopy"
RESTIC = """#!/usr/bin/env python3
import os, pathlib, pickle, sys, zlib
words = sys.argv[1:]
store, command, key = pathlib.Path(os.environ["RESTIC_REPOSITORY"]), words[2], os.environ["RESTIC_PASSWORD"]
mixed = lambda data: bytes(255 - one for one in data)
if (store / "slow").exists():
    import time; time.sleep(30)
if command == "init":
    store.mkdir(); (store / "key").write_bytes(mixed(key.encode())); sys.exit(0)
if not store.exists(): sys.exit(10)
if (store / "key").read_bytes() != mixed(key.encode()): sys.exit(12)
if (store / "broken").exists(): print("the line is cut"); sys.exit(1)
if command == "backup":
    files = {str(path): path.read_bytes() for path in pathlib.Path(words[-1]).rglob("*") if path.is_file()}
    (store / "last").write_bytes(mixed(zlib.compress(pickle.dumps(files))))
else:
    for name, data in pickle.loads(zlib.decompress(mixed((store / "last").read_bytes()))).items():
        path = pathlib.Path(words[-1]) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    if (store / "damaged").exists(): print("one file is damaged"); sys.exit(1)
"""
CHECK = """#!/usr/bin/env python3
import hashlib, pathlib, sys
print("records=2 digest=" + hashlib.sha256((pathlib.Path(sys.argv[1]) / "events.raw").read_bytes()).hexdigest())
"""
SCAN = """#!/usr/bin/env python3
import sys
sys.exit(b"login" in open(sys.argv[1], "rb").read())
"""
KEY = "0123-4567-89AB-CDEF-GHJK-MNPQ-RSTV-WXYZ"


class FarcopyTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="farcopy-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.home, self.state, self.store = self.room / "home", self.room / "state", self.room / "store"
        (self.home / "blobs").mkdir(parents=True)
        self.key = self.room / "key"
        self.key.write_text(KEY.replace("-", "") + "\n", encoding="ascii")
        self.key.chmod(0o600)
        self.settings = self.room / "settings"
        self.write()
        self.blob = hashlib.sha256(b"text").hexdigest()
        (self.home / "blobs" / self.blob).write_bytes(b"text")
        self.put(b"one\ntwo\n")

    def program(self, name, text):
        path = self.room / name
        path.write_text(text, encoding="utf-8")
        path.chmod(0o755)
        return path

    def write(self, more=""):
        self.settings.write_text(f"# a comment\ncopy {self.home}\nstore {self.store}\nkey {self.key}\nstate {self.state}\nrestic {self.program('restic', RESTIC)}\n"
                                 f"check {self.program('check', CHECK)} {{folder}}\n{more}", encoding="utf-8")

    def put(self, data, good="2027-01-15T08:00:00Z", word="ok"):
        (self.home / "events.raw").write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()[:16]
        blobs = len(list((self.home / "blobs").iterdir()))
        (self.home / "STATUS").write_text(f"{word} good={good} events={len(data)} new=1 blobs={blobs} digest={digest}\n", encoding="utf-8")

    def run_tool(self, *words, key=KEY):
        return subprocess.run([sys.executable, "-I", "-B", str(TOOL), *map(str, words)], input=key + "\n", capture_output=True, text=True, timeout=60, check=False)

    def begin(self):
        self.assertEqual(self.run_tool("begin", self.settings).returncode, 0)

    def send(self, code=0):
        ran = self.run_tool("send", self.settings)
        self.assertEqual(ran.returncode, code, ran.stdout + ran.stderr)
        self.assertEqual((self.state / "STATUS").read_text(encoding="utf-8"), ran.stdout)
        return ran.stdout

    def fetch(self, name="back", key=KEY):
        return self.run_tool("fetch", self.settings, self.room / name, key=key)

    def test_what_was_sent_comes_back_with_the_key_from_the_paper(self):
        note = self.room / "note"
        note.write_text("size 7\n", encoding="utf-8")
        self.write(f"also {note}\nscan {self.program('scan', SCAN)}\n")
        self.begin()
        self.assertRegex(self.send(), "^ok good=2027-01-15T08:00:00Z .* events=8 digest=[0-9a-f]{16}\n$")
        self.key.unlink()
        ran = self.fetch(key=" " + KEY.lower().replace("0", "o").replace("1", "l").replace("-", " "))
        self.assertRegex(ran.stdout, "^ok .* age=-?[0-9]+ digest=[0-9a-f]{16}\n$")
        back = self.room / "back"
        self.assertEqual((back / "events.raw").read_bytes(), b"one\ntwo\n")
        self.assertEqual((back / "blobs" / self.blob).read_bytes(), b"text")
        self.assertEqual((back / "settings" / "0-note").read_text(encoding="utf-8"), "size 7\n")

    def test_one_wrong_letter_does_not_open(self):
        self.begin()
        self.send()
        ran = self.fetch(key=KEY[:-1] + "Y")
        self.assertEqual(ran.returncode, 2)
        self.assertIn("the key does not open", ran.stderr)
        self.assertEqual(self.fetch().returncode, 0)

    def test_a_copy_that_is_not_good_stays_here(self):
        self.begin()
        self.send()
        self.put(b"one\n", word="FAIL")
        self.assertRegex(self.send(1), "^FAIL good=2027-01-15T08:00:00Z .*it was never proven")
        self.put(b"one\n")
        (self.home / "events.raw").write_bytes(b"one\ntwo\nthree\n")
        self.assertIn("another size", self.send(1))
        self.put(b"one\ntwo\n")
        (self.home / "events.raw").write_bytes(b"one\nTWO\n")
        self.assertIn("another digest", self.send(1))
        status = self.home / "STATUS"
        status.write_text(re.sub("digest=.*", "digest=-", status.read_text(encoding="utf-8")), encoding="utf-8")
        self.assertIn("never proven", self.send(1))

    def test_a_lost_or_rotten_blob_stops_all_until_it_is_healed(self):
        self.begin()
        self.send()
        blob = self.home / "blobs" / self.blob
        blob.write_bytes(b"rot!")
        self.assertIn("not what their names say", self.send(1))
        blob.unlink()
        blob.write_bytes(b"text")
        self.send()
        blob.unlink()
        self.assertIn("0 blobs, and its STATUS says 1", self.send(1))
        blob.write_bytes(b"text")
        self.send()
        self.assertEqual(self.fetch().returncode, 0)

    def test_a_blob_that_the_source_dropped_stays_in_the_copy(self):
        (self.home / "blobs" / hashlib.sha256(b"old").hexdigest()).write_bytes(b"old")
        self.begin()
        self.send()
        self.assertEqual(self.fetch().returncode, 0)
        self.assertEqual(len(list((self.room / "back" / "blobs").iterdir())), 2)

    def test_what_a_damaged_store_gives_back_is_kept(self):
        self.begin()
        self.send()
        (self.store / "damaged").touch()
        ran = self.fetch()
        self.assertEqual(ran.returncode, 2)
        self.assertIn("one file is damaged", ran.stderr)
        self.assertEqual((self.room / "back" / "events.raw").read_bytes(), b"one\ntwo\n")

    def test_a_blob_lost_on_the_way_back_is_seen(self):
        self.begin()
        self.send()
        lost = self.program("lost", f"#!/bin/sh\n{self.room}/restic \"$@\" && rm {self.room}/back/blobs/*\n")
        self.settings.write_text(self.settings.read_text(encoding="utf-8").replace(f"restic {self.room}/restic", f"restic {lost}"), encoding="utf-8")
        self.assertRegex(self.fetch().stdout, "^FAIL .*0 blobs, and its STATUS says 1\n$")

    def test_the_log_of_all_runs(self):
        self.begin()
        self.send()
        self.send()
        log = (self.state / "log").read_text(encoding="utf-8").splitlines()
        self.assertEqual([line[:3] for line in log], ["ok "] * 2)

    def test_a_login_in_the_settings_stops_all(self):
        note = self.room / "note"
        note.write_text("login 7\n", encoding="utf-8")
        self.begin()
        self.write(f"also {note}\n")
        self.assertIn("needs a line scan", self.send(1))
        self.write(f"also {note}\nscan {self.program('scan', SCAN)}\n")
        self.assertIn("note holds what must not leave", self.send(1))
        self.write(f"also {note}\nscan {self.room}/nothing\n")
        self.assertIn("a scan does not run", self.send(1))
        self.assertFalse((self.store / "last").exists())

    def test_a_cut_line_keeps_the_time_of_the_last_good_one(self):
        self.begin()
        self.send()
        self.put(b"one\ntwo\nthree\n", good="2027-01-15T09:00:00Z")
        (self.store / "broken").touch()
        self.assertRegex(self.send(1), "^FAIL good=2027-01-15T08:00:00Z .*the line is cut")
        (self.store / "broken").unlink()
        self.assertRegex(self.send(), "^ok good=2027-01-15T09:00:00Z ")
        self.assertEqual(self.fetch().returncode, 0)

    def test_without_a_store_or_with_an_open_key(self):
        self.assertIn("no store yet", self.send(1))
        self.key.chmod(0o644)
        self.assertIn("others may read", self.send(1))
        self.assertEqual(self.run_tool("begin", self.settings).returncode, 2)

    def test_what_came_back_is_looked_at(self):
        self.begin()
        self.send()
        self.assertEqual(self.fetch().returncode, 0)
        self.assertEqual(self.fetch().returncode, 2)
        for number, answer in enumerate(("echo digest=0000", "echo", "echo digest=$(sha256sum < $1/events.raw); exit 1")):
            self.program("check", f"#!/bin/sh\n{answer}\n")
            self.assertRegex(self.fetch(f"other-{number}").stdout, "^FAIL .*the proof gives another digest\n$")

    def test_it_waits_for_the_copy_and_a_second_run_goes(self):
        self.begin()
        with open(self.home / "lock", "a", encoding="ascii") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            with subprocess.Popen([sys.executable, "-I", "-B", str(TOOL), "send", str(self.settings)], stdout=subprocess.PIPE, text=True) as first:
                time.sleep(1)
                self.assertIsNone(first.poll())
                self.assertIn("another run", self.run_tool("send", self.settings).stdout)
                fcntl.flock(lock, fcntl.LOCK_UN)
                self.assertRegex(first.communicate(timeout=30)[0], "^ok ")

    def test_a_stop_reaches_restic(self):
        self.begin()
        (self.store / "slow").touch()
        with subprocess.Popen([sys.executable, "-I", "-B", str(TOOL), "send", str(self.settings)], stdout=subprocess.PIPE, text=True) as child:
            time.sleep(1.5)
            child.terminate()
            self.assertRegex(child.communicate(timeout=10)[0], "^FAIL good=never .*ended with -15")

    def talk(self, answer, code):
        """Runs `farcopy key` in a terminal; ANSWER makes of the shown key what the person types."""
        pid, terminal = pty.fork()
        if pid == 0:
            os.execv(sys.executable, [sys.executable, "-I", "-B", str(TOOL), "key", str(self.room / "new")])
        said, shown, typed = "", "", 0
        while True:
            try:
                data = os.read(terminal, 4096)
            except OSError:
                break
            if not data:
                break
            said += data.decode()
            if not shown and "press Enter" in said:
                shown = re.search(r"([0-9A-Z]{4}-){7}[0-9A-Z]{4}", said).group()
                os.write(terminal, b"\n")
            if said.count("Type it from the paper:") > typed:
                typed += 1
                os.write(terminal, answer(shown).encode() + b"\n")
        os.close(terminal)
        self.assertEqual(os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]), code)
        return said, shown

    def test_a_key_is_shown_once_and_typed_again(self):
        said, shown = self.talk(lambda key: key.lower(), 0)
        self.assertEqual(said.upper().count(shown), 1)
        self.assertIn("\033[3J", said)
        path = self.room / "new"
        self.assertEqual((path.read_text(encoding="ascii"), path.stat().st_mode & 0o777), (shown.replace("-", "") + "\n", 0o600))
        path.unlink()
        self.assertNotEqual(self.talk(lambda key: key, 0)[1], shown)

    def test_a_key_typed_wrong_is_not_kept(self):
        self.assertIn("Nothing was kept", self.talk(lambda key: key[1:], 1)[0])
        self.assertFalse((self.room / "new").exists())
        ran = self.run_tool("key", self.room / "new")
        self.assertEqual((ran.returncode, ran.stdout), (2, ""))

    def test_wrong_settings(self):
        for more in ("copy again\n", "speed 7\n", "also\n"):
            self.write(more)
            self.assertEqual(self.run_tool("send", self.settings).returncode, 2, more)


if __name__ == "__main__":
    unittest.main()
