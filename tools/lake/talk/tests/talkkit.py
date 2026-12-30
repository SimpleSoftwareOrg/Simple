"""What test_talk.py stands on: invented records of both programs, a made-up gitleaks, and a look at every written byte."""

import contextlib
import importlib.util
import io
import json
import os
import pathlib
import sqlite3
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("talk", HERE.parent / "talk.py")
talk = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(talk)

KEY = "made-up-key-0123456789"
MOMENT = "2026-01-02T03:04:05Z"
MOMENT_MS = 1767323045000
GITLEAKS = """#!%s -I
import json, sys
lines = sys.stdin.buffer.read().split(b"\\n")
rules = {b"ya29.made-up-by-the-text-index-0123456789": "google-access-token", b"made-up-key-0123456789": "made-up"}
print(json.dumps([{"RuleID": rule, "StartLine": number, "EndLine": number} for number, line in enumerate(lines, 1)
                  for sign, rule in rules.items() if sign in line]))
sys.exit(7)
"""
TABLES = """PRAGMA journal_mode = %s;
CREATE TABLE account(id TEXT, email TEXT, access_token TEXT);
CREATE TABLE credential(id TEXT, value TEXT);
CREATE TABLE session_message(id TEXT PRIMARY KEY, session_id TEXT NOT NULL, type TEXT NOT NULL, seq INTEGER NOT NULL,
                             time_created INTEGER NOT NULL, time_updated INTEGER NOT NULL, data TEXT NOT NULL);
INSERT INTO account VALUES('a', 'planted-address', 'planted-token');
INSERT INTO credential VALUES('c', 'planted-credential');
"""
WRITER = """import sqlite3, sys
database = sqlite3.connect(sys.argv[1], isolation_level=None, timeout=0)
insert = "INSERT INTO session_message VALUES(?, 'ses_two', 'user', ?, 1767323045000, 1767323045000, '{\\"text\\":\\"Written while it is read.\\"}')"
for number, line in enumerate(sys.stdin, 1):
    try:
        database.execute(insert, ("w%d" % number, number))
        print("written", flush=True)
    except sqlite3.Error as error:
        print(error, flush=True)
"""


def ordered(text):
    return "<USER_REQUEST>\n%s\n</USER_REQUEST>\n<ADDITIONAL_METADATA>\nPut in by the program.\n</ADDITIONAL_METADATA>" % text


def step(kind, content=None, **more):
    row = {"type": kind, "status": "DONE", "created_at": MOMENT, **more}
    return row if content is None else {**row, "content": content}


def said(*parts):
    return {"content": [dict(zip(("type", "text"), part)) for part in parts]}


LAMP = (step("USER_INPUT", ordered("Move the lamp.\nKeep the old one.")), step("PLANNER_RESPONSE", thinking="A thought.", tool_calls=[]),
        step("GENERIC", "Output of a tool."), step("PLANNER_RESPONSE", "The lamp stands left.", thinking="A thought."),
        step("SYSTEM_MESSAGE", "A reminder."))
DOOR = (("user", {"text": "Paint the door."}), ("assistant", said(("reasoning", "A thought."), ("text", "First."), ("tool", "Output."), ("text", "Second."))),
        ("synthetic", {"text": "Put in by the program."}), ("idle", {}), ("assistant", said(("tool", "Output."))))


class Mirror:
    """A file that also keeps what is written to it, so that nothing is missed when it is renamed or removed."""

    def __init__(self, stream, kept):
        self.stream, self.kept = stream, kept

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.stream.close()

    def __getattr__(self, name):
        return getattr(self.stream, name)

    def write(self, content):
        self.kept.append(content)
        return self.stream.write(content)


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name).resolve()
        self.out, self.steps, self.database = self.home / "out", self.home / "steps", self.home / "talk 1.db"
        self.steps.mkdir()
        (self.home / "gitleaks").write_text(GITLEAKS % sys.executable, encoding="ascii")
        (self.home / "gitleaks").chmod(0o700)
        self.configure("antigravity amber STEPS")

    def configure(self, *lines):
        text = "\n".join(["# invented", "", "out OUT", "gitleaks %s" % (self.home / "gitleaks"), *lines, ""])
        text = text.replace("OUT", str(self.out)).replace("STEPS", str(self.steps)).replace("DATABASE", str(self.database))
        (self.home / "talk.conf").write_text(text, encoding="utf-8")

    def session(self, name, *rows, whole=None, end="\n"):
        """Writes the step file of a session; `whole` has the rows of the second file."""
        folder = self.steps / "brain" / name / ".system_generated" / "logs"
        folder.mkdir(parents=True, exist_ok=True)
        lines = [json.dumps({"step_index": number, **row}) if isinstance(row, dict) else row for number, row in enumerate(rows)]
        (folder / "transcript.jsonl").write_text("\n".join(lines) + end, encoding="utf-8")
        if whole:
            (folder / "transcript_full.jsonl").write_text("\n".join(map(json.dumps, whole)) + "\n", encoding="utf-8")

    def messages(self, session, *rows, mode="WAL"):
        """Adds messages to the database, which is made when it is missing."""
        fresh = not self.database.exists()
        with contextlib.closing(sqlite3.connect(self.database)) as database:
            if fresh:
                database.executescript(TABLES % mode)
            for number, (kind, data) in enumerate(rows, 1):
                values = ("%s-%d" % (session, number), session, kind, number, MOMENT_MS, MOMENT_MS, json.dumps(data))
                database.execute("INSERT INTO session_message VALUES(?, ?, ?, ?, ?, ?, ?)", values)
            database.commit()

    def writer(self):
        """Another process that holds the database open; each call of the answer writes one message and tells what came of it."""
        process = subprocess.Popen([sys.executable, "-I", "-c", WRITER, str(self.database)], stdin=subprocess.PIPE,
                                   stdout=subprocess.PIPE, text=True)
        self.addCleanup(process.communicate)

        def write():
            process.stdin.write("\n")
            process.stdin.flush()
            return process.stdout.readline().strip()
        return write

    def bytes_of_database(self):
        """The bytes of the database and its two side files. Only while this process has it not open."""
        return {end: pathlib.Path(str(self.database) + end).read_bytes() for end in ("", "-wal", "-shm")}

    def run_it(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = talk.main([str(self.home / "talk.conf")])
        self.printed, self.err = out.getvalue(), err.getvalue()
        return code

    def watch(self):
        """The bytes of every file that the program opens for writing from now on, and the paths of those files."""
        kept, paths = [], []

        def watched(path, mode="r", **more):
            stream = open(path, mode, **more)
            if not set(mode) & set("wax+"):
                return stream
            paths.append(str(path))
            return Mirror(stream, kept)
        talk.open = watched
        self.addCleanup(delattr, talk, "open")
        return kept, paths

    def files(self):
        return {str(path.relative_to(self.out)): path.read_bytes() for path in sorted(self.out.rglob("*.jsonl"))}

    def rows(self):
        return [json.loads(line) for content in self.files().values() for line in content.split(b"\n") if line]
