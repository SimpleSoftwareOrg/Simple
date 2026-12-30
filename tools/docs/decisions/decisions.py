"""decisions.py CONFIG [--dry]: each row of a table of decisions as one thing for the text index, with what replaced it.

Reads Markdown files and changes nothing in them. README.md has the words of CONFIG, which tables count, which words replace a
decision and the exit codes. tools/docs/in reads the same tables with read_table.
"""

import collections
import contextlib
import datetime
import fcntl
import json
import os
import re
import stat
import sys
import time

DONE, USAGE, CONFIG, STATE, SOURCE, BUSY = 0, 1, 2, 3, 4, 7
FILE_MOST, PATH_MOST, TITLE_MOST = 1000000, 280, 200
MONTHS = "January February March April May June July August September October November December".split()
PROJECT = re.compile(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,63}")
NUMBER = re.compile(r"D?([1-9][0-9]{0,3}[a-z]?)")
DAY = re.compile(r"(?<![0-9-])(?:([0-9]{4})-([0-9]{2})-([0-9]{2})(?![0-9-])|([0-9]{1,2}) (%s) ([0-9]{4})(?![0-9]))" %
                 "|".join(MONTHS))
CELL_END = re.compile(r"(?<!\\)\|")
RULE = re.compile(r"(?:\|\s*:?-+:?\s*)+\|?")
FENCE = re.compile(r" {0,3}(```|~~~)")
HEADING = re.compile(r" {0,3}#{1,6}\s")
LINK = re.compile(r"\[([^\[\]]*)\]\([^()\s]*\)")
MARKS = re.compile(r"\*\*|~~|`|(?<![\w*])\*(?=\S)|(?<=\S)\*(?![\w*])")
BLANKS = re.compile("[\x00-\x20\x7f\x85\u2028\u2029]+")
BEGIN, ENDED = r"(?:^|(?<=[.;] )|(?<=\())", r"(?=[.;)](?:\s|$)|$)"
WORD = re.compile(r"\b(?:reverses|replaces|changes(?=[^.;]*[0-9]))\b", re.IGNORECASE)
REPLACES = re.compile(BEGIN + r"(?:reverses|replaces) D?([1-9][0-9]{0,3}[a-z]?)" + ENDED, re.IGNORECASE)
CHANGES = re.compile(BEGIN + r"changes D?([1-9][0-9]{0,3}[a-z]?) for [^.;]+? only" + ENDED, re.IGNORECASE)

Entry = collections.namedtuple("Entry", "project path")
Row = collections.namedtuple("Row", "number line day_ms title author cells")
Links = collections.namedtuple("Links", "replaced_by replaces changed_by unsure")


class Stop(Exception):
    """This file, or the whole run, ends here with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(message):
    print("decisions: " + message, file=sys.stderr)


def read_line(words, entries, line):
    word, rest = line.split(None, 1)
    if word == "out" and word not in words:
        words[word] = os.path.abspath(os.path.expanduser(rest.strip()))
        return
    project, path = rest.split(None, 1)
    path = os.path.abspath(os.path.expanduser(path.strip()))
    if word != "table" or not PROJECT.fullmatch(project) or len(os.fsencode(path)) > PATH_MOST:
        raise ValueError
    if project == "lock" or project in [entry.project for entry in entries]:
        raise ValueError
    entries.append(Entry(project, path))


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
    if not words or not entries:
        raise Stop(CONFIG, "the configuration needs one line `out` and at least one line `table`")
    return words["out"], entries


def plain(text):
    """The words without bold, code, strike-through and the address of a link, in one line."""
    return BLANKS.sub(" ", MARKS.sub("", LINK.sub(r"\1", text))).strip()


def day_of(line):
    """The first real day in a line in milliseconds, at midnight UTC; None when there is none since 1970."""
    for year, month, day, day_two, name, year_two in DAY.findall(line):
        month = MONTHS.index(name) + 1 if name else int(month)
        with contextlib.suppress(ValueError):
            found = datetime.datetime(int(year or year_two), month, int(day or day_two), tzinfo=datetime.timezone.utc)
            if found.year >= 1970:
                return int(found.timestamp()) * 1000
    return None


def without_fences(text):
    """The lines of a text; those of a block of code are empty, so the numbers of the others stay right."""
    fence, lines = None, []
    for line in text.split("\n"):
        mark = FENCE.match(line)
        lines.append("" if fence or mark else line)
        if mark and fence in (None, mark.group(1)):
            fence = None if fence else mark.group(1)
    return lines


def cells_of(line):
    """The cells of a line of a table; None for any other line. A bar behind a backslash belongs to its cell."""
    if not line.lstrip().startswith("|"):
        return None
    cells = CELL_END.split(line.strip())[1:]
    if len(cells) > 1 and not cells[-1].strip():
        cells.pop()
    return [cell.strip().replace("\\|", "|") for cell in cells]


def row_from(line, day_ms, names, cells):
    number = NUMBER.fullmatch(plain(cells[0]))
    if number is None:
        raise Stop(SOURCE, "line %d has no number in its first cell" % line)
    if len(cells) > len(names):
        raise Stop(SOURCE, "line %d has more cells than its table has columns" % line)
    cells = list(zip(names, cells + [""] * (len(names) - len(cells)), strict=True))
    words = {name: plain(cell) for name, cell in reversed(cells)}
    title = words["Decision"].encode("utf-8")[:TITLE_MOST].decode("utf-8", "ignore").strip()
    author = "owner" if words.get("By", "").startswith("Owner") else "agent"
    return Row(number.group(1), line, day_ms, title or "(no words)", author, cells)


def read_table(text):
    """The rows of all tables of decisions in a text, in their order."""
    rows, lines, day_ms, names, head = [], without_fences(text), None, None, 0
    first_ms = next((day for day in map(day_of, lines) if day is not None), None)
    for number, line in enumerate(lines, 1):
        cells = cells_of(line)
        if HEADING.match(line):
            found = day_of(line)
            day_ms = day_ms if found is None else found
        if cells is None:
            names = None
        elif names is None and number < len(lines) and RULE.fullmatch(lines[number].strip()):
            columns = [plain(cell) for cell in cells]
            names, head = columns if columns[0] == "#" and "Decision" in columns[1:] else [], number
        elif names and number > head + 1:
            rows.append(row_from(number, first_ms if day_ms is None else day_ms, names, cells))
    return rows


def lines_by_number(rows):
    found = {}
    for row in rows:
        if row.number in found:
            raise Stop(SOURCE, "number %s stands in line %d and in line %d" % (row.number, found[row.number], row.line))
        found[row.number] = row.line
    return found


def replace(links, row, older):
    """Notes that a row takes the place of an older one; the last row that says so counts. Never in a circle."""
    step = row.number
    while step is not None and step != older:
        step = links.replaced_by.get(step)
    if step == older:
        raise Stop(SOURCE, "line %d: decision %s cannot replace %s, it would come after itself" % (row.line, row.number, older))
    previous = links.replaced_by.get(older)
    if previous is not None:
        links.replaces[previous].remove(older)
        if not links.replaces[previous]:
            del links.replaces[previous]
    links.replaced_by[older] = row.number
    links.replaces[row.number].append(older)


def read_words(links, known, row, words):
    """Takes the certain words of a cell; each other one is listed for a person."""
    for found in WORD.finditer(words):
        sure, change = REPLACES.match(words, found.start()), CHANGES.match(words, found.start())
        if sure and sure.group(1) in known:
            replace(links, row, sure.group(1))
        elif change and change.group(1) in known:
            changers = links.changed_by[change.group(1)]
            if row.number not in changers:
                changers.append(row.number)
        else:
            links.unsure.append((row.line, re.split(r"[.;](?:\s|$)", words[found.start():])[0]))


def links_of(rows):
    links, known = Links({}, collections.defaultdict(list), collections.defaultdict(list), []), lines_by_number(rows)
    for row in rows:
        for _, cell in row.cells[1:]:
            read_words(links, known, row, plain(cell))
    return links


def thing_of(entry, row, links):
    newer = links.replaced_by.get(row.number)
    name = entry.project + "-D%s"
    changes = ["changed by " + name % number for number in links.changed_by.get(row.number, [])]
    words = "\n".join(["%s: %s" % cell for cell in row.cells] + changes)
    thing = {"id": name % row.number, "kind": "decision", "project": entry.project, "title": row.title, "time_ms": row.day_ms,
             "state": "replaced" if newer else "current", "link": "%s:%d" % (entry.path, row.line),
             "replaced_by": name % newer if newer else None, "author": row.author, "text": words}
    return {key: value for key, value in thing.items() if value is not None}


def read_file(path):
    try:
        with open(path, "rb") as stream:
            content = stream.read(FILE_MOST + 1)
        if len(content) > FILE_MOST:
            raise Stop(SOURCE, "the file has more than %d bytes" % FILE_MOST)
        text = content.decode("utf-8-sig")
    except (OSError, UnicodeDecodeError):
        raise Stop(SOURCE, "the file cannot be read") from None
    rows = read_table(text)
    if not rows:
        raise Stop(SOURCE, "the file has no table of decisions")
    return rows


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


def show(rows, links):
    for row in rows:
        words = ["replaced by " + links.replaced_by[row.number]] if row.number in links.replaced_by else ["current"]
        words += ["replaces " + ", ".join(links.replaces[row.number])] if row.number in links.replaces else []
        print("  %s  %s  %s" % (row.number, "; ".join(words), row.title))
    for line, words in links.unsure:
        print("  not certain, line %d: %s" % (line, words))


def store(out, entry, things, read_ms):
    folder = os.path.join(out, entry.project)
    os.makedirs(folder, exist_ok=True)
    lines = [json.dumps(thing, ensure_ascii=False, separators=(",", ":")).encode("utf-8") + b"\n" for thing in things]
    written = put(os.path.join(folder, "decisions.things.jsonl"), b"".join(lines))
    about = {"source": "decisions-" + entry.project, "read_ms": read_ms}
    put(os.path.join(folder, "about.json"), json.dumps(about).encode() + b"\n")
    return written


def read_entry(out, entry, dry):
    read_ms = time.time_ns() // 1000000
    rows = read_file(entry.path)
    links = links_of(rows)
    written = not dry and store(out, entry, [thing_of(entry, row, links) for row in rows], read_ms)
    print("%s: %d decisions, %d replaced, %d not certain, %d files written" % (
        entry.project, len(rows), len(links.replaced_by), len(links.unsure), written))
    if dry:
        show(rows, links)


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


def run(path, dry):
    out, entries = read_config(path)
    code = DONE
    with contextlib.nullcontext() if dry else open_folder(out):
        for entry in entries:
            try:
                read_entry(out, entry, dry)
            except Stop as stop:
                say("%s: %s" % (entry.project, stop))
                code = stop.code
    return code


def main(arguments):
    if len(arguments) not in (1, 2) or arguments[1:] not in ([], ["--dry"]):
        say("decisions.py CONFIG [--dry]")
        return USAGE
    try:
        return run(arguments[0], len(arguments) == 2)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError:
        say("the folder of the things cannot be used")
        return STATE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
