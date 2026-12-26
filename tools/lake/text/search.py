"""search.py WORDS [--project P] [--since DAY] [--until DAY] [--from ORIGIN]: what was said or written before.

Opens text.db in the folder that TEXT_INDEX names, read only, and prints the best passages with day, project, origin and path or title.
README.md has the form of the answer and the exit codes.
"""

import argparse
import contextlib
import datetime
import os
import pathlib
import re
import sqlite3
import stat
import sys
import time
import traceback

FOUND, NOTHING, NO_INDEX, USAGE, FAULT = 0, 1, 2, 3, 4
OUTPUT_MOST = 6000
HITS_MOST = 8
WORDS_MOST = 32
ENOUGH = 3
WAIT_SECONDS = 20
HOUR_MS = 3600 * 1000
DAY_MS = 24 * HOUR_MS
STALE_SOURCE_MS = 48 * HOUR_MS
STALE_BYTES_MOST = 1500
ORIGINS = ("user", "assistant", "document", "ticket", "review", "commit", "decision", "note", "message")
INDENT = "    "
MARKED = re.compile("\x02([^\x03]*)")
WHERE = """FROM passages JOIN places ON places.passage = passages.rowid JOIN sources ON sources.id = places.source
WHERE passages MATCH :query AND (:project IS NULL OR sources.project = :project) AND (:origin IS NULL OR origin = :origin)
AND (:since IS NULL OR time_ms >= :since) AND (:until IS NULL OR time_ms < :until)"""
BEST = "SELECT passages.rowid, time_ms, sources.project, origin, path " + WHERE + " ORDER BY rank, time_ms DESC, passages.rowid"
BEST_WITH_THINGS = (
    "SELECT passages.rowid, time_ms, sources.project, origin, coalesce(things.title, sources.path) "
    "FROM passages JOIN places ON places.passage = passages.rowid JOIN sources ON sources.id = places.source "
    "LEFT JOIN things ON things.source = sources.id "
    "WHERE passages MATCH :query AND (:project IS NULL OR sources.project = :project) AND (:origin IS NULL OR origin = :origin) "
    "AND (:since IS NULL OR time_ms >= :since) AND (:until IS NULL OR time_ms < :until) "
    "ORDER BY rank, time_ms DESC, passages.rowid"
)
TEXT = "SELECT highlight(passages, 0, char(2), char(3)) FROM passages WHERE passages MATCH ? AND rowid = ?"


class Stop(Exception):
    """The search ends here, with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class Parser(argparse.ArgumentParser):
    def error(self, message):
        raise Stop(USAGE, message + "; a word that begins with - stands behind --")


def day(text):
    moment = datetime.datetime.strptime(text, "%Y-%m-%d").replace(tzinfo=datetime.timezone.utc)
    return int(moment.timestamp()) * 1000


def name(text):
    """The text itself; bytes that are no UTF-8 are an error, which argparse reports."""
    text.encode("utf-8")
    return text


def read_arguments(arguments):
    """Takes what stands behind the first -- by itself: argparse treats it differently from one Python to the next."""
    end = arguments.index("--") if "--" in arguments else len(arguments)
    parser = Parser(prog="search.py", allow_abbrev=False)
    parser.add_argument("words", nargs="*", metavar="WORDS")
    parser.add_argument("--project", type=name)
    parser.add_argument("--since", type=day, metavar="DAY", help="2026-01-02, UTC; this day counts")
    parser.add_argument("--until", type=day, metavar="DAY", help="this day counts too")
    parser.add_argument("--from", dest="origin", choices=ORIGINS)
    options = parser.parse_intermixed_args(arguments[:end])
    options.words += arguments[end + 1:]
    if not options.words:
        parser.error("WORDS are missing")
    return options


def words_of(texts):
    """Every word once; what has no letter and no digit is none."""
    words = " ".join(texts).encode("utf-8", "replace").decode("utf-8").split()
    return list(dict.fromkeys(word for word in words if any(sign.isalnum() or sign == "_" for sign in word)))


def quoted(word):
    """A string of the query language, in which no character has a meaning."""
    return '"' + word.replace('"', '""') + '"'


def cut(text, room, place):
    """At most room bytes of the text, around the character at place."""
    whole = text.encode("utf-8")
    if len(whole) <= room:
        return text
    if room <= 2 * len("…".encode("utf-8")):
        return ""
    room -= 2 * len("…".encode("utf-8"))
    start = max(0, min(len(text[:place].encode("utf-8")) - room // 3, len(whole) - room))
    part = whole[start:start + room].decode("utf-8", "ignore")
    return ("…" if start else "") + part + ("…" if start + room < len(whole) else "")


def plain(text):
    return "".join(sign if sign.isprintable() else " " for sign in text.replace("\x02", "").replace("\x03", ""))


def size(line):
    return len(line.encode("utf-8")) + 1


def lines_around(text, room):
    """The line with the most of the words, and its neighbours as far as they fit."""
    marked = text.split("\n")
    best = max(range(len(marked)), key=lambda line: len(set(MARKED.findall(marked[line].lower()))))
    lines = [INDENT + plain(line) for line in marked]
    kept = {best: INDENT + cut(plain(marked[best]), room - size(INDENT), max(0, marked[best].find("\x02")))}
    room -= size(kept[best])
    for line in sorted(range(len(lines)), key=lambda line: abs(line - best)):
        if line not in kept and (line - 1 in kept or line + 1 in kept) and size(lines[line]) <= room:
            kept[line] = lines[line]
            room -= size(lines[line])
    return [kept[line] for line in sorted(kept)]


def has_table(database, name):
    return database.execute("SELECT 1 FROM sqlite_schema WHERE type = 'table' AND name = ?", (name,)).fetchone() is not None


def best_of(database, query, filters, hits, best_sql):
    """Adds the best passages to hits, each text once, and says how many there are in all."""
    values = {**filters, "query": query}
    with contextlib.closing(database.execute(best_sql, values)) as rows:
        for passage, *place in rows:
            if len(hits) == HITS_MOST:
                break
            text = database.execute(TEXT, (query, passage)).fetchone()[0]
            hits.setdefault(plain(text), (place, text))
    return database.execute("SELECT count(*) " + WHERE, values).fetchone()[0]


def search(database, words, filters):
    """The hits, all words first, and the lines that say what was found."""
    hits, strings = {}, [quoted(word) for word in words]
    best_sql = BEST_WITH_THINGS if has_table(database, "things") else BEST
    total = best_of(database, " AND ".join(strings), filters, hits, best_sql) if words else 0
    found = "passages with all words: %d" % total
    if len(hits) < ENOUGH and len(words) > 1:
        found += "; with any of the words: %d" % best_of(database, " OR ".join(strings), filters, hits, best_sql)
    missing = [word for word, string in zip(words, strings)
               if not database.execute("SELECT 1 " + WHERE + " LIMIT 1", {**filters, "query": string}).fetchone()]
    lines = [found if hits else "nothing found"]
    if missing:
        lines.append(cut("without any match: " + ", ".join(cut(plain(word), 60, 0) for word in missing), 400, 0))
    return list(hits.values()), lines


def age_line(database, now_ms):
    read = database.execute("SELECT value FROM about WHERE name = 'read_ms'").fetchone()
    if read is None:
        return "STALE index: no run has read every source yet"
    age = max(0, now_ms - read[0])
    return "%s: last read %d hours ago" % ("STALE index" if age > DAY_MS else "index", age // HOUR_MS)


def stale_sources(database, now_ms):
    if not has_table(database, "feeds"):
        return []
    rows = database.execute(
        "SELECT name, read_ms FROM feeds WHERE ? - read_ms > ? ORDER BY read_ms, name",
        (now_ms, STALE_SOURCE_MS),
    ).fetchall()
    items = ["STALE source %s: last read %d hours ago" % (cut(plain(name), 128, len(name)), max(0, now_ms - read_ms) // HOUR_MS)
             for name, read_ms in rows]
    if sum(map(size, items)) <= STALE_BYTES_MOST:
        return items
    shown, used = [], 0
    for number, line in enumerate(items):
        if used + size(line) + size("STALE sources: %d more not shown" % (len(items) - number - 1)) > STALE_BYTES_MOST:
            shown.append("STALE sources: %d more not shown" % (len(items) - number))
            break
        shown.append(line)
        used += size(line)
    return shown


def answer(database, options, now_ms):
    """The exit code and the text, never above OUTPUT_MOST bytes: each hit may use an even part of what is left."""
    words = words_of(options.words)
    until = None if options.until is None else options.until + DAY_MS
    filters = {"project": options.project, "origin": options.origin, "since": options.since, "until": until}
    hits, found = search(database, words[:WORDS_MOST], filters)
    lines = [age_line(database, now_ms), *stale_sources(database, now_ms), "private, not for public text", *found]
    if len(words) > WORDS_MOST:
        lines.append("only the first %d words were used" % WORDS_MOST)
    left = OUTPUT_MOST - sum(map(size, lines))
    for number, ((time_ms, project, origin, path), text) in enumerate(hits):
        moment = "no day" if time_ms is None else time.strftime("%Y-%m-%d", time.gmtime(time_ms // 1000))
        title = " ".join((moment, project, origin, cut(plain(path), 200, len(path))))
        part = [title, *lines_around(text, left // (len(hits) - number) - size(title))]
        left -= sum(map(size, part))
        lines += part
    return FOUND if hits else NOTHING, "\n".join(lines) + "\n"


def index_path():
    try:
        path = pathlib.Path(os.environ["TEXT_INDEX"]).expanduser().absolute() / "text.db"
        if stat.S_ISREG(path.stat().st_mode):  # is_file() hides from Python 3.14 on why it could not look
            return path
    except (FileNotFoundError, NotADirectoryError):
        pass
    except OSError as error:
        raise Stop(NO_INDEX, "the folder of the index cannot be read: %s" % error.strerror) from None
    except (KeyError, RuntimeError):
        pass
    raise Stop(NO_INDEX, "no index; TEXT_INDEX names its folder, and index.py builds it")


def run(arguments):
    """The exit code and the text; one read transaction holds all queries, so the answer is that of one state of the index."""
    options, path = read_arguments(arguments), index_path()
    try:
        with contextlib.closing(sqlite3.connect(path.as_uri() + "?mode=ro", uri=True, timeout=WAIT_SECONDS)) as database:
            database.execute("PRAGMA temp_store = MEMORY")
            database.execute("BEGIN")
            return answer(database, options, time.time_ns() // 1000000)
    except sqlite3.Error:
        raise Stop(NO_INDEX, "the index cannot be read now; the next run of index.py repairs one that was stopped") from None


def main(arguments):
    try:
        code, text = run(arguments)
        sys.stdout.buffer.write(text.encode("utf-8"))
        return code
    except Stop as stop:
        print("text-search: " + str(stop), file=sys.stderr)
        return stop.code
    except Exception:
        traceback.print_exc()
        return FAULT


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
