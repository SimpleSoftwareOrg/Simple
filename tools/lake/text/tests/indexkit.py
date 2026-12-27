"""The index of a made-up home folder, for test_clean.py, test_index.py and test_things.py."""

import contextlib
import io
import json
import os
import pathlib
import sqlite3
import tempfile
import unittest

import textkit

index = textkit.load("index")
clean = index.clean
SHOWN = """SELECT project, path, number, origin, time_ms, text FROM places JOIN sources ON sources.id = places.source
JOIN passages ON passages.rowid = places.passage ORDER BY project, path, number"""


def said(role, content, **more):
    row = {"type": role, "timestamp": "2026-01-02T03:04:05.678Z", "message": {"role": role, "content": content}, **more}
    return json.dumps(row) + "\n"


def spoken(role, text):
    return said(role, [{"type": "text", "text": text}])


def thing_line(thing_id, project="amber", kind="ticket", title="a title", text="some words",
               author="agent", time_ms=1767323045678, state="open", link=None, replaced_by=None, **more):
    row = {"id": thing_id, "kind": kind, "project": project, "title": title, "author": author, "text": text, **more}
    if time_ms is not None:
        row["time_ms"] = time_ms
    if state is not None:
        row["state"] = state
    if link is not None:
        row["link"] = link
    if replaced_by is not None:
        row["replaced_by"] = replaced_by
    return json.dumps(row) + "\n"


def stop(error):
    raise error


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.place = self.home / "index"
        self.config = self.home / "text.conf"
        for owner, name in ((index, "INDEX_MOST"), (index, "commit"), (clean, "RULES"), (clean, "BATCH_MOST")):
            self.addCleanup(setattr, owner, name, getattr(owner, name))

    def stub_clean(self):
        self.addCleanup(setattr, clean, "clean", clean.clean)
        self.addCleanup(setattr, clean, "version", clean.version)
        clean.clean = lambda program, texts: texts
        clean.version = lambda program: b"1"

    def configure(self, *lines):
        gitleaks = textkit.GITLEAKS or "/invented/stub"
        lines = ("# invented", "", "index HOME/index", "gitleaks " + gitleaks, *lines)
        self.config.write_text("".join(line.replace("HOME", str(self.home)) + "\n" for line in lines), encoding="utf-8")

    def run_index(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = index.main([str(self.config)])
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def good(self):
        self.assertEqual(self.run_index(), index.DONE, self.err)

    def db(self):
        return contextlib.closing(sqlite3.connect(self.place / "text.db"))

    def stored(self, word):
        """Whether the bytes of a word stand in any file of the index or of a folder inside it, in capitals or not. It never passes over
        anything: a folder that cannot be read, a link and whatever else is no file make the test fail."""
        needle, found = word.encode("utf-8").lower(), False
        for folder, folders, files in os.walk(self.place, onerror=stop):
            for path in (pathlib.Path(folder) / name for name in folders + files):
                self.assertFalse(path.is_symlink(), path)
                if not path.is_dir():
                    self.assertTrue(path.is_file(), path)
                    found = needle in path.read_bytes().lower() or found
        return found

    def hits(self, words):
        with self.db() as database:
            return database.execute("SELECT count(*) FROM passages WHERE passages MATCH ?", (words,)).fetchone()[0]


class Things(Home):
    def setUp(self):
        super().setUp()
        self.things = self.home / "things"
        self.things.mkdir()
        self.configure("things HOME/things")

    def put(self, name, content, root=None):
        path = (root or self.things) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(content, bytes):
            path.write_bytes(content)
        else:
            path.write_text(content, encoding="utf-8")
        return path

    def about(self, source, read_ms, folder=None):
        self.put("about.json", json.dumps({"source": source, "read_ms": read_ms}) + "\n", root=folder)


class Talk(Home):
    def setUp(self):
        super().setUp()
        self.talk, self.notes = self.home / "talk", self.home / "notes"
        self.talk.mkdir()
        self.notes.mkdir()
        self.configure("transcripts amber HOME/talk", "documents birch HOME/notes")

    def write(self, name, *rows):
        with open(self.talk / name, "a", encoding="utf-8") as stream:
            stream.write("".join(rows))

    def note(self, name, text):
        (self.notes / name).parent.mkdir(parents=True, exist_ok=True)
        (self.notes / name).write_text(text, encoding="utf-8")

    def rows(self, name="text.db"):
        with contextlib.closing(sqlite3.connect(self.place / name)) as database:
            return database.execute(SHOWN).fetchall()

    def texts(self):
        return [row[-1] for row in self.rows()]
