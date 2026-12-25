"""Tests of what still runs, or was left half done, when tools/checkproof is stopped."""

import contextlib
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest

TESTS = pathlib.Path(__file__).resolve().parent
TOOLS = TESTS.parent
sys.path.insert(0, str(TESTS))
sys.path.insert(0, str(TOOLS))

import proof_run
from proof_kit import KEY, planted

STEPS = 6
COMMAND = (
    'grep SigBlk /proc/self/status > "$CHECKPROOF_OUT/blocked"; '
    "hit=0; grep -qsx one one.txt && hit=1; "
    "timeout 20 bash -c 'for step in $(seq %d); do sleep 0.2; [ $0 = 1 ] && echo finding >> \"$CHECKPROOF_OUT/found\"; done' $hit; "
    'count=$(cat "$CHECKPROOF_OUT/found" 2>/dev/null | wc -l); key=-; said=green; [ $hit = 1 ] && key=%s && said=red; '
    'printf "question\\ncheck\\t%%s\\t-\\t%%s\\t-\\t-\\t1\\t%%s\\t%%s\\ttrial\\nend\\t1\\tnot complete\\n" "$CHECKPROOF_CHECK" $key $count $said'
) % (STEPS, KEY)

# A git that takes the lock of its index and then hangs, as a real one that is stopped while it writes.
HANGING_GIT = """#!/bin/bash
case " $* " in *" read-tree "*) : > "$GIT_INDEX_FILE.lock"; echo $$ > "%s"; exec sleep 30;; esac
exec "%s" "$@"
"""


def started_in(out):
    """The processes that were told to write below this folder."""
    found = []
    for name in filter(str.isdigit, os.listdir("/proc")):
        try:
            if f"CHECKPROOF_OUT={out}/".encode() in pathlib.Path("/proc", name, "environ").read_bytes():
                found.append(int(name))
        except OSError:
            continue
    return found


class ProofLeftTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(prefix="checkproof-left-")
        self.addCleanup(self.scratch.cleanup)
        self.top = pathlib.Path(self.scratch.name).resolve()
        commits = planted(self.top / "repo")
        (self.top / "pair").write_text(f"one\t{commits[1]}\t{commits[2]}\n", "utf-8")
        (self.top / "checks").write_text(f"check:one\t{COMMAND}\n", "utf-8")

    def words(self, out):
        program = [sys.executable, "-I", "-B", str(TOOLS / "checkproof.py"), "pairs"]
        return [*program, str(self.top / "pair"), str(self.top / "checks"), "--out", str(out), "--repo", str(self.top / "repo")]

    def stop_in_the_middle(self, out, stop):
        """The exit code of a program that was stopped while its first command wrote."""
        child = subprocess.Popen(self.words(out), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.addCleanup(child.wait)
        self.addCleanup(child.kill)
        limit = time.monotonic() + 10.0
        while not (out / "outputs/1/found").is_file():
            self.assertLess(time.monotonic(), limit, "the first command wrote nothing")
            time.sleep(0.01)
        child.send_signal(stop)
        return child.wait(10)

    def goes_on(self, out):
        """The same call again gives the table of a run that was not stopped."""
        done = subprocess.run(self.words(out), capture_output=True, text=True, check=False)
        self.assertEqual(done.returncode, 0, done.stderr)
        rows = [line.split("\t") for line in (out / "table.tsv").read_text("utf-8").splitlines()[1:]]
        seen = [(row[0], row[2], row[8], row[9], row[10], row[11]) for row in rows]
        self.assertEqual(seen, [("1", "broken", "-", KEY, str(STEPS), "red"), ("2", "repaired", "-", "-", "0", "green")])
        blocked = int((out / "outputs/2/blocked").read_text("utf-8").split()[1], 16)
        self.assertEqual(blocked & (1 << signal.SIGTERM - 1 | 1 << signal.SIGINT - 1), 0)
        self.assertEqual(started_in(out), [])
        self.assertFalse((out / "running").exists())

    def test_a_stop_ends_the_command(self):
        out = self.top / "asked"
        self.assertEqual(self.stop_in_the_middle(out, signal.SIGTERM), 143)
        self.assertEqual(started_in(out), [])
        self.goes_on(out)

    def test_a_command_left_by_a_killed_program_is_ended(self):
        out = self.top / "killed"
        self.assertEqual(self.stop_in_the_middle(out, signal.SIGKILL), -signal.SIGKILL)
        self.assertNotEqual(started_in(out), [])
        self.goes_on(out)

    def stop_in_git(self, out, stop):
        """The exit code of a program that was stopped while git held the lock of the index and the list of runs was not there yet."""
        tools, mark = self.top / f"{out.name}-tools", self.top / f"{out.name}-mark"
        tools.mkdir()
        (tools / "git").write_text(HANGING_GIT % (mark, shutil.which("git")), "utf-8")
        (tools / "git").chmod(0o755)
        env = os.environ | {"PATH": f"{tools}:{os.environ['PATH']}"}
        child = subprocess.Popen(self.words(out), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)
        self.addCleanup(child.wait)
        self.addCleanup(child.kill)
        limit = time.monotonic() + 10.0
        while not mark.is_file() or not mark.read_text("utf-8").endswith("\n"):
            self.assertLess(time.monotonic(), limit, "git was not asked for a tree")
            time.sleep(0.01)
        self.addCleanup(self.end, int(mark.read_text("utf-8")))
        child.send_signal(stop)
        return child.wait(10)

    @staticmethod
    def end(leader):
        with contextlib.suppress(ProcessLookupError):
            os.kill(leader, signal.SIGKILL)

    def test_a_stop_while_git_holds_its_lock(self):
        for stop, code in ((signal.SIGTERM, 143), (signal.SIGKILL, -signal.SIGKILL)):
            with self.subTest(stop=stop.name):
                out = self.top / stop.name
                self.assertEqual(self.stop_in_git(out, stop), code)
                self.assertEqual(len(list((out / "store").rglob("*.lock"))), 1)
                self.assertFalse((out / "plan.json").exists())
                self.goes_on(out)
                self.assertEqual(list((out / "store").rglob("*.lock")), [])

    def test_another_process_with_the_same_number_goes_on(self):
        other = subprocess.Popen(["sleep", "30"], start_new_session=True)
        self.addCleanup(other.wait)
        self.addCleanup(other.kill)
        leader, began, boot = proof_run.mark_of(str(other.pid)).split()
        running = self.top / "running"
        for mark in (f"{leader} {int(began) - 1} {boot}\n", f"{leader} {began} another-start\n", "", "no number\n"):
            with self.subTest(mark=mark):
                running.write_text(mark, "utf-8")
                proof_run.end_left_over(running)
                self.assertIsNone(other.poll())
                self.assertFalse(running.exists())
        running.write_text(f"{leader} {began} {boot}\n", "utf-8")
        proof_run.end_left_over(running)
        self.assertEqual(other.wait(10), -signal.SIGKILL)


if __name__ == "__main__":
    unittest.main()
