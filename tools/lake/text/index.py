"""index.py CONFIG: the prose of transcripts and documents in one searchable file, cleaned before it is stored.

Reads what is new in the folders that CONFIG names, lets clean.py take keys and addresses out, and writes passages to text.db.
README.md has the words of CONFIG, the tables, what is not found and the exit codes.
"""

import collections
import contextlib
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
import pathlib
import re
import sqlite3
import stat
import sys
import time

DONE, USAGE, CONFIG, STATE, SOURCE, FULL, CLEANER, BUSY = 0, 1, 2, 3, 4, 5, 6, 7
INDEX_MOST = 5 * 10**9
LINE_MOST = 8 * 1024 * 1024
PASSAGE_MOST = 2048
PROJECT = re.compile(r"[A-Za-z0-9_.-]{1,64}")
REMINDER = re.compile(r"<system-reminder>.*?</system-reminder>", re.DOTALL)
FROM_PROGRAM = re.compile(r"\s*<(?:task-notification|local-command-[a-z]+|command-[a-z]+|bash-[a-z]+)>")
NOT_SPOKEN = ("isMeta", "isCompactSummary", "isApiErrorMessage")
TABLES = """
CREATE TABLE about(name TEXT PRIMARY KEY, value);
CREATE TABLE sources(id INTEGER PRIMARY KEY, entry TEXT, name TEXT, project TEXT, path TEXT, inode TEXT, changed INTEGER,
                     place INTEGER, refused INTEGER, UNIQUE(entry, name));
CREATE TABLE places(passage INTEGER PRIMARY KEY, source INTEGER, number INTEGER, origin TEXT, time_ms INTEGER,
                    UNIQUE(source, number));
CREATE VIRTUAL TABLE passages USING fts5(text, tokenize = "unicode61 tokenchars '_'");
INSERT INTO passages(passages, rank) VALUES('secure-delete', 1);
"""
MARK = """INSERT INTO sources(entry, name, project, inode, changed, place, refused) VALUES(?, ?, ?, ?, ?, ?, ?)
ON CONFLICT(entry, name) DO UPDATE SET inode = excluded.inode, changed = excluded.changed, place = excluded.place,
refused = refused + excluded.refused"""

Entry = collections.namedtuple("Entry", "kind project folder key")
Source = collections.namedtuple("Source", "entry name path inode size changed place")
Message = collections.namedtuple("Message", "origin time_ms text place refused")


def load(name):
    specification = importlib.util.spec_from_file_location(name, pathlib.Path(__file__).resolve().parent / (name + ".py"))
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    return module


clean = load("clean")


class Stop(Exception):
    """The run ends here, with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(message):
    print("text-index: " + message, file=sys.stderr)


def digest(*parts):
    return hashlib.sha256(b"\0".join(os.fsencode(part) for part in parts)).hexdigest()


def read_line(words, entries, line):
    word, *rest = line.split(None, 1)
    if word in ("index", "gitleaks") and rest and word not in words:
        words[word] = os.path.abspath(os.path.expanduser(rest[0].strip()))
        return
    parts = rest[0].split(None, 1) if rest else []
    if word not in READERS or len(parts) != 2 or not PROJECT.fullmatch(parts[0]):
        raise ValueError
    folder = os.path.abspath(os.path.expanduser(parts[1].strip()))
    entry = Entry(word, parts[0], folder, digest(word, parts[0], folder))
    if entry in entries:
        raise ValueError
    entries.append(entry)


def read_config(path):
    words, entries, number = {}, [], 0
    try:
        with open(path, encoding="utf-8") as stream:
            for number, line in enumerate(stream, 1):
                if line.strip() and not line.startswith("#"):
                    read_line(words, entries, line)
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    except ValueError:
        raise Stop(CONFIG, "configuration line %d is wrong" % number) from None
    if len(words) != 2:
        raise Stop(CONFIG, "the configuration needs one line `index` and one line `gitleaks`")
    return words, entries


def broken(error):
    raise error


def files_of(entry):
    """Paths of the plain files of an entry; links and folders that begin with a dot are left out."""
    found, ending = [], READERS[entry.kind][0]
    for folder, folders, names in os.walk(entry.folder, onerror=broken):
        folders[:] = [name for name in folders if not name.startswith(".")]
        paths = [os.path.join(folder, name) for name in names if name.lower().endswith(ending)]
        found += [path for path in paths if stat.S_ISREG(os.lstat(path).st_mode)]
    return sorted(found)


def time_of(row):
    try:
        return int(datetime.datetime.fromisoformat(row["timestamp"]).timestamp() * 1000)
    except (KeyError, TypeError, ValueError, OverflowError):
        return None


def as_message(row):
    """A message typed while the agent was busy stands in an attachment; here it gets the form of all others."""
    note = row.get("attachment")
    if row.get("type") != "attachment" or not isinstance(note, dict) or note.get("type") != "queued_command":
        return row
    sender = note.get("origin")
    typed = isinstance(sender, dict) and sender.get("kind") == "human"
    return {**note, "type": "user", "message": {"content": note.get("prompt")}} if typed else row


def spoken(row):
    """What the user or the assistant wrote in this row; empty for tool output, thinking and what the program put in."""
    row = as_message(row)
    message, sender = row.get("message"), row.get("origin")
    if row.get("type") not in ("user", "assistant") or not isinstance(message, dict) or any(row.get(name) for name in NOT_SPOKEN):
        return ""
    if isinstance(sender, dict) and sender.get("kind") != "human":
        return ""
    content = message.get("content")
    parts = content if isinstance(content, list) else [{"type": "text", "text": content}]
    texts = [part.get("text") for part in parts if isinstance(part, dict) and part.get("type") == "text"]
    text = REMINDER.sub("", "\n".join(text for text in texts if isinstance(text, str)))
    return "" if FROM_PROGRAM.match(text) else text.strip()


def message_of(line, place):
    try:
        row = json.loads(line if len(line) <= LINE_MOST else b"")
        origin = "assistant" if row.get("type") == "assistant" else "user"
        return Message(origin, time_of(row), spoken(row).encode("utf-8", "replace"), place, 0)
    except (ValueError, AttributeError, RecursionError):
        return Message(None, None, b"", place, 1)


def read_transcript(stream, source):
    """One message for each line that says something, and one without text at the end; a line without its end waits."""
    place = source.place
    stream.seek(place)
    while (line := stream.readline()).endswith(b"\n"):
        place += len(line)
        message = message_of(line, place)
        if message.text or message.refused:
            yield message
    yield Message(None, None, b"", place, 0)


def read_document(stream, source):
    text = stream.read(clean.BATCH_MOST + 1).decode("utf-8", "replace").encode("utf-8")
    yield Message("document", source.changed // 1000000, text, source.size, 0)


READERS = {"transcripts": (".jsonl", read_transcript), "documents": (".md", read_document)}


class Batch:
    """Messages that are cleaned in one go and stored in one transaction with the read positions behind them."""

    def __init__(self, database, program):
        self.database, self.program = database, program
        self.empty()

    def empty(self):
        self.messages, self.marks, self.fresh, self.size = [], {}, set(), 0

    def add(self, source, message, fresh):
        text = source.path + b"\n" + message.text
        good = len(text) <= clean.BATCH_MOST and b"\0" not in text
        if good and self.size + len(text) > clean.BATCH_MOST:
            self.store()
        if good and message.text:
            self.messages.append((source, message.origin, message.time_ms, text))
            self.size += len(text)
        refused = self.marks.get(source, (0, 0))[1] + message.refused + (not good)
        self.marks[source] = (message.place, refused)
        if fresh:
            self.fresh.add(source)

    def store(self):
        texts = clean.clean(self.program, [text for _, _, _, text in self.messages]) if self.messages else []
        with transaction(self.database):
            forget(self.database, [id_of(self.database, source) for source in self.fresh])
            for source, (place, refused) in self.marks.items():
                values = (source.entry.key, source.name, source.entry.project, source.inode, source.changed, place, refused)
                self.database.execute(MARK, values)
            for (source, origin, time_ms, _), text in zip(self.messages, texts):
                add_message(self.database, source, origin, time_ms, text)
        self.empty()


def commit(database):
    database.execute("COMMIT")


@contextlib.contextmanager
def transaction(database):
    database.execute("BEGIN IMMEDIATE")
    try:
        yield
        commit(database)
    except BaseException:
        if database.in_transaction:
            database.execute("ROLLBACK")
        raise


def passages_of(text):
    """At most PASSAGE_MOST bytes each, cut at line ends; a longer line is cut at a space, or else between two characters."""
    passage = b""
    for line in text.splitlines(keepends=True):
        if len(passage) + len(line) > PASSAGE_MOST:
            yield passage
            passage = b""
        while len(line) > PASSAGE_MOST:
            end = line.rfind(b" ", 1, PASSAGE_MOST) + 1 or PASSAGE_MOST
            end = next((place for place in range(end, end - 4, -1) if line[place] & 0xC0 != 0x80), end)
            yield line[:end]
            line = line[end:]
        passage += line
    yield passage


def forget(database, sources):
    """Takes sources out with every byte of their words: FTS5 keeps some words as marks between its pages until it is rebuilt."""
    removed = 0
    for source in sources:
        database.execute("DELETE FROM passages WHERE rowid IN (SELECT passage FROM places WHERE source = ?)", (source,))
        removed += database.execute("DELETE FROM places WHERE source = ?", (source,)).rowcount
        database.execute("DELETE FROM sources WHERE id = ?", (source,))
    if removed:
        database.execute("INSERT INTO passages(passages) VALUES('rebuild')")


def id_of(database, source):
    found = database.execute("SELECT id FROM sources WHERE entry = ? AND name = ?", (source.entry.key, source.name)).fetchone()
    return found[0] if found else None


def add_message(database, source, origin, time_ms, text):
    path, _, prose = text.partition(b"\n")
    place = id_of(database, source)
    database.execute("UPDATE sources SET path = ? WHERE id = ?", (path.decode("utf-8", "replace"), place))
    passage = database.execute("SELECT coalesce(max(passage), 0) FROM places").fetchone()[0]
    number = database.execute("SELECT coalesce(max(number), 0) FROM places WHERE source = ?", (place,)).fetchone()[0]
    for step, part in enumerate(filter(bytes.strip, passages_of(prose)), 1):
        words = part.decode("utf-8", "replace").strip()
        database.execute("INSERT INTO passages(rowid, text) VALUES(?, ?)", (passage + step, words))
        database.execute("INSERT INTO places VALUES(?, ?, ?, ?, ?)", (passage + step, place, number + step, origin, time_ms))


def source_of(database, entry, path):
    """The file with the position from which it must be read; None when there is nothing new in it."""
    state, inside = os.lstat(path), os.path.relpath(path, entry.folder)
    name, inode = digest(inside), str(state.st_ino)
    query = "SELECT inode, changed, place FROM sources WHERE entry = ? AND name = ?"
    old_inode, changed, place = database.execute(query, (entry.key, name)).fetchone() or (None, None, 0)
    same = inode == old_inode and place <= state.st_size and (entry.kind == "transcripts" or changed == state.st_mtime_ns)
    if same and place == state.st_size:
        return None
    start = place if same and entry.kind == "transcripts" else 0
    shown = os.fsencode(inside).replace(b"\n", b"?")
    return Source(entry, name, shown, inode, state.st_size, state.st_mtime_ns, start)


def read_file(batch, entry, path):
    source = source_of(batch.database, entry, path)
    if source is None:
        return
    with open(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        for step, message in enumerate(READERS[entry.kind][1](stream, source)):
            batch.add(source, message, source.place == 0 and step == 0)


def list_files(entries):
    """The files of each entry; None for an entry that cannot be read now."""
    listed = {}
    for entry in entries:
        try:
            listed[entry] = files_of(entry)
        except OSError:
            say("a folder of %s cannot be read; what the index has of it stays" % entry.project)
            listed[entry] = None
    return listed


def drop_gone(database, listed):
    """Takes out documents that are gone and entries the configuration no longer names; transcripts that are gone stay."""
    kept = {entry.key: None if files is None or entry.kind == "transcripts" else
            {digest(os.path.relpath(path, entry.folder)) for path in files} for entry, files in listed.items()}
    rows = database.execute("SELECT id, entry, name FROM sources").fetchall()
    gone = [place for place, entry, name in rows if entry not in kept or kept[entry] is not None and name not in kept[entry]]
    if gone:
        with transaction(database):
            forget(database, gone)


def update(database, program, entries):
    """Brings the index up to date; whether every source could be read."""
    listed, batch, whole = list_files(entries), Batch(database, program), True
    drop_gone(database, listed)
    for entry, path in ((entry, path) for entry, files in listed.items() for path in files or ()):
        try:
            read_file(batch, entry, path)
        except OSError:
            say("a file of %s could not be read" % entry.project)
            whole = False
    batch.store()
    return whole and None not in listed.values()


def rules_of(path):
    """The rules an index was built with; None when there is no index yet."""
    if not os.path.exists(path):
        return None
    with contextlib.closing(sqlite3.connect(path)) as database:
        if not database.execute("SELECT 1 FROM sqlite_schema WHERE name = 'about'").fetchone():
            return None
        return database.execute("SELECT value FROM about WHERE name = 'rules'").fetchone()[0]


def open_index(path, rules):
    database = sqlite3.connect(path, isolation_level=None)
    database.execute("PRAGMA secure_delete = ON")
    database.execute("PRAGMA temp_store = MEMORY")
    pages = INDEX_MOST // database.execute("PRAGMA page_size").fetchone()[0]
    database.execute("PRAGMA max_page_count = %d" % pages)
    if rules_of(path) is None:
        with transaction(database):
            for statement in filter(str.strip, TABLES.split(";\n")):
                database.execute(statement)
            database.execute("INSERT INTO about VALUES('rules', ?)", (rules,))
    return database


def remove(path):
    for name in (path, path + "-journal"):
        with contextlib.suppress(FileNotFoundError):
            os.unlink(name)


def choose(path, rules):
    """The index to write: the present one, or with other rules a new one beside it."""
    chosen = path if rules_of(path) in (None, rules) else path + ".new"
    if chosen == path or rules_of(chosen) not in (None, rules):
        remove(path + ".new")
    return chosen


def open_folder(path):
    """Makes the folder when it is missing, and takes its lock; the caller keeps the lock file open."""
    os.umask(0o077)
    try:
        if not os.path.isdir(path):
            os.mkdir(path, 0o700)
        if stat.S_IMODE(os.stat(path).st_mode) != 0o700:
            raise Stop(STATE, "the folder of the index must have mode 0700")
        lock = open(os.path.join(path, "lock"), "ab")
    except OSError:
        raise Stop(STATE, "the folder of the index cannot be used") from None
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        lock.close()
        raise Stop(BUSY, "another run is at work; nothing is changed") from None
    return lock


def write_index(path, rules, program, entries):
    chosen = choose(path, rules)
    with contextlib.closing(open_index(chosen, rules)) as database:
        whole = update(database, program, entries)
        if whole:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (time.time_ns() // 1000000,))
        counts = database.execute("SELECT (SELECT count(*) FROM places), count(*), total(refused) FROM sources").fetchone()
        print("%d passages of %d files; %d messages or documents refused: too long or damaged" % counts)
    if chosen != path and whole:
        os.replace(chosen, path)
    elif chosen != path:
        say("the index with the old rules stays until every source can be read")
    return DONE if whole else SOURCE


def run(config_path):
    words, entries = read_config(config_path)
    try:
        rules = digest(clean.version(words["gitleaks"]), clean.RULES.read_bytes())
        with open_folder(words["index"]):
            return write_index(os.path.join(words["index"], "text.db"), rules, words["gitleaks"], entries)
    except clean.Unclean as error:
        raise Stop(CLEANER, "%s; this batch is not stored" % error) from None
    except sqlite3.Error as error:
        if getattr(error, "sqlite_errorcode", 0) == sqlite3.SQLITE_FULL:
            raise Stop(FULL, "the index is full; what was stored before stays") from None
        raise Stop(STATE, "the index cannot be used") from None
    except OSError:
        raise Stop(STATE, "the index or the rules cannot be used") from None


def main(arguments):
    if len(arguments) != 1:
        say("index.py CONFIG")
        return USAGE
    try:
        return run(arguments[0])
    except Stop as stop:
        say(str(stop))
        return stop.code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
