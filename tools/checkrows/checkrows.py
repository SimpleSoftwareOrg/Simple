"""checkrows.py [--root DIR] version [--gate FILE] NAME... | block RUNS [--WORD VALUE]... [--append DIR] | read FILE...: one line for each run of a check.

version prints the version of each check: name, tab, 64 digits. read says whether files have the form, and names the first bad line.
block reads what the files named in RUNS say and prints one block, or adds it to the file of its day in DIR.
Exit 0: done, and the block is complete. Exit 1: the block is written but not complete, or read found a bad line.
Exit 2: usage, or something cannot be read, or the file of the day cannot be written; no block is written then.
"""

import collections
import datetime
import fcntl
import os
import pathlib
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import row_said
import row_version
from row_version import InputError

HEAD = "checkrows\t1\n"
UNKNOWN = "-"
KINDS = {"test": row_said.said_by_test, "random": row_said.said_by_random}
CALLED = {"left out": row_said.LEFT_OUT, "did not build": row_said.NOT_BUILT}
WHYS = ("always", "trial", "drawn", "asked")
PLACES = ("edit", "before good", "after landing", "trial of old code")
CHANGES = ("product", "test", "build file", "check or policy", "exception", "other")
TARGET = re.compile(r"[A-Za-z0-9_.+-]+(?:/[A-Za-z0-9_.+-]+)*:[A-Za-z0-9_.+-]+")
MOST_NAME, TAIL = 160, 4096
DIGEST, COUNT, WORDS = "-|[0-9a-f]{64}", "[0-9]{1,18}", r"[^\x00-\x1f\x7f\ud800-\udfff]{1,200}"
NUMBER = "-|" + COUNT
NAME = r"check:[a-z0-9-]+|" + TARGET.pattern
CHANGED = "-|nothing|(?:{0})(?:,(?:{0}))*".format("|".join(CHANGES))
QUESTION = (
    ("tree", DIGEST), ("question", DIGEST), ("judge", DIGEST), ("edit", WORDS), ("run", WORDS), ("item", WORDS), ("required", NUMBER), ("stored", COUNT),
    ("project", WORDS), ("model", WORDS), ("place", "|".join(("-", *PLACES))), ("changed", CHANGED), ("time", "[0-9]{1,14}"), ("drawn", NUMBER),
)
CHECK = (("name", NAME), ("version", DIGEST), ("key", DIGEST), ("cpu_ms", NUMBER), ("wait_ms", NUMBER), ("corner", "-|[1-9][0-9]{0,4}"), ("findings", COUNT),
         ("said", "|".join(row_said.WORDS)), ("why", "|".join(WHYS)))

Run = collections.namedtuple("Run", "said version cpu_ms wait_ms why corner")


def text_of(path):
    return row_version.read_bytes(pathlib.Path(path)).decode("utf-8", "replace")


def output_of(path):
    """What a tool wrote. A file that is not there says nothing, and nothing is never green."""
    try:
        return text_of(path)
    except InputError:
        return ""


def read_corners(root):
    """{path: number} from tools/checks/corners.tsv, or None when this tree has no such file."""
    path = root / "tools/checks/corners.tsv"
    if not path.is_file():
        return None
    rows = [line.split("\t") for line in text_of(path).splitlines() if line.strip() and not line.startswith("#")]
    if not all(len(row) == 3 and re.fullmatch("[1-9][0-9]{0,4}", row[0]) for row in rows):
        raise InputError(f"{path}: a line has not its three fields")
    return {row[1]: row[0] for row in rows}


def corner_of(packages, corners):
    """The number of the part of the tree that the one package lies in. Several packages are 1, the whole tree, also when they lie in one part."""
    if corners is None:
        return UNKNOWN
    return corners.get("/".join(min(packages).split("/")[:2]), "1") if len(packages) == 1 else "1"


def version_or_unknown(versions, name):
    try:
        return versions.of(name)
    except InputError:
        return UNKNOWN


def runs_of(fields, versions):
    """{name: Timed} for one line of RUNS: one check, or all that one output names."""
    kind, name, path, cpu_ms, wait_ms = fields[:5]
    if kind == "house":
        said = row_said.said_by_house(output_of(path))
        return {check: row_said.Timed(said[check], version_or_unknown(versions, check), UNKNOWN, UNKNOWN) for check in said}
    if kind == "gate":
        return row_said.said_by_gate(output_of(path))
    said = row_said.Said(CALLED[kind], collections.Counter()) if kind in CALLED else KINDS[kind](name, output_of(path))
    return {name: row_said.Timed(said, version_or_unknown(versions, name), cpu_ms, wait_ms)}


def fields_fit(fields):
    if len(fields) != 6 or fields[5] not in WHYS or not all(re.fullmatch(NUMBER, number) for number in fields[3:5]):
        return False
    if fields[0] in ("house", "gate"):
        return fields[3:5] == [UNKNOWN, UNKNOWN] and (fields[0] == "gate" or fields[1] == UNKNOWN)
    return (fields[0] in KINDS or fields[0] in CALLED) and re.fullmatch(NAME, fields[1]) is not None and len(fields[1].encode()) <= MOST_NAME


def added(first, second):
    """The time of both together; not known when one of them is not."""
    return UNKNOWN if UNKNOWN in (first, second) else str(int(first) + int(second))


def together(old, new):
    """One question is one run of a check, also when it ran in two builds."""
    word = min(old.said.word, new.said.word, key=row_said.WORDS.index)
    said = row_said.Said(word, old.said.findings | new.said.findings)
    return old._replace(said=said, cpu_ms=added(old.cpu_ms, new.cpu_ms), wait_ms=added(old.wait_ms, new.wait_ms), corner=new.corner)


def read_runs(path, versions, corners):
    found, seen, notes = {}, collections.defaultdict(set), []
    for number, line in enumerate(text_of(path).splitlines(), 1):
        fields = line.split("\t")
        if not fields_fit(fields):
            raise InputError(f"{path}:{number}: kind, name, file, processor ms, waiting ms and why are needed, with tabs between them")
        try:
            runs = runs_of(fields, versions)
        except row_said.Unreadable:
            notes.append(f"{path}:{number}: the lines of the gate's quick run cannot be read")
            continue
        for name, timed in runs.items():
            seen[name].update(fields[1].split(",") if fields[0] in ("house", "gate") else [name.partition(":")[0]])
            run = Run(*timed, fields[5], corner_of(seen[name], corners))
            if name in found and found[name].why != run.why:
                raise InputError(f"{path}:{number}: '{name}' has another reason than before")
            found[name] = together(found[name], run) if name in found else run
    return found, notes


def findings_key(findings):
    return row_version.digest("".join(key + "\n" for key in sorted(findings)).encode()) if findings else UNKNOWN


def check_line(name, run):
    findings = run.said.findings
    fields = (name, run.version, findings_key(findings), run.cpu_ms, run.wait_ms, run.corner, str(findings.total()), run.said.word, run.why)
    return "\t".join(("check", *fields)) + "\n"


def is_complete(required, stored, lines):
    return required != UNKNOWN and int(required) == lines + int(stored)


def block_text(values, runs):
    lines = ["\t".join(("question", *(values[name] for name, _ in QUESTION))) + "\n"]
    lines += [check_line(name, runs[name]) for name in sorted(runs)]
    whole = is_complete(values["required"], values["stored"], len(runs))
    return "".join(lines) + f"end\t{len(runs)}\t{'complete' if whole else 'not complete'}\n", whole


def cut_half_block(handle, size):
    """A writer that was stopped leaves a half block at the end. Nobody else writes now, so it goes."""
    tail = os.pread(handle, TAIL, max(0, size - TAIL))
    last = tail.rstrip(b"\n").rpartition(b"\n")[2]
    if tail.endswith(b"\n") and (last.startswith(b"end\t") or last + b"\n" == HEAD.encode()):
        return size
    data = os.pread(handle, size, 0)
    end = data.rfind(b"\nend\t", 0, data.rfind(b"\n"))
    keep = data.index(b"\n", end + 1) + 1 if end >= 0 else len(HEAD) if data.startswith(HEAD.encode()) else 0
    os.ftruncate(handle, keep)
    return keep


def write_all(handle, data, size):
    try:
        while data:
            data = data[os.write(handle, data) :]
    except OSError:
        os.ftruncate(handle, size)
        raise


def append_locked(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    handle = os.open(path, os.O_RDWR | os.O_CREAT | os.O_APPEND, 0o644)
    try:
        fcntl.flock(handle, fcntl.LOCK_EX)
        size = os.fstat(handle).st_size
        size = cut_half_block(handle, size) if size else 0
        write_all(handle, ((HEAD if size == 0 else "") + text).encode(), size)
    finally:
        os.close(handle)


def append(folder, day, text):
    path = folder / f"{day}.tsv"
    try:
        append_locked(path, text)
    except OSError as error:
        raise InputError(f"{path}: the block cannot be written ({type(error).__name__})") from error


def day_of(milliseconds):
    return (datetime.datetime(1970, 1, 1) + datetime.timedelta(milliseconds=int(milliseconds))).strftime("%Y-%m-%d")


def block(root, runs_path, options):
    values = {name: UNKNOWN for name, _ in QUESTION} | {"stored": "0", "time": str(time.time_ns() // 1000000)}
    values |= {name: options[name] for name in values if name in options}
    for name, form in QUESTION:
        if not re.fullmatch(form, values[name]):
            raise InputError(f"--{name} has a wrong value")
    runs, notes = read_runs(runs_path, row_version.Versions(root), read_corners(root))
    text, whole = block_text(values, runs)
    if "append" in options:
        append(pathlib.Path(options["append"]), day_of(values["time"]), text)
    else:
        sys.stdout.write(text)
    for note in notes:
        print(f"checkrows: {note}", file=sys.stderr)
    return 0 if whole and not notes else 1


class Reader:
    """Looks at the lines of one file, one after the other."""

    def __init__(self):
        self.blocks, self.checks, self.question, self.names = 0, 0, None, set()

    def fault(self, line):
        word, *fields = line.split("\t")
        if self.question is None:
            return self.begin(fields) if word == "question" else "a line 'question' must stand here"
        if word == "check":
            return self.check(fields)
        return self.end(fields) if word == "end" else "a line 'check' or 'end' must stand here"

    def wrong_field(self, fields, forms):
        if len(fields) != len(forms):
            return f"{len(fields)} fields, {len(forms)} are needed"
        return next((f"'{name}' has a wrong value" for field, (name, form) in zip(fields, forms) if not re.fullmatch(form, field)), None)

    def begin(self, fields):
        wrong = self.wrong_field(fields, QUESTION)
        self.question, self.names = fields, set()
        return wrong

    def check(self, fields):
        wrong = self.wrong_field(fields, CHECK)
        if wrong:
            return wrong
        name, _, key, _, _, _, count, said, _ = fields
        if (said == row_said.RED) != (count != "0") or (key == UNKNOWN) != (count == "0"):
            return "red, a number of findings and their key belong together"
        if name in self.names or len(name.encode()) > MOST_NAME:
            return f"'{name}' stands here a second time or is too long"
        self.names.add(name)
        return None

    def end(self, fields):
        whole = is_complete(self.question[6], self.question[7], len(self.names))
        if fields != [str(len(self.names)), "complete" if whole else "not complete"]:
            return f"the end does not fit {len(self.names)} lines of checks"
        self.blocks, self.checks, self.question = self.blocks + 1, self.checks + len(self.names), None
        return None


def read_file(path):
    """(whether the file has the form, what to say)"""
    reader, number = Reader(), 0
    with open(path, encoding="utf-8", errors="replace", newline="\n") as lines:
        for number, line in enumerate(lines, 1):
            fault = None if number == 1 and line == HEAD else f"the first line must be '{HEAD.strip()}'" if number == 1 else reader.fault(line[:-1])
            if not line.endswith("\n"):
                fault = "the line has no end"
            if fault:
                return False, f"{path}:{number}: {fault}"
    if number == 0 or reader.question is not None:
        return False, f"{path}:{number + 1}: the block has no end" if number else f"{path}:1: the file is empty"
    return True, f"{path}: {reader.blocks} blocks, {reader.checks} checks"


def read(paths):
    try:
        answers = [read_file(path) for path in paths]
    except OSError as error:
        raise InputError(f"{error.filename}: cannot be read ({type(error).__name__})") from error
    for _, words in answers:
        print(words)
    return 0 if all(good for good, _ in answers) else 1


def version(root, gate_path, names):
    gate = {}
    if gate_path:
        try:
            gate = {name: timed.version for name, timed in row_said.said_by_gate(text_of(gate_path)).items()}
        except row_said.Unreadable as error:
            raise InputError(f"{gate_path}: these are no lines of the gate's quick run") from error
    versions = row_version.Versions(root, gate)
    lines = [f"{name}\t{versions.of(name)}\n" for name in names]
    sys.stdout.write("".join(lines))
    return 0


def split_options(words, known):
    """(the plain words, {option: value}); each option once, always with a value."""
    plain, options, words = [], {}, list(words)
    while words:
        word = words.pop(0)
        if not word.startswith("--"):
            plain.append(word)
        elif word[2:] in known and word[2:] not in options and words:
            options[word[2:]] = words.pop(0)
        else:
            raise InputError(f"usage: {word} is not known, has no value or stands twice")
    return plain, options


def main(words):
    root = pathlib.Path(__file__).resolve().parents[2]
    if words[:1] == ["--root"] and len(words) > 1:
        root, words = pathlib.Path(words[1]).resolve(), words[2:]
    command = words[0] if words else ""
    known = {"version": ("gate",), "block": ("append", *(name for name, _ in QUESTION)), "read": ()}
    if command not in known:
        raise InputError("usage: " + __doc__.splitlines()[0].rpartition(":")[0])
    plain, options = split_options(words[1:], known[command])
    if not plain or (command == "block" and len(plain) != 1):
        raise InputError("usage: " + __doc__.splitlines()[0].rpartition(":")[0])
    if command == "version":
        return version(root, options.get("gate"), plain)
    return read(plain) if command == "read" else block(root, plain[0], options)


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except InputError as error:
        print(f"checkrows: {error}", file=sys.stderr)
        sys.exit(2)
