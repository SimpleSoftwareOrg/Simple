"""An invented home with rows of commands and a log of the build queue, and a program that is killed at a chosen step."""

import contextlib
import io
import os
import pathlib
import signal
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import duckdb

import lake
import lake_files

MINUTE = 60000
HOUR = 60 * MINUTE
DAY = 24 * HOUR
NOW = 1700000000000 // DAY * DAY + 12 * HOUR
MARKER = "secretmarker"
PROGRAMS = os.environ.get("LAKE_PROGRAMS", "")


def day_of(at):
    return time.strftime("%Y%m%d", time.gmtime(at // 1000))


def stamp(at):
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(at // 1000))


def row(phase, name, at, kind="", background="", size="", exit_word="", task="", session="s", agent=""):
    return "\t".join((phase, name, str(at), session, agent, background, kind, "", str(size), exit_word, task))


def start(name, at, kind="make", background="0", **more):
    return row("start", name, at, kind=kind, background=background, size=9, **more)


def end(name, at, exit_word="0", size=5):
    return row("end", name, at, exit_word=exit_word, size=size)


def job(command, asked=NOW - HOUR, waited=MINUTE, ran=MINUTE, code=0, slot="1", lane="blue", more=("",)):
    """`more` are the columns after the command."""
    return "\t".join((stamp(asked), stamp(asked + waited), stamp(asked + waited + ran), str(code), "100", "99", slot, lane, command) + more)


class Home(unittest.TestCase):
    def setUp(self):
        if not os.path.isfile(os.path.join(PROGRAMS, "command-kind")):
            raise RuntimeError("set LAKE_PROGRAMS to the folder of the built program command-kind")
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        self.lake = self.home / "lake"
        (self.home / "state" / "rows").mkdir(parents=True)
        self.configure()

    def configure(self, *lines, base=("lake HOME/lake", "free 1", "state HOME/state", "jobs HOME/jobs.tsv", "programs PROGRAMS",
                                      "front quick:", "again short, ended:", "cut 40")):
        text = "".join(line + "\n" for line in base + lines)
        (self.home / "lake.conf").write_text(text.replace("HOME", str(self.home)).replace("PROGRAMS", PROGRAMS), encoding="utf-8")

    def rows(self, *lines, end_of_file=""):
        """The rows in the day files of their times, in this order."""
        days = {}
        for line in lines:
            days.setdefault(day_of(int(line.split("\t")[2])), []).append(line + "\n")
        for day, texts in days.items():
            (self.home / "state" / "rows" / ("commands-%s.tsv" % day)).write_text("".join(texts) + end_of_file, encoding="utf-8")

    def jobs(self, *lines):
        (self.home / "jobs.tsv").write_text("".join(line + "\n" for line in lines), encoding="utf-8")

    def run_lake(self, *words, now=NOW):
        """The exit code; what was printed is kept in out and err."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                code = lake.run([str(self.home / "lake.conf")] + list(words), now)
            except lake.Stop as stop:
                lake.say(str(stop))
                code = stop.code
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def do_import(self, now=NOW):
        self.assertEqual(self.run_lake("import", now=now), lake.DONE, self.err)

    def ask(self, query):
        """The rows of the answer as texts, without the names of the columns."""
        path = self.home / "query.sql"
        path.write_text(query, encoding="utf-8")
        self.assertEqual(self.run_lake("ask", str(path)), lake.DONE, self.err)
        return [tuple(line.split("\t")) for line in self.out.splitlines()[1:]]

    def files(self, pattern="*/*/*.parquet"):
        return {str(path.relative_to(self.lake)): path.read_bytes() for path in sorted(self.lake.glob(pattern))}


class Killer:
    """Stands for the module `os`: the power goes at step number `left`. Of a file that was not synced only a half stays."""

    STEPS = ("open", "fsync", "replace", "unlink", "makedirs")

    def __init__(self, left):
        self.left = left
        self.paths, self.unsafe = {}, set()

    def __getattr__(self, name):
        real = getattr(os, name)
        return (lambda *words, **more: self.step(name, real, *words, **more)) if name in self.STEPS else real

    def step(self, name, real, *words, **more):
        self.count()
        result = real(*words, **more)
        if name == "open":
            self.paths[result] = words[0]
        elif name == "fsync":
            self.unsafe.discard(self.paths[words[0]])
        elif name == "replace" and words[0] in self.unsafe:
            self.unsafe.remove(words[0])
            self.unsafe.add(words[1])
        elif name == "unlink":
            self.unsafe.discard(words[0])
        return result

    def count(self):
        self.left -= 1
        if self.left < 0:
            for path in self.unsafe:
                if os.path.exists(path):
                    os.truncate(path, os.path.getsize(path) // 2)
            os.kill(os.getpid(), signal.SIGKILL)

    def writes(self, path, real, *words, **more):
        """A step that writes a file: before it nothing is there, after it the file is not safe yet."""
        self.count()
        self.unsafe.add(path)
        return real(*words, **more)


def run_killed(arguments, now, left):
    """The whole program, killed at step `left`. Its code is 0 when it had fewer steps."""
    killer = Killer(left)
    write_parquet = lake_files.write_parquet
    lake_files.os = killer
    lake_files.open = lambda path, mode="r", **more: (killer.writes(path, open, path, mode, **more) if "w" in mode else
                                                      open(path, mode, **more))
    lake_files.write_parquet = lambda connection, query, path: killer.writes(path, write_parquet, connection, query, path)
    return lake.run(arguments, now)


if __name__ == "__main__":
    sys.exit(run_killed(sys.argv[3:], int(sys.argv[1]), int(sys.argv[2])))
