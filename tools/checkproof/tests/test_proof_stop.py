"""Tests of stopping, resuming, foreign files, locking, and wrong calls for tools/checkproof."""

import fcntl
import pathlib
import signal
import subprocess
import sys
import tempfile
import time
import unittest

TESTS = pathlib.Path(__file__).resolve().parent
TOOLS = TESTS.parent
sys.path.insert(0, str(TESTS))

from proof_kit import check, planted

PROGRAM = TOOLS / "checkproof.py"


def call(*words):
    return subprocess.run(
        [sys.executable, "-I", "-B", str(PROGRAM), *map(str, words)],
        capture_output=True,
        text=True,
        check=False,
    )


def first_twelve(path):
    return ["\t".join(line.split("\t")[:12]) for line in path.read_text("utf-8").splitlines()]


class ProofStopTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(prefix="checkproof-stop-")
        self.addCleanup(self.scratch.cleanup)
        self.top = pathlib.Path(self.scratch.name)
        self.repo = self.top / "repo"
        self.commits = planted(self.repo)
        c = self.commits
        self.pair = self.top / "pair"
        self.pair.write_text(f"one\t{c[1]}\t{c[2]}\n", "utf-8")
        self.pairs = self.top / "pairs"
        self.pairs.write_text(f"one\t{c[1]}\t{c[2]}\ntwo\t{c[3]}\t{c[4]}\n", "utf-8")
        self.only = self.top / "only"
        self.only.write_text(f"check:one\t{check('one')}\n", "utf-8")
        self.both = self.top / "both"
        self.both.write_text(f"check:one\t{check('one')}\ncheck:fine\t{check('fine')}\n", "utf-8")
        self.slow = self.top / "slow"
        self.slow.write_text(f"check:one\tsleep 0.05; {check('one')}\n", "utf-8")

    def start_and_kill(self, out, lines):
        child = subprocess.Popen(
            [sys.executable, "-I", "-B", str(PROGRAM), "new", str(self.slow), str(self.pair), "--out", str(out), "--repo", str(self.repo)],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        deadline = time.monotonic() + 10.0
        table = out / "table.tsv"
        while time.monotonic() < deadline:
            if table.is_file() and table.read_text("utf-8").count("\n") >= lines:
                break
            time.sleep(0.005)
        else:
            child.kill()
            child.wait()
            self.fail(f"table.tsv did not reach {lines} lines within 10 seconds")
        child.send_signal(signal.SIGKILL)
        child.wait()

    def test_stopped_and_started_again_gives_the_same_table(self):
        whole = self.top / "whole"
        done = call("new", self.slow, self.pair, "--out", whole, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        expected = first_twelve(whole / "table.tsv")
        for lines in (1, 2, 9, 25):
            with self.subTest(lines=lines):
                out = self.top / f"stop-{lines}"
                self.start_and_kill(out, lines)
                with open(out / "table.tsv", "a", encoding="utf-8") as table:
                    table.write("7\thalf a li")
                resumed = call("new", self.slow, self.pair, "--out", out, "--repo", self.repo)
                self.assertEqual(resumed.returncode, 0, resumed.stderr)
                self.assertEqual(first_twelve(out / "table.tsv"), expected)

    def test_files_it_did_not_make_are_still_there(self):
        out = self.top / "resume"
        self.start_and_kill(out, 2)
        mine = out / "trees" / "mine"
        mine.mkdir(parents=True, exist_ok=True)
        note = mine / "note.txt"
        note.write_text("keep me\n", "utf-8")
        resumed = call("new", self.slow, self.pair, "--out", out, "--repo", self.repo)
        self.assertEqual(resumed.returncode, 0, resumed.stderr)
        self.assertEqual([item.name for item in (out / "trees").iterdir()], ["mine"])
        self.assertEqual(note.read_text("utf-8"), "keep me\n")

        foreign = self.top / "foreign"
        foreign.mkdir()
        kept = foreign / "kept.txt"
        kept.write_text("foreign\n", "utf-8")
        refused = call("pairs", self.pair, self.only, "--out", foreign, "--repo", self.repo)
        self.assertEqual(refused.returncode, 2)
        self.assertEqual([item.name for item in foreign.iterdir()], ["kept.txt"])
        self.assertEqual(kept.read_text("utf-8"), "foreign\n")

    def test_a_line_is_written_before_the_next_run_starts(self):
        out = self.top / "serial"
        command = (
            'echo "$(wc -l < "$CHECKPROOF_OUT/../../table.tsv") '
            '$(ls -1 "$CHECKPROOF_OUT/../../trees" | wc -l)" >> "$CHECKPROOF_OUT/../../seen"; '
            + check("one")
        )
        checks = self.top / "serial_checks"
        checks.write_text(f"check:one\t{command}\n", "utf-8")
        done = call("pairs", self.pairs, checks, "--out", out, "--repo", self.repo, "--copies", "1")
        self.assertEqual(done.returncode, 0, done.stderr)
        seen = (out / "seen").read_text("utf-8").splitlines()
        self.assertEqual(seen, ["1 1", "2 1", "3 1", "4 1"])

    def test_two_programs_in_one_folder(self):
        out = self.top / "locked"
        out.mkdir()
        with open(out / "lock", "w", encoding="utf-8") as lock:
            fcntl.flock(lock, fcntl.LOCK_SH)
            done = call("pairs", self.pair, self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 2)

    def test_a_table_of_another_plan(self):
        out = self.top / "tampered"
        done = call("pairs", self.pair, self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(done.returncode, 0, done.stderr)
        table = out / "table.tsv"
        changed = table.read_text("utf-8").replace("\tbroken\t", "\trepaired\t", 1)
        table.write_text(changed, "utf-8")
        before = table.read_bytes()
        again = call("pairs", self.pair, self.only, "--out", out, "--repo", self.repo)
        self.assertEqual(again.returncode, 2)
        self.assertEqual(table.read_bytes(), before)

    def test_wrong_calls(self):
        c = self.commits
        dup_pair = self.top / "dup_pair"
        dup_pair.write_text(f"one\t{c[1]}\t{c[2]}\none\t{c[3]}\t{c[4]}\n", "utf-8")
        dup_check = self.top / "dup_check"
        dup_check.write_text(f"check:one\t{check('one')}\ncheck:one\t{check('fine')}\n", "utf-8")
        cases = (
            ("bad tip", ["good", "5", self.only, "--tip", "nothing"]),
            ("parent carry", ["pairs", self.pair, self.only, "--carry", "../x"]),
            ("missing carry", ["pairs", self.pair, self.only, "--carry", "tests/none.txt"]),
            ("new two checks", ["new", self.both, self.pair]),
            ("bad out-of", ["new", self.only, self.pair, "--out-of", c[1]]),
            ("carry hides repair", ["new", self.only, self.pair, "--carry", "one.txt", "--carry", "tests/one.txt"]),
            ("good zero", ["good", "0", self.only]),
            ("good too many", ["good", "1001", self.only]),
            ("tip twice", ["good", "2", self.only, "--tip", "HEAD", "--tip", "HEAD"]),
            ("dup pair", ["pairs", dup_pair, self.only]),
            ("dup check", ["pairs", self.pair, dup_check]),
            ("good began", ["good", "2", self.only, "--began", c[4]]),
            ("pairs good", ["pairs", self.pair, self.only, "--good", "3"]),
            ("copies zero", ["pairs", self.pair, self.only, "--copies", "0"]),
            ("copies too many", ["pairs", self.pair, self.only, "--copies", "101"]),
            ("seconds zero", ["pairs", self.pair, self.only, "--seconds", "0"]),
            ("seconds too many", ["pairs", self.pair, self.only, "--seconds", "86401"]),
        )
        for label, words in cases:
            with self.subTest(case=label):
                out = self.top / f"wrong-{label.replace(' ', '-')}"
                done = call(*words, "--out", out, "--repo", self.repo)
                self.assertEqual(done.returncode, 2, f"{label}: {done.stderr}")
                self.assertFalse((out / "table.tsv").exists())
                if label.startswith(("copies ", "seconds ")):
                    self.assertFalse((out / "plan.json").exists())
                    self.assertFalse((out / "store").exists())
                    self.assertFalse((out / "lock").exists())

        no_out = call("pairs", self.pair, self.only, "--repo", self.repo)
        self.assertEqual(no_out.returncode, 2)

    def test_a_wrong_more_changes_nothing(self):
        pair_out = self.top / "pair_out"
        self.assertEqual(call("pairs", self.pair, self.only, "--out", pair_out, "--repo", self.repo).returncode, 0)
        pair_table = (pair_out / "table.tsv").read_bytes()
        pair_plan = (pair_out / "plan.json").read_bytes()
        refused = call("more", "1", "--out", pair_out, "--repo", self.repo)
        self.assertEqual(refused.returncode, 2)
        self.assertEqual((pair_out / "table.tsv").read_bytes(), pair_table)
        self.assertEqual((pair_out / "plan.json").read_bytes(), pair_plan)

        good_out = self.top / "good_out"
        self.assertEqual(call("good", "2", self.only, "--out", good_out, "--repo", self.repo).returncode, 0)
        good_table = (good_out / "table.tsv").read_bytes()
        good_plan = (good_out / "plan.json").read_bytes()
        for extra in (("--carry", "one.txt"), ("--copies", "0"), ("--seconds", "0")):
            with self.subTest(extra=extra):
                refused = call("more", "1", "--out", good_out, "--repo", self.repo, *extra)
                self.assertEqual(refused.returncode, 2)
                self.assertEqual((good_out / "table.tsv").read_bytes(), good_table)
                self.assertEqual((good_out / "plan.json").read_bytes(), good_plan)
        retried = call("more", "1", "--out", good_out, "--repo", self.repo, "--copies", "1")
        self.assertEqual(retried.returncode, 0, retried.stderr)
        self.assertEqual(len((good_out / "table.tsv").read_text("utf-8").splitlines()), 4)


if __name__ == "__main__":
    unittest.main()
