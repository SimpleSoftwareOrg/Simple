"""Tests of what a check command prints, timeouts, and output size limits."""

import os
import pathlib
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
from proof_kit import KEY, check, planted

PROGRAM = TOOLS / "checkproof.py"
VERSION = "0" * 63 + "7"


def call(*words):
    return subprocess.run(
        [sys.executable, "-I", "-B", str(PROGRAM), *map(str, words)],
        capture_output=True,
        text=True,
        check=False,
    )


def check_line(name="check:one", version=VERSION, key="-", findings="0", said="green", extra=()):
    return "\t".join(["check", name, version, key, "-", "-", "1", findings, said, "trial", *extra])


def block(*lines, count=None, state="not complete"):
    end = f"end\t{len(lines) if count is None else count}\t{state}"
    return "\n".join(["question", *lines, end]) + "\n"


class ProofSaidTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(prefix="checkproof-said-")
        self.addCleanup(self.scratch.cleanup)
        self.top = pathlib.Path(self.scratch.name)
        self.repo = self.top / "repo"
        self.commits = planted(self.repo)
        c = self.commits
        self.pair = self.top / "pair"
        self.pair.write_text(f"one\t{c[1]}\t{c[2]}\n", "utf-8")

    def run_command(self, name, command, *extra):
        checks = self.top / f"checks-{name}"
        checks.write_text(f"check:one\t{command}\n", "utf-8")
        out = self.top / f"out-{name}"
        done = call("pairs", self.pair, checks, "--out", out, "--repo", self.repo, *extra)
        rows = [line.split("\t") for line in (out / "table.tsv").read_text("utf-8").splitlines()[1:]]
        return done, out, rows

    def test_a_command_that_says_nothing_is_not_green(self):
        for index, command in enumerate(("true", "false", "echo all green", "exit 0")):
            with self.subTest(command=command):
                done, _, rows = self.run_command(f"empty-{index}", command)
                self.assertEqual(done.returncode, 1, done.stderr)
                self.assertEqual([row[11] for row in rows], ["machine failed", "machine failed"])
                self.assertIn("check:one: 0 caught, 0 not caught, 0 blocked a good repair, 1 no answer", done.stdout)

    def test_a_block_that_does_not_fit(self):
        good = check_line()
        cases = (
            ("wrong count", block(good, count=2)),
            ("no end", "question\n" + good + "\n"),
            ("other name", block(check_line(name="check:other"))),
            ("two lines", block(good, good)),
            ("two blocks", block(good) + block(good)),
            ("nine fields", block("\t".join(good.split("\t")[:-1]))),
            ("red with zero findings", block(check_line(key=KEY, findings="0", said="red"))),
            ("green with key", block(check_line(key=KEY, findings="0", said="green"))),
            ("unknown word", block(check_line(said="fine"))),
        )
        for label, text in cases:
            with self.subTest(case=label):
                self.assertEqual(proof_run.said_by(text, "check:one"), proof_run.NOTHING_READ)

    def test_a_block_between_other_lines(self):
        line = check_line(key=KEY, findings="1", said="red")
        text = "\n".join([
            "building target",
            "question",
            "compiler warning",
            line,
            "more build output",
            "end\t1\tnot complete",
            "done",
        ]) + "\n"
        self.assertEqual(
            proof_run.said_by(text, "check:one"),
            proof_run.Answer(VERSION, KEY, "1", "red"),
        )

    def test_a_slow_command_is_killed(self):
        command = 'echo $$ > "$CHECKPROOF_OUT/pid"; ' + check("one").replace("exit 1", "sleep 30")
        started = time.monotonic()
        done, out, rows = self.run_command("slow", command, "--seconds", "1")
        elapsed = time.monotonic() - started
        self.assertLess(elapsed, 10.0)
        self.assertEqual(done.returncode, 1, done.stderr)
        self.assertEqual([row[11] for row in rows], ["machine failed", "machine failed"])
        self.assertIn("check:one: 0 caught, 0 not caught, 0 blocked a good repair, 1 no answer", done.stdout)
        for number in (1, 2):
            pid = int((out / "outputs" / str(number) / "pid").read_text("utf-8").strip())
            with self.assertRaises(ProcessLookupError):
                os.kill(pid, 0)

    def test_too_much_output(self):
        path = self.top / "huge.stdout"
        head = block(check_line()).encode("utf-8")
        pad_size = proof_run.MOST_BYTES + 1 - len(head)
        path.write_bytes(head + (b"x" * pad_size))
        self.assertEqual(proof_run.read_answer(path, "check:one"), proof_run.NOTHING_READ)


if __name__ == "__main__":
    unittest.main()
