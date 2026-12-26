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
import math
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
SCHEMA = "2"
TIME_END = 253402300800000
ID_MOST, TITLE_MOST, LINK_MOST, STATE_MOST, ABOUT_NAME_MOST, TEXT_MOST = 128, 200, 300, 16, 128, 1024 * 1024
KINDS = ("ticket", "review", "commit", "decision", "document", "note", "message")
AUTHORS = ("owner", "agent", "program", "outside")
SIGNS = re.compile(r"[!-~]+")
STATE_WORD = re.compile(r"[a-z]{1,16}")
LINE_SIGNS = re.compile("[\x00-\x1f\x7f\x85\u2028\u2029]")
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
CREATE TABLE things(source INTEGER PRIMARY KEY, project TEXT, id TEXT, title TEXT, state TEXT, link TEXT,
                    replaced_by TEXT, author TEXT, digest TEXT, UNIQUE(project, id));
CREATE TABLE feeds(entry TEXT, id TEXT, path TEXT, name TEXT, read_ms INTEGER, PRIMARY KEY(entry, id));
CREATE VIRTUAL TABLE passages USING fts5(text, tokenize = "unicode61 tokenchars '_'");
INSERT INTO passages(passages, rank) VALUES('secure-delete', 1);
"""
MARK = """INSERT INTO sources(entry, name, project, inode, changed, place, refused) VALUES(?, ?, ?, ?, ?, ?, ?)
ON CONFLICT(entry, name) DO UPDATE SET inode = excluded.inode, changed = excluded.changed, place = excluded.place,
refused = refused + excluded.refused"""

Entry = collections.namedtuple("Entry", "kind project folder key")
Source = collections.namedtuple("Source", "entry name path inode size changed place")
Message = collections.namedtuple("Message", "origin time_ms text place refused")
Thing = collections.namedtuple("Thing", "entry project id kind title time_ms state link replaced_by author text digest")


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
    if word == "things":
        if not rest:
            raise ValueError
        folder = os.path.abspath(os.path.expanduser(rest[0].strip()))
        entry = Entry(word, "", folder, digest(word, "", folder))
        if entry in entries:
            raise ValueError
        entries.append(entry)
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


def walk_entry(entry, ending, also=None):
    """Regular files ending in ending (and optional exact name also); links and dot-folders are left out."""
    found, extra = [], []
    for folder, folders, names in os.walk(entry.folder, onerror=broken):
        folders[:] = [name for name in folders if not name.startswith(".")]
        for name in names:
            path = os.path.join(folder, name)
            if name.lower().endswith(ending) and stat.S_ISREG(os.lstat(path).st_mode):
                found.append(path)
            elif also and name == also and stat.S_ISREG(os.lstat(path).st_mode):
                extra.append(path)
    return sorted(found), sorted(extra)


def files_of(entry):
    """Paths of the plain files of an entry; links and folders that begin with a dot are left out."""
    ending = ".things.jsonl" if entry.kind == "things" else READERS[entry.kind][0]
    return walk_entry(entry, ending)[0]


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
        database.execute("DELETE FROM things WHERE source = ?", (source,))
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


def once(pairs):
    found = dict(pairs)
    if len(found) != len(pairs):
        raise ValueError
    return found


def valid_text(value, most, single_line=False, needed=True):
    if value is None and not needed:
        return ""
    if not isinstance(value, str) or (single_line and LINE_SIGNS.search(value)):
        raise ValueError
    if len(value.encode("utf-8")) > most or "\0" in value:
        raise ValueError
    return value


def valid_link(value):
    if value == "":
        raise ValueError
    return valid_text(value, LINK_MOST, single_line=True, needed=False)


def valid_token(value, most, pattern=SIGNS, needed=True):
    if value is None and not needed:
        return ""
    if not isinstance(value, str) or not pattern.fullmatch(value) or len(value.encode("utf-8")) > most:
        raise ValueError
    return value


def valid_time(value, needed=False):
    if value is None and not needed:
        return None
    if type(value) is not int or not 0 <= value < TIME_END:
        raise ValueError
    return value


def no_surrogate_or_nul(value):
    stack = [value]
    while stack:
        item = stack.pop()
        if isinstance(item, str):
            if "\0" in item:
                raise ValueError
            item.encode("utf-8")
        elif isinstance(item, float) and not math.isfinite(item):
            raise ValueError
        elif isinstance(item, dict):
            stack.extend(item.keys())
            stack.extend(item.values())
        elif isinstance(item, list):
            stack.extend(item)


def thing_of(entry, line):
    """A validated Thing from one line of *.things.jsonl, or None when it breaks a rule."""
    if line.endswith(b"\r\n"):
        raw = line[:-2]
    elif line.endswith(b"\n"):
        raw = line[:-1]
    else:
        raw = line
    if len(raw) > LINE_MOST or b"\0" in raw:
        return None
    try:
        row = json.loads(raw.decode("utf-8"), object_pairs_hook=once)
        if not isinstance(row, dict):
            return None
        no_surrogate_or_nul(row)
        kind, author = row.get("kind"), row.get("author")
        if kind not in KINDS or author not in AUTHORS:
            raise ValueError
        return Thing(entry, valid_token(row.get("project"), 64, PROJECT), valid_token(row.get("id"), ID_MOST), kind,
                     valid_text(row.get("title"), TITLE_MOST, single_line=True), valid_time(row.get("time_ms")),
                     valid_token(row.get("state"), STATE_MOST, STATE_WORD, needed=False),
                     valid_link(row.get("link")),
                     valid_token(row.get("replaced_by"), ID_MOST, needed=False), author,
                     valid_text(row.get("text"), TEXT_MOST), hashlib.sha256(raw).hexdigest())
    except (ValueError, UnicodeDecodeError, RecursionError):
        return None


def about_of(path):
    """(source, read_ms) from an about.json file."""
    with open(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        raw = stream.read(clean.BATCH_MOST + 1)
    if len(raw) > clean.BATCH_MOST:
        raise ValueError
    row = json.loads(raw.decode("utf-8"), object_pairs_hook=once)
    if not isinstance(row, dict):
        raise ValueError
    no_surrogate_or_nul(row)
    name = valid_text(row.get("source"), ABOUT_NAME_MOST, single_line=True)
    if not name:
        raise ValueError
    return name, valid_time(row.get("read_ms"), needed=True)


def add_thing(database, thing, title_bytes, link_bytes, body_bytes):
    title = title_bytes.decode("utf-8", "replace")
    link = link_bytes.decode("utf-8", "replace")
    cursor = database.execute(
        "INSERT INTO sources(entry, name, project, path, inode, changed, place, refused) VALUES(?, ?, ?, '', '', 0, 0, 0)",
        (thing.entry.key, digest(thing.project, thing.id), thing.project))
    source_id = cursor.lastrowid
    database.execute("INSERT INTO things VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)",
                     (source_id, thing.project, thing.id, title, thing.state, link, thing.replaced_by, thing.author, thing.digest))
    prose = b"\n".join(part for part in (title_bytes, body_bytes) if part)
    passage = database.execute("SELECT coalesce(max(passage), 0) FROM places").fetchone()[0]
    for step, part in enumerate(filter(bytes.strip, passages_of(prose)), 1):
        words = part.decode("utf-8", "replace").strip()
        database.execute("INSERT INTO passages(rowid, text) VALUES(?, ?)", (passage + step, words))
        database.execute("INSERT INTO places VALUES(?, ?, ?, ?, ?)", (passage + step, source_id, step, thing.kind, thing.time_ms))


class ThingBatch:
    """Changed things cleaned in separate calls per field (title, link and text) and stored in one transaction."""

    def __init__(self, database, program):
        self.database, self.program = database, program
        self.empty()

    def empty(self):
        self.items, self.replace, self.size = [], [], 0

    def add(self, thing, old_source):
        fields = [thing.title.encode("utf-8"), thing.link.encode("utf-8"), thing.text.encode("utf-8")]
        cost = sum(map(len, fields))
        if self.items and self.size + cost > clean.BATCH_MOST:
            self.store()
        self.items.append((thing, fields))
        if old_source is not None:
            self.replace.append(old_source)
        self.size += cost

    def store(self):
        if not self.items:
            return
        columns = []
        for col in range(3):
            entries = [(idx, fields[col]) for idx, (_, fields) in enumerate(self.items) if fields[col]]
            if entries:
                result = clean.clean(self.program, [field for _, field in entries])
                columns.append({idx: value for (idx, _), value in zip(entries, result)})
            else:
                columns.append({})
        with transaction(self.database):
            forget(self.database, self.replace)
            for idx, (thing, _) in enumerate(self.items):
                title, link, body = (columns[col].get(idx, b"") for col in range(3))
                add_thing(self.database, thing, title, link, body)
        self.empty()


def list_files(entries):
    """The files (and for things, about.json files) of each entry; None for an entry that cannot be read now."""
    listed, abouts = {}, {}
    for entry in entries:
        try:
            if entry.kind == "things":
                listed[entry], abouts[entry] = walk_entry(entry, ".things.jsonl", "about.json")
            else:
                listed[entry] = files_of(entry)
        except OSError:
            say("a folder of %s cannot be read; what the index has of it stays" % (entry.project or entry.folder))
            listed[entry] = None
            if entry.kind == "things":
                abouts[entry] = None
    return listed, abouts


def read_things_entry(entry, paths, about_paths):
    """Reads all *.things.jsonl and about.json of one things folder; None if a *.things.jsonl cannot be read."""
    mine, counts, refused, whole = {}, collections.Counter(), 0, True
    for path in paths:
        try:
            with open(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
                for line in stream:
                    thing = thing_of(entry, line)
                    if thing is None:
                        refused += 1
                    else:
                        key = (thing.project, thing.id)
                        mine[key] = thing
                        counts[key] += 1
        except OSError:
            say("a file of %s could not be read; what the index has of it stays" % entry.folder)
            return None, None, 0, [], set(), False
    feeds, bad_feeds = [], set()
    for path in about_paths:
        relpath = os.path.relpath(path, entry.folder)
        feed_id = digest(relpath)
        try:
            name, read_ms = about_of(path)
            feeds.append((entry.key, feed_id, os.fsencode(relpath).replace(b"\n", b"?"), name, read_ms))
        except (OSError, ValueError, UnicodeDecodeError, RecursionError):
            say("about.json %s could not be read" % relpath)
            bad_feeds.add(feed_id)
            whole = False
    return mine, counts, refused, feeds, bad_feeds, whole


def clean_feeds(program, feeds):
    cleaned, chunk, size = [], [], 0
    for feed in feeds:
        raw = feed[2]
        if chunk and size + len(raw) > clean.BATCH_MOST:
            cleaned.extend(clean.clean(program, chunk))
            chunk, size = [], 0
        chunk.append(raw)
        size += len(raw)
    if chunk:
        cleaned.extend(clean.clean(program, chunk))
    return [(entry_key, feed_id, path.decode("utf-8", "replace"), name, read_ms)
            for (entry_key, feed_id, _, name, read_ms), path in zip(feeds, cleaned)]


def update_feeds(database, entry_key, about_paths, folder, feeds, bad_feeds):
    kept = {digest(os.path.relpath(path, folder)) for path in about_paths}
    with transaction(database):
        stored = [row[0] for row in database.execute("SELECT id FROM feeds WHERE entry = ?", (entry_key,)).fetchall()]
        for feed_id in stored:
            if feed_id not in kept and feed_id not in bad_feeds:
                database.execute("DELETE FROM feeds WHERE entry = ? AND id = ?", (entry_key, feed_id))
        database.executemany("INSERT OR REPLACE INTO feeds VALUES(?, ?, ?, ?, ?)", feeds)


def update_things(database, program, entries, listed, abouts):
    """Updates all things entries and feeds; returns (whole, refused_count)."""
    thing_entries = [entry for entry in entries if entry.kind == "things"]
    if not thing_entries:
        return True, 0
    ready, kept_entries, refused, whole = [], set(), 0, True
    for entry in thing_entries:
        if listed[entry] is None:
            whole = False
            continue
        mine, counts, count, feeds, bad_feeds, entry_whole = read_things_entry(entry, listed[entry], abouts[entry])
        whole = whole and entry_whole
        if mine is None:
            continue
        kept_entries.add(entry.key)
        refused += count
        ready.append((entry, mine, counts, feeds, bad_feeds))
    mine_by_key = {entry.key: mine for entry, mine, _, _, _ in ready}
    existing_all = database.execute(
        "SELECT things.project, things.id, things.source, things.digest, sources.entry "
        "FROM things JOIN sources ON sources.id = things.source").fetchall()
    claimed = {}
    for project, thing_id, source_id, digest_hex, owner in existing_all:
        key = (project, thing_id)
        if owner not in kept_entries or key in mine_by_key[owner]:
            claimed[key] = owner
    for entry, mine, counts, _, _ in ready:
        blocked = []
        for key in mine:
            owner = claimed.get(key)
            if owner is None:
                claimed[key] = entry.key
            elif owner != entry.key:
                blocked.append(key)
        for key in blocked:
            del mine[key]
            refused += counts[key]
    existing_by_entry = collections.defaultdict(dict)
    for project, thing_id, source_id, digest_hex, owner in existing_all:
        existing_by_entry[owner][(project, thing_id)] = (source_id, digest_hex)
    gone_by_key = {}
    for entry, mine, _, _, _ in ready:
        for key, (source_id, _) in existing_by_entry[entry.key].items():
            if key not in mine:
                gone_by_key[key] = source_id
    all_feeds = [feed for _, _, _, feeds, _ in ready for feed in feeds]
    cleaned_all = clean_feeds(program, all_feeds)
    batch = ThingBatch(database, program)
    for entry, mine, _, _, _ in ready:
        existing = existing_by_entry[entry.key]
        for key, thing in mine.items():
            old = existing.get(key)
            if old is None:
                batch.add(thing, gone_by_key.pop(key, None))
            elif old[1] != thing.digest:
                batch.add(thing, old[0])
    batch.store()
    gone_rest = list(gone_by_key.values())
    if gone_rest:
        with transaction(database):
            forget(database, gone_rest)
    offset = 0
    for entry, _, _, feeds, bad_feeds in ready:
        end = offset + len(feeds)
        update_feeds(database, entry.key, abouts[entry], entry.folder, cleaned_all[offset:end], bad_feeds)
        offset = end
    return whole, refused


def drop_gone(database, listed):
    """Takes out documents that are gone and entries the configuration no longer names; transcripts that are gone stay."""
    kept = {entry.key: None if files is None or entry.kind in ("transcripts", "things") else
            {digest(os.path.relpath(path, entry.folder)) for path in files} for entry, files in listed.items()}
    rows = database.execute("SELECT id, entry, name FROM sources").fetchall()
    gone = [place for place, entry, name in rows if entry not in kept or kept[entry] is not None and name not in kept[entry]]
    stale_feeds = [entry for (entry,) in database.execute("SELECT DISTINCT entry FROM feeds").fetchall() if entry not in kept]
    if gone or stale_feeds:
        with transaction(database):
            forget(database, gone)
            for entry in stale_feeds:
                database.execute("DELETE FROM feeds WHERE entry = ?", (entry,))


def update(database, program, entries):
    """Brings the index up to date; returns (whether every source could be read, refused things count)."""
    listed, abouts = list_files(entries)
    batch, whole = Batch(database, program), True
    drop_gone(database, listed)
    for entry, path in ((entry, path) for entry, files in listed.items() if entry.kind != "things" for path in files or ()):
        try:
            read_file(batch, entry, path)
        except OSError:
            say("a file of %s could not be read" % entry.project)
            whole = False
    batch.store()
    things_whole, things_refused = update_things(database, program, entries, listed, abouts)
    return whole and things_whole and None not in listed.values(), things_refused


def form_of(path):
    """(rules, schema) an index was built with; None when there is no index yet."""
    if not os.path.exists(path):
        return None
    with contextlib.closing(sqlite3.connect(path)) as database:
        if not database.execute("SELECT 1 FROM sqlite_schema WHERE name = 'about'").fetchone():
            return None
        rows = dict(database.execute("SELECT name, value FROM about WHERE name IN ('rules', 'schema')").fetchall())
        return (rows.get("rules"), rows.get("schema")) if "rules" in rows else None


def rules_of(path):
    """The rules an index was built with; None when there is no index yet."""
    found = form_of(path)
    return found[0] if found else None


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
            database.execute("INSERT INTO about VALUES('schema', ?)", (SCHEMA,))
    return database


def remove(path):
    for name in (path, path + "-journal"):
        with contextlib.suppress(FileNotFoundError):
            os.unlink(name)


def choose(path, rules):
    """The index to write: the present one, or with other rules or form a new one beside it."""
    want = (rules, SCHEMA)
    chosen = path if form_of(path) in (None, want) else path + ".new"
    if chosen == path or form_of(chosen) not in (None, want):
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
        whole, things_refused = update(database, program, entries)
        if whole:
            database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (time.time_ns() // 1000000,))
        counts = database.execute(
            "SELECT (SELECT count(*) FROM places WHERE source NOT IN (SELECT source FROM things)), count(*), total(refused)"
            " FROM sources WHERE id NOT IN (SELECT source FROM things)"
        ).fetchone()
        print("%d passages of %d files; %d messages or documents refused: too long or damaged" % counts)
        if any(entry.kind == "things" for entry in entries) or things_refused:
            thing_count = database.execute("SELECT count(*) FROM things").fetchone()[0]
            print("%d things; %d things refused: wrong form or duplicate folder" % (thing_count, things_refused))
    if chosen != path and whole:
        os.replace(chosen, path)
    elif chosen != path:
        say("the index with the old rules or form stays until every source can be read")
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
