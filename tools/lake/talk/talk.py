"""talk.py CONFIG: what agents of Antigravity and OpenCode said, as things for the text index, cleaned before it is stored.

Reads step files and one table of a database and changes nothing there. One source after the other: all its texts go through
../text/clean.py in memory before a file with things of this source is opened for writing. README.md has the words of CONFIG,
the form of a thing, what is not read and the exit codes.
"""

import calendar
import collections
import contextlib
import fcntl
import importlib.util
import json
import os
import pathlib
import re
import sqlite3
import stat
import sys
import time
import urllib.parse

DONE, USAGE, CONFIG, STATE, SOURCE, CLEANER, BUSY = 0, 1, 2, 3, 4, 6, 7
TITLE_MOST, TEXT_MOST = 120, 1024 * 1024
KNOWN_OF_TEN = 10
NO_ORDER = "(no order)"
PROJECT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,63}")
SESSION = re.compile(r"[A-Za-z0-9_-]{1,64}")
TYPE = re.compile(r"[A-Za-z0-9_-]{1,40}")
LINE_SIGNS = re.compile("[\x00-\x1f\x7f\x85\u2028\u2029]+")
LOGS = os.path.join(".system_generated", "logs")
REQUEST, REQUEST_END = "<USER_REQUEST>", "</USER_REQUEST>"
QUIET_STEPS = ("GENERIC", "SYSTEM_MESSAGE", "CHECKPOINT", "ERROR_MESSAGE")
QUIET_MESSAGES = ("synthetic", "system", "compaction", "idle", "location-switched", "model-switched")
QUIET_PARTS = ("reasoning", "tool")
TABLE = "session_message"
SESSIONS = "SELECT DISTINCT session_id FROM session_message ORDER BY session_id"
MESSAGES = "SELECT seq, type, time_created, data FROM session_message WHERE session_id = ? ORDER BY seq"

Source = collections.namedtuple("Source", "program project place")
Message = collections.namedtuple("Message", "session number time_ms order text")


def load(path):
    specification = importlib.util.spec_from_file_location(path.stem, path)
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    return module


clean = load(pathlib.Path(__file__).resolve().parent.parent / "text" / "clean.py")


class Stop(Exception):
    """This source, or with CLEANER the whole run, ends here with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(message):
    print("talk: " + message, file=sys.stderr)


def read_line(words, sources, line):
    word, rest = line.split(None, 1)
    if word in ("out", "gitleaks") and word not in words:
        words[word] = os.path.abspath(os.path.expanduser(rest.strip()))
        return
    project, place = rest.split(None, 1)
    if word not in READERS or not PROJECT.fullmatch(project) or (word, project) in [source[:2] for source in sources]:
        raise ValueError
    sources.append(Source(word, project, os.path.abspath(os.path.expanduser(place.strip()))))


def read_config(path):
    words, sources, number = {}, [], 0
    try:
        with open(path, encoding="utf-8") as stream:
            for number, line in enumerate(stream, 1):
                if line.strip() and not line.startswith("#"):
                    read_line(words, sources, line)
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    except ValueError:
        raise Stop(CONFIG, "configuration line %d is wrong" % number) from None
    if len(words) != 2 or not sources:
        raise Stop(CONFIG, "the configuration needs one line `out`, one line `gitleaks` and at least one source")
    return words, sources


class Reading:
    """What was found in one source; it lies in memory only."""

    def __init__(self):
        self.messages, self.sessions, self.unknown = [], 0, collections.Counter()
        self.lines = self.refused = 0

    def take(self, session, number, time_ms, order, text):
        raw = text.strip().encode("utf-8", "replace")
        if len(raw) > TEXT_MOST or b"\0" in raw:
            self.refused += 1
        elif raw:
            self.messages.append(Message(session, number, time_ms, order, raw))

    def judge(self):
        """Raises Stop when the source is not what this program knows; then nothing of it is written."""
        if not self.lines:
            raise Stop(SOURCE, "holds no line; has its program moved its records?")
        if self.unknown.total() * KNOWN_OF_TEN > self.lines:
            raise Stop(SOURCE, "%s; its program has changed the form" % self.strange())

    def strange(self):
        names = ", ".join("%s %d" % pair for pair in sorted(self.unknown.items()))
        return "%d of %d lines unknown%s" % (self.unknown.total(), self.lines, " (%s)" % names if names else "")


def row_of(text):
    """The object in a text; an empty one when it is damaged."""
    try:
        row = json.loads(text)
    except (ValueError, RecursionError):
        return {}
    return row if isinstance(row, dict) else {}


def name_of(value):
    if value is None:
        return "damaged"
    return value if isinstance(value, str) and TYPE.fullmatch(value) else "other"


def broken(error):
    raise error


def transcripts_of(folder):
    """Session and folder of each step file. The folder of the logs begins with a dot, so such folders are not left out."""
    for path, folders, names in os.walk(folder, onerror=broken):
        folders.sort()
        if path.endswith(os.sep + LOGS) and "transcript.jsonl" in names:
            yield os.path.basename(path[:-len(LOGS) - 1]), path


def rows_of(path):
    """Number and object of each line; the last line without an end is still being written and waits."""
    with open(path, "rb") as stream:
        for number, line in enumerate(stream, 1):
            if line.endswith(b"\n"):
                yield number, row_of(line)


def whole_steps(path):
    """The steps of the second file, in which no content is cut, by number and type."""
    with contextlib.suppress(FileNotFoundError):
        return {(row.get("step_index"), row.get("type")): row for _, row in rows_of(path)}
    return {}


def is_cut(row):
    return isinstance(row.get("truncated_fields"), list) and "content" in row["truncated_fields"]


def order_of(content):
    """The words of the order without what the program puts behind them."""
    if not content.startswith(REQUEST):
        return content
    words, mark, _ = content[len(REQUEST):].rpartition(REQUEST_END)
    return words if mark else content[len(REQUEST):]


def words_of_step(row):
    """What was said in a step, empty when it says nothing; None when its form is unknown."""
    kind, content = row.get("type"), row.get("content")
    if kind in QUIET_STEPS or (kind == "PLANNER_RESPONSE" and content is None):
        return ""
    if kind not in ("USER_INPUT", "PLANNER_RESPONSE") or not isinstance(content, str):
        return None
    return order_of(content) if kind == "USER_INPUT" else content


def second_of(text):
    try:
        return calendar.timegm(time.strptime(text, "%Y-%m-%dT%H:%M:%SZ")) * 1000
    except (TypeError, ValueError):
        return None


def read_transcript(session, folder, reading):
    whole = None
    for number, row in rows_of(os.path.join(folder, "transcript.jsonl")):
        reading.lines += 1
        kind, words = row.get("type"), words_of_step(row)
        if words is None:
            reading.unknown[name_of(kind)] += 1
            continue
        if words and is_cut(row):
            whole = whole_steps(os.path.join(folder, "transcript_full.jsonl")) if whole is None else whole
            words = words_of_step(whole.get((row.get("step_index"), kind), row)) or words
        reading.take(session, number, second_of(row.get("created_at")), kind == "USER_INPUT", words)


def read_antigravity(folder, reading):
    seen = set()
    for session, path in transcripts_of(folder):
        if session in seen or not SESSION.fullmatch(session):
            reading.refused += 1
            continue
        seen.add(session)
        read_transcript(session, path, reading)
    reading.sessions = len(seen)


def allow(action, table, *_):
    """The authorizer of the database: only reading, and only the table of messages."""
    good = action == sqlite3.SQLITE_SELECT or (action == sqlite3.SQLITE_READ and table == TABLE)
    return sqlite3.SQLITE_OK if good else sqlite3.SQLITE_DENY


def open_database(path):
    """Opens it so that its program can go on writing, and so that no byte of it changes; see README.md."""
    path = os.path.realpath(path)
    with open(path, "rb") as stream:
        head = stream.read(20)
    if head[:16] != b"SQLite format 3\0" or head[18:] != b"\2\2":
        raise Stop(SOURCE, "is no SQLite database in WAL mode, so reading could hold up its program")
    shared = "&readonly_shm=1" if os.path.exists(path + "-shm") else ""
    database = sqlite3.connect("file:%s?mode=ro%s" % (urllib.parse.quote(path), shared), uri=True)
    database.text_factory = lambda raw: raw.decode("utf-8", "replace")
    database.set_authorizer(allow)
    return database


def words_of_parts(row):
    """The text parts of an answer; None when a part is unknown, or when there is no part and no fault either."""
    parts = row.get("content")
    if not isinstance(parts, list) or not all(isinstance(part, dict) for part in parts) or not (parts or row.get("error")):
        return None
    texts = [part.get("text") for part in parts if part.get("type") not in QUIET_PARTS]
    good = all(part.get("type") in ("text", *QUIET_PARTS) for part in parts) and all(isinstance(text, str) for text in texts)
    return "\n".join(filter(str.strip, texts)) if good else None


def words_of_message(kind, data):
    """As words_of_step, for a row of the database."""
    if kind in QUIET_MESSAGES:
        return ""
    row = row_of(data)
    if kind == "user":
        return row["text"] if isinstance(row.get("text"), str) else None
    return words_of_parts(row) if kind == "assistant" else None


def read_opencode(path, reading):
    with contextlib.closing(open_database(path)) as database:
        for (session,) in database.execute(SESSIONS).fetchall():
            if not SESSION.fullmatch(session):
                reading.refused += 1
                continue
            reading.sessions += 1
            for number, kind, time_ms, data in database.execute(MESSAGES, (session,)).fetchall():
                reading.lines += 1
                words = words_of_message(kind, data)
                if words is None:
                    reading.unknown[name_of(kind)] += 1
                else:
                    reading.take(session, number, time_ms, kind == "user", words)


READERS = {"antigravity": read_antigravity, "opencode": read_opencode}


def cleaned(program, messages):
    """The messages with their texts cleaned, in batches of at most BATCH_MOST bytes."""
    batch, size = [], 0
    for message in messages:
        if size + len(message.text) > clean.BATCH_MOST:
            yield from clean_batch(program, batch)
            batch, size = [], 0
        batch.append(message)
        size += len(message.text)
    if batch:
        yield from clean_batch(program, batch)


def clean_batch(program, batch):
    try:
        texts = clean.clean(program, [message.text for message in batch])
    except clean.Unclean as error:
        raise Stop(CLEANER, "%s; nothing of this source is stored" % error) from None
    return [message._replace(text=text.decode("utf-8")) for message, text in zip(batch, texts, strict=True)]


def title_of(messages):
    """The begin of the first order. It is cut after cleaning: a key that was cut before would no longer look like one."""
    first = next((message.text for message in messages if message.order), "")
    line = LINE_SIGNS.sub(" ", first).strip()
    return line.encode("utf-8")[:TITLE_MOST].decode("utf-8", "ignore") or NO_ORDER


def lines_of(source, session, messages):
    title = title_of(messages)
    for message in messages:
        row = {"id": "%s-%s-%d" % (source.program, session, message.number), "kind": "message", "project": source.project,
               "title": title, "time_ms": message.time_ms, "author": "agent", "text": message.text}
        if not isinstance(message.time_ms, int):
            del row["time_ms"]
        yield json.dumps(row, ensure_ascii=False, separators=(",", ":")).encode("utf-8") + b"\n"


def sync(path):
    file = os.open(path, os.O_RDONLY | os.O_CLOEXEC)
    try:
        os.fsync(file)
    finally:
        os.close(file)


def put(path, content):
    """Whether the file was written; it has the old or the new content at every moment."""
    with contextlib.suppress(FileNotFoundError):
        with open(path, "rb") as stream:
            if stream.read() == content:
                return False
    with open(path + ".new", "wb") as stream:
        stream.write(content)
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(path + ".new", path)
    sync(os.path.dirname(path))
    return True


def store(out, source, messages, read_ms):
    """Writes one file for each session. A session that is gone at its source keeps its file."""
    name = "%s-%s" % (source.program, source.project)
    folder, sessions, written = os.path.join(out, name), collections.defaultdict(list), 0
    os.makedirs(folder, exist_ok=True)
    for message in messages:
        sessions[message.session].append(message)
    for session, said in sessions.items():
        written += put(os.path.join(folder, session + ".things.jsonl"), b"".join(lines_of(source, session, said)))
    put(os.path.join(folder, "about.json"), json.dumps({"source": name, "read_ms": read_ms}).encode() + b"\n")
    return written


def read_source(words, source):
    reading, read_ms = Reading(), time.time_ns() // 1000000
    try:
        READERS[source.program](source.place, reading)
    except (OSError, sqlite3.Error):
        raise Stop(SOURCE, "cannot be read, or has another form") from None
    reading.judge()
    messages = list(cleaned(words["gitleaks"], reading.messages))
    written = store(words["out"], source, messages, read_ms)
    print("%s %s: %d sessions, %d messages, %d files written, %d refused, %s" % (
        source.program, source.project, reading.sessions, len(messages), written, reading.refused, reading.strange()))


@contextlib.contextmanager
def open_folder(path):
    """Makes the folder when it is missing, and holds its lock."""
    os.umask(0o077)
    os.makedirs(path, mode=0o700, exist_ok=True)
    if stat.S_IMODE(os.stat(path).st_mode) != 0o700:
        raise Stop(STATE, "the folder of the things must have mode 0700")
    with open(os.path.join(path, "lock"), "ab") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            raise Stop(BUSY, "another run is at work; nothing is changed") from None
        yield


def run(path):
    words, sources = read_config(path)
    code = DONE
    with open_folder(words["out"]):
        for source in sources:
            try:
                read_source(words, source)
            except Stop as stop:
                if stop.code == CLEANER:
                    raise
                say("%s %s: %s" % (source.program, source.project, stop))
                code = stop.code
    return code


def main(arguments):
    if len(arguments) != 1:
        say("talk.py CONFIG")
        return USAGE
    try:
        return run(arguments[0])
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError:
        say("the folder of the things cannot be used")
        return STATE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
