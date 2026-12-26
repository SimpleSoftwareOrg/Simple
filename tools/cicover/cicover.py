"""cicover.py [--root DIR] [--cover FILE] [--list | --table]: check that every CI command step has a place in cover.tsv.

Exit 0: green. Exit 1: coverage or table fault. Exit 2: usage error, or a workflow or table file that cannot be read.
The reader knows only the forms that stand in this repository's workflow files and refuses every other line.
"""

import collections
import hashlib
import pathlib
import re
import sys

WORDS = ("build", "after", "rule", "only for the runners", "dropped")
COVER_REL = "tools/cicover/cover.tsv"
WORKFLOWS_REL = ".github/workflows"
DIGEST_RE = re.compile(r"^[0-9a-f]{64}$")
CONTROL_RE = re.compile(r"[\x00-\x1f\x7f]")

UNSAFE_RE = re.compile("[\x00-\x08\x0b-\x1f\x7f-\x9f\u2028\u2029\ufeff]")
KEY_RE = re.compile(r"([A-Za-z_][A-Za-z0-9_-]*):(?: (.*))?")
ITEM_RE = re.compile(r"- (?=[A-Za-z_])")
COMMENT_RE = re.compile(r" +#.*")
WORD_LIST_RE = re.compile(r"\[[A-Za-z0-9_-]+(?:, [A-Za-z0-9_-]+)*\]")
QUOTED_RE = re.compile(r"""(?:'((?:[^']|'')*)'|"([^"\\]*)")(?: +#.*)?""")
NO_TEXT_RE = re.compile(r"~|null|true|false|yes|no|on|off|y|n|\+?\.(?:inf|nan)|[+.]?[0-9][0-9a-fox._:+-]*", re.IGNORECASE)
PLAIN_STOP = " -?:,[]{}#&*!|><='\"%@`"
BLOCK_SIGNS = ("|", "|-", ">", ">-")

TOP_KEYS = ("name", "on", "permissions", "concurrency", "env", "defaults", "jobs")
JOB_KEYS = ("name", "if", "needs", "runs-on", "permissions", "concurrency", "timeout-minutes", "env", "environment", "strategy", "outputs", "steps", "uses", "with")
STEP_KEYS = ("name", "id", "if", "env", "run", "uses", "with", "continue-on-error", "timeout-minutes")
KNOWN_KEYS = (((), TOP_KEYS), (("jobs", "*"), JOB_KEYS), (("jobs", "*", "steps"), STEP_KEYS))
EMPTY_PLACES = (("on", "*"),)
ITEM_PLACES = (("on", "schedule"), ("jobs", "*", "steps"))
WORD_LIST_PLACES = (("on", "*", "branches"), ("on", "*", "types"), ("jobs", "*", "needs"))
BLOCK_PLACES = (("jobs", "*", "if"), ("jobs", "*", "steps", "run"), ("jobs", "*", "steps", "with", "path"))
TEXT_PLACES = (("jobs", "*", "uses"), ("jobs", "*", "steps", "name"), ("jobs", "*", "steps", "run"), ("jobs", "*", "steps", "uses"))
ACTION_RE = re.compile(r"[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)+@[0-9a-f]{40}")
REUSED_RE = re.compile(r"\./\.github/workflows/([A-Za-z0-9_.-]+)")

Step = collections.namedtuple("Step", "file job step digest")
Row = collections.namedtuple("Row", "lineno job step digest word sentence")
Line = collections.namedtuple("Line", "number indent content")
Node = collections.namedtuple("Node", "number value")


class InputError(Exception):
    """Input cannot be read or parsed."""


def sha256_text(text):
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def read_utf8(path, label):
    try:
        raw = path.read_bytes()
    except OSError as error:
        raise InputError(f"{label}: cannot be read ({type(error).__name__})") from error
    try:
        return raw.decode("utf-8")
    except UnicodeDecodeError as error:
        number = raw.count(b"\n", 0, error.start) + 1
        raise InputError(f"{label}:{number}: invalid UTF-8") from error


def stands_at(path, places):
    return any(len(path) == len(place) and all(want in ("*", have) for want, have in zip(place, path)) for place in places)


class Reader:
    """Reads one workflow file into dicts, lists and texts, each in a Node with its line number."""

    def __init__(self, text, label):
        self.label = label
        self.lines = text.split("\n")
        self.position = 0
        for number, line in enumerate(self.lines, 1):
            if UNSAFE_RE.search(line):
                self.refuse(number, "control character, carriage return or byte order mark")
            if line and not line.strip(" \t"):
                self.refuse(number, "a line of blanks only")
        if self.lines.pop():
            self.refuse(len(self.lines) + 1, "the last line has no line end")

    def refuse(self, number, reason):
        raise InputError(f"{self.label}:{number}: {reason}")

    def peek(self):
        while self.position < len(self.lines):
            line = self.lines[self.position]
            content = line.lstrip(" ")
            if content and not content.startswith("#"):
                if "\t" in line:
                    self.refuse(self.position + 1, "tab outside of a block")
                return Line(self.position + 1, len(line) - len(content), content.rstrip(" "))
            self.position += 1
        return None

    def document(self):
        first = self.peek()
        if first and (first.indent, first.content) == (0, "---"):
            self.position += 1
        return self.mapping(0, ())

    def mapping(self, indent, path):
        entries = {}
        while (line := self.peek()) and line.indent >= indent:
            if line.indent > indent:
                self.refuse(line.number, "unexpected indentation, or a value that goes on over a second line")
            self.position += 1
            self.entry(entries, line, path)
        return entries

    def entry(self, entries, line, path):
        if line.content.startswith(("---", "...")):
            self.refuse(line.number, "a second document, or a document end")
        match = KEY_RE.fullmatch(line.content)
        if not match:
            self.refuse(line.number, "no 'key: value' line of a known form")
        key = match[1]
        if key in entries:
            self.refuse(line.number, f"duplicate key '{key}'")
        for place, keys in KNOWN_KEYS:
            if stands_at(path, (place,)) and key not in keys:
                self.refuse(line.number, f"unknown key '{key}'")
        entries[key] = Node(line.number, self.value(match[2] or "", line, (*path, key)))

    def value(self, text, line, path):
        if text == "":
            return self.nested(line, path)
        if text in BLOCK_SIGNS and stands_at(path, BLOCK_PLACES):
            return self.block(text, line)
        if stands_at(path, WORD_LIST_PLACES) and WORD_LIST_RE.fullmatch(text):
            return text
        quoted = QUOTED_RE.fullmatch(text)
        if quoted:
            return quoted[2] if quoted[1] is None else quoted[1].replace("''", "'")
        return self.plain(text, line, path)

    def nested(self, line, path):
        below = self.peek()
        if below and below.indent > line.indent:
            return self.items(below.indent, path) if stands_at(path, ITEM_PLACES) else self.mapping(below.indent, path)
        if not stands_at(path, EMPTY_PLACES):
            self.refuse(line.number, "empty value")
        return None

    def items(self, indent, path):
        found = []
        while (line := self.peek()) and line.indent >= indent:
            if line.indent > indent or not ITEM_RE.match(line.content):
                self.refuse(line.number, "no '- key: value' line of a list")
            self.lines[self.position] = " " * (indent + 2) + line.content[2:]
            found.append(Node(line.number, self.mapping(indent + 2, path)))
        return found

    def plain(self, text, line, path):
        if text[0] in PLAIN_STOP:
            self.refuse(line.number, "a value of no known form")
        text = COMMENT_RE.sub("", text)
        if ": " in text or text.endswith(":"):
            self.refuse(line.number, "a colon in a text without quotes")
        if stands_at(path, TEXT_PLACES) and NO_TEXT_RE.fullmatch(text):
            self.refuse(line.number, f"'{text}' is no text without quotes")
        return text

    def block(self, sign, line):
        body = []
        indent = line.indent + 1
        while self.position < len(self.lines):
            row = self.lines[self.position]
            depth = len(row) - len(row.lstrip(" "))
            if row and depth < indent:
                break
            if not body:
                if not row:
                    self.refuse(self.position + 1, "a block that begins with an empty line")
                indent = depth
            body.append(row[indent:])
            self.position += 1
        while body and not body[-1]:
            body.pop()
        if not body:
            self.refuse(line.number, "a block without text")
        end = "" if sign.endswith("-") else "\n"
        if sign.startswith("|"):
            return "\n".join(body) + end
        if any(not row or row[0] in " \t" for row in body):
            self.refuse(line.number, "a folded block with an empty or an indented line")
        return " ".join(body) + end


def text_of(reader, node, name):
    if not isinstance(node.value, str) or not node.value.strip():
        reader.refuse(node.number, f"'{name}' must be a text")
    return node.value


def one_of(reader, node, first, second):
    if not isinstance(node.value, dict) or (first in node.value) == (second in node.value):
        reader.refuse(node.number, f"needs either '{first}' or '{second}'")
    return first if first in node.value else second


def read_step(reader, job, index, node):
    kind = one_of(reader, node, "run", "uses")
    text = text_of(reader, node.value[kind], kind)
    name = text_of(reader, node.value["name"], "name") if "name" in node.value else f"step-{index}"
    if kind == "run":
        return [Step(reader.label, job, name, sha256_text(text))]
    if not ACTION_RE.fullmatch(text):
        reader.refuse(node.value[kind].number, f"'{text}' is no action of another repository at a commit")
    return []


def read_job(reader, job, node, names):
    if one_of(reader, node, "steps", "uses") == "uses":
        text = text_of(reader, node.value["uses"], "uses")
        match = REUSED_RE.fullmatch(text)
        if not match or match[1] not in names:
            reader.refuse(node.value["uses"].number, f"reused workflow '{text}' is no file of {WORKFLOWS_REL}")
        return []
    steps = node.value["steps"]
    if not isinstance(steps.value, list):
        reader.refuse(steps.number, "'steps' must be a list")
    return [found for index, step in enumerate(steps.value, 1) for found in read_step(reader, job, index, step)]


def read_workflow(path, names):
    label = f"{WORKFLOWS_REL}/{path.name}"
    if path.is_symlink():
        raise InputError(f"{label}: symbolic link")
    reader = Reader(read_utf8(path, label), label)
    jobs = reader.document().get("jobs", Node(1, None))
    if not isinstance(jobs.value, dict):
        reader.refuse(jobs.number, "no jobs")
    return [step for job, node in jobs.value.items() for step in read_job(reader, job, node, names)]


def collect_steps(root):
    try:
        paths = sorted(path for path in (root / WORKFLOWS_REL).iterdir() if path.suffix in (".yml", ".yaml"))
    except OSError as error:
        raise InputError(f"{WORKFLOWS_REL}: cannot be read ({type(error).__name__})") from error
    if not paths:
        raise InputError(f"{WORKFLOWS_REL}: no workflow file")
    names = {path.name for path in paths}
    return [step for path in paths for step in read_workflow(path, names)]


def valid_field(value):
    return bool(value) and value == value.strip() and CONTROL_RE.search(value) is None


def read_cover(path, label):
    text = read_utf8(path, label)
    rows = {}
    findings = []
    for lineno, line in enumerate(text.split("\n"), 1):
        if line == "" or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != 5:
            findings.append(f"bad-line\t{label}:{lineno}\t{len(fields)} columns, 5 needed")
            continue
        job, step, digest, word, sentence = fields
        problems = []
        if not valid_field(job):
            problems.append("bad job")
        if not valid_field(step):
            problems.append("bad step")
        if not DIGEST_RE.fullmatch(digest):
            problems.append("bad digest")
        if word not in WORDS:
            problems.append(f"unknown word '{word}'")
        if not valid_field(sentence):
            problems.append("bad sentence")
        if word == "build" and "//" not in sentence:
            problems.append("a build line names its target (//)")
        if problems:
            findings.append(f"bad-line\t{label}:{lineno}\t{', '.join(problems)}")
            continue
        key = (job, step)
        if key in rows:
            findings.append(f"duplicate-line\t{label}:{lineno}\t{job}\t{step}")
            continue
        rows[key] = Row(lineno, job, step, digest, word, sentence)
    return rows, findings


def digest_matches(expected, actual):
    return expected == actual


def compare_cover(steps, rows, cover_label):
    findings = []
    seen = {}
    missing = 0
    changed = 0
    for item in steps:
        key = (item.job, item.step)
        if key in seen:
            findings.append(f"duplicate-step\t{item.file}\t{item.job}\t{item.step}")
            continue
        seen[key] = item
        if key not in rows:
            missing += 1
            findings.append(f"missing\t{item.file}\t{item.job}\t{item.step}\t{item.digest}")
            continue
        row = rows[key]
        if not digest_matches(row.digest, item.digest):
            changed += 1
            findings.append(f"changed\t{item.file}\t{item.job}\t{item.step}\t{cover_label}:{row.lineno}\t{row.digest}\t{item.digest}")
    extra = 0
    for key, row in rows.items():
        if key not in seen:
            extra += 1
            findings.append(f"extra\t{cover_label}:{row.lineno}\t{row.job}\t{row.step}\t{row.digest}")
    return findings, (len(seen), missing, changed, extra)


def parse_args(argv):
    root = pathlib.Path(__file__).resolve().parents[2]
    cover = None
    mode = "check"
    index = 0
    while index < len(argv):
        arg = argv[index]
        if arg == "--root":
            if index + 1 >= len(argv):
                raise InputError("usage: --root needs a directory")
            root = pathlib.Path(argv[index + 1]).resolve()
            index += 2
        elif arg == "--cover":
            if index + 1 >= len(argv):
                raise InputError("usage: --cover needs a file")
            cover = pathlib.Path(argv[index + 1])
            index += 2
        elif arg == "--list":
            if mode == "table":
                raise InputError("usage: --list and --table cannot be used together")
            mode = "list"
            index += 1
        elif arg == "--table":
            if mode == "list":
                raise InputError("usage: --list and --table cannot be used together")
            mode = "table"
            index += 1
        else:
            raise InputError(f"usage: unknown argument '{arg}'")
    return root, cover, mode


def cover_path_and_label(root, cover):
    if cover is None:
        return root / COVER_REL, COVER_REL
    resolved = cover.resolve()
    try:
        return resolved, resolved.relative_to(root).as_posix()
    except ValueError:
        return resolved, str(cover)


def main(argv):
    try:
        root, cover, mode = parse_args(argv)
        steps = collect_steps(root)
        if mode == "list":
            for item in steps:
                print(f"{item.file}\t{item.job}\t{item.step}\t{item.digest}")
            return 0
        cpath, clabel = cover_path_and_label(root, cover)
        rows, row_findings = read_cover(cpath, clabel)
        cmp_findings, (total, missing, changed, extra) = compare_cover(steps, rows, clabel)
        findings = row_findings + cmp_findings
        if findings:
            for line in findings:
                print(line)
            return 1
        if mode == "table":
            counts = collections.Counter(row.word for row in rows.values())
            for word in WORDS:
                print(f"{word}\t{counts[word]}")
            print(f"total\t{len(rows)}")
            return 0
        print(f"cicover: {total} steps covered, {missing} missing, {changed} changed, {extra} extra")
        return 0
    except InputError as error:
        print(f"cicover: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
