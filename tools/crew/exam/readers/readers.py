"""readers.py digest TASKS: the digest over all reader tasks.
readers.py plant REPOSITORY CHANGES CONFIG SEED OUT: plants one proven fault in each change (leaving every third untouched).
readers.py check REPOSITORY TASKS CONFIG: verifies clean passes and each planted fault compiles, differs, and turns a named test red.
readers.py run REPOSITORY TASKS CONFIG ROWS FINDINGS: checks tasks, runs the reader agent in each arm, writes exam-run and reader-run rows.
readers.py report ROWS FINDINGS: prints exam.py report/compare lines plus reader breakdown by fault kind, false per change, and price per found.

README.md has the formats, rules, limits, and exit codes.
"""

import ast
import contextlib
import fcntl
import hashlib
import importlib.util
import os
import pathlib
import random
import re
import shlex
import stat
import sys

EXAM_PATH = pathlib.Path(__file__).resolve().parents[1] / "exam.py"
SPEC = importlib.util.spec_from_file_location("exam", EXAM_PATH)
exam = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(exam)

KINDS = ("limit", "owner", "crash_order", "dead_test", "overflow")
C_SUFFIXES = (".c", ".h")
CODE_SUFFIXES = (".py", *C_SUFFIXES)
LINK_MODE = "120000"
COMPILE_SECONDS = 60
UNTOUCHED_EVERY = 3
LINE_SLACK = 5
MAX_CHANGES = 999
MAX_FINDINGS = 200
MAX_LINE = 999999
MAX_WHAT = 300
MAX_FINDINGS_BYTES = 1 << 19
MAX_BLOCK_LINES = 8
LINE_NO = r"[1-9][0-9]{0,5}"
WHAT_TEXT = r"(?=.*\S)[^\0\r]{1,%d}" % MAX_WHAT
FINDING_LINE = re.compile(r"^finding (%s) (%s) (%s)$" % (exam.PATH, LINE_NO, WHAT_TEXT))

CHANGE = {
    "commit": (r"[0-9a-f]{40}", 1, 1),
    "file": (exam.PATH, 1, 8),
    "hidden": (exam.PATH, 1, 16),
    "run": (exam.TEXT, 1, 1),
    "pass": (r"[A-Za-z0-9_./-]{1,100}", 1, 32),
    "minutes": (r"[1-9][0-9]{0,2}", 1, 1),
    "why": (exam.TEXT, 1, 1),
}

TASK = {
    **CHANGE,
    "planted": (r"[01]", 1, 1),
    "kind": ("none|" + "|".join(KINDS), 1, 1),
    "target": (exam.PATH, 0, 1),
    "line": (LINE_NO, 0, 1),
    "old": (exam.TEXT, 0, MAX_BLOCK_LINES),
    "new": (r"[^\0\r]{0,500}", 0, MAX_BLOCK_LINES),
    "harm": (exam.TEXT, 0, 1),
    "proof": (r"[A-Za-z0-9_./-]{1,100}", 0, 1),
}

READER_RUN = {
    **{name: exam.RUN[name] for name in exam.SAME},
    "arm": exam.SHORT,
    "task": exam.SHORT,
    "round": r"[1-9]",
    "planted": r"[01]",
    "kind": "none|" + "|".join(KINDS),
    "found": r"[01]|-",
    "false": exam.NUMBER + "|-",
    "findings": exam.NUMBER + "|-",
}

BRIEF_SUFFIX = (
    "\nWrite your findings into the file `{findings}`, in one of these two forms and with nothing else in it:\n"
    "- `none` alone when there is no real fault\n"
    "- one line per fault, at most %d lines: `finding <file> <line> <what>`\n"
    "`<file>` is the path from the root of the folder you read, such as `lib/x/a.c`, never with `/` or `./` in front.\n"
    "`<line>` is one number. `<what>` tells the fault in the same line, in at most %d characters.\n"
    "An answer in another form is lost as a whole.\n"
) % (MAX_FINDINGS, MAX_WHAT)

WRITE_OPS = re.compile(r"\b(write|flush|save|append|sync|fsync|persist|commit|put)\s*\(")
STATE_OPS = re.compile(r"\b(committed|clear|mark|done|state|offset|head|index|cursor|remove|pop|release|applied|ack|finish|flag)\b")
OWNER_WORDS = re.compile(r"\b(owner|actor|caller|user_id|account|user)\b")
OVERFLOW_WORDS = re.compile(r"\b(max_[a-z0-9_]*|MAX[A-Z0-9_]*|LIMIT[A-Z0-9_]*|CAP[A-Z0-9_]*|SIZE_MAX|INT64_MAX|overflow)\b")
SLICE_LIMIT = re.compile(r"(\[:\s*)([A-Za-z_][A-Za-z0-9_]*)(\s*\])")
ASSERT_EQ = re.compile(r"^(\s*assert\s+)(.+?)(\s*==\s*)(.+)$")
ASSERT_NOT = re.compile(r"^(\s*assert\s+)not\s+.+$")
ASSERT_PLAIN = re.compile(r"^(\s*assert\s+)(?!True\b).+$")
SELF_ASSERT_EQ = re.compile(r"^(\s*self\.assertEqual\(\s*)([^,]+)(,\s*)(.+)(\)\s*)$")
SELF_ASSERT_TRUE = re.compile(r"^(\s*self\.assertTrue\(\s*).+(\)\s*)$")
SELF_ASSERT_FALSE = re.compile(r"^(\s*self\.assertFalse\(\s*).+(\)\s*)$")
C_CHECK = re.compile(r"^\s*CHECK(?:_EQ_(?:I64|U64|STR|MEM))?\(")
C_FLAG = re.compile(r"(?<![^\s'\"])-[ID][^\s'\"]+")
NO_OWNER = re.compile(r"[\w\]]\s*!=\s*(?:NULL|None|0[uUlL]*)\b")
C_TOKEN = re.compile(
    r"//(?:\\\n|[^\n])*|/\*.*?\*/"
    r'|(?P<tok>(?:u8|u|U|L)?"(?:\\.|[^"\\])*"'
    r"|(?:u8|u|U|L)?'(?:\\.|[^'\\])*'"
    r"|[A-Za-z_][A-Za-z0-9_]*"
    r"|0[xX][0-9a-fA-F]+(?:\.[0-9a-fA-F]+)?(?:[pP][+-]?[0-9]+)?[A-Za-z0-9_]*"
    r"|[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?[A-Za-z0-9_]*"
    r"|\.[0-9]+(?:[eE][+-]?[0-9]+)?[A-Za-z0-9_]*"
    r"|<<=|>>=|\.\.\.|<=|>=|==|!=|&&|\|\||->|\+\+|--|<<|>>|##|[+\-*/%&|^=<>]=?"
    r"|[^\s])",
    re.DOTALL,
)
TAP_AWAY = re.compile(r"#\s*(?:skip|todo)\b", re.IGNORECASE)
RED = ("fail", "failed", "error", "not ok", "unexpected success")
AWAY = ("skip", "skipped")
STATUS_WORDS = r"not ok|ok|PASS(?:ED)?|FAIL(?:ED)?|ERROR|SKIP(?:PED)?|skipped|expected failure|unexpected success|UNEXPECTED SUCCESS"


def status_forms(name):
    """How a test frame says what became of one test: ctest, a word in front of the name, the line of unittest, a word behind the name."""
    here = r"(?:[^\s\"]*[^A-Za-z0-9_\s\"])?%s(?![A-Za-z0-9_])" % re.escape(name)
    return [re.compile(form) for form in (
        r'^\{"id":"%s","status":"([a-z]+)"' % here,
        r"^\[?(%s)\b[\]:]?(?: \d+)?(?: -)? +%s" % (STATUS_WORDS, here),
        r"^\s*%s(?: \(.*?\))? \.\.\. (%s)\b" % (here, STATUS_WORDS),
        r"^\s*%s:? +(%s)\b" % (here, STATUS_WORDS),
    )]


def test_failed(name, output):
    """Red is only a test whose own status says so. A skipped one is not, and a test without a status proves nothing."""
    forms = status_forms(name)
    said = set()
    for line in output.split("\n"):
        match = next((found for found in (form.match(line) for form in forms) if found), None)
        if match:
            said.add("skipped" if TAP_AWAY.search(line) and line.startswith(("ok ", "not ok ")) else match.group(1).lower())
    return not said.intersection(AWAY) and bool(said.intersection(RED))


def read_change(name, text):
    head, _, words = text.partition("\n" + exam.MARK + "\n")
    change = exam.read_words(head.split("\n"), CHANGE, name)
    if words.strip() == "" or change["commit"][0][:7] in words:
        raise exam.Stop(exam.WORDS, "%s: the words of the change are missing or name the commit" % name)
    return {**change, "name": name, "words": words}


def read_task(name, text):
    head, _, words = text.partition("\n" + exam.MARK + "\n")
    task = exam.read_words(head.split("\n"), TASK, name)
    planted = task["planted"][0] == "1"
    if planted:
        needed = ("target", "line", "old", "new", "harm", "proof")
        if task["kind"][0] == "none" or any(not task[field] for field in needed):
            raise exam.Stop(exam.WORDS, "%s: planted task lacks target, line, old, new, harm, or proof" % name)
        if task["old"] == task["new"]:
            raise exam.Stop(exam.WORDS, "%s: old and new lines must differ" % name)
        if not exam.below(task["target"][0], task["file"]) or exam.below(task["target"][0], task["hidden"]):
            raise exam.Stop(exam.WORDS, "%s: target %s is not in file list, or it is hidden" % (name, task["target"][0]))
        if task["proof"][0] not in task["pass"]:
            raise exam.Stop(exam.WORDS, "%s: proof %s is not in pass list" % (name, task["proof"][0]))
    else:
        forbidden = ("target", "line", "old", "new", "harm", "proof")
        if task["kind"][0] != "none" or any(task[field] for field in forbidden):
            raise exam.Stop(exam.WORDS, "%s: untouched task must have kind none and no planted fields" % name)
    if words.strip() == "" or task["commit"][0][:7] in words:
        raise exam.Stop(exam.WORDS, "%s: the words of the task are missing or name the commit" % name)
    return {**task, "name": name, "words": words}


def read_named(folder, suffix, parser):
    files = sorted(pathlib.Path(folder).rglob("*" + suffix), key=lambda path: path.stem)
    names = [path.stem for path in files]
    if not files or len(files) > MAX_CHANGES or len(set(names)) != len(names) or not all(re.fullmatch(exam.SHORT, name) for name in names):
        raise exam.Stop(exam.WORDS, "expected 1 to %d unique *%s files with short names" % (MAX_CHANGES, suffix))
    digest = hashlib.sha256(b"readers 1\n")
    items = []
    for path in files:
        text = exam.read_text(path)
        digest.update(b"%s %d\n" % (path.stem.encode(), len(text.encode())) + text.encode())
        items.append(parser(path.stem, text))
    return items, digest.hexdigest()


def find_block_line(text, old_lines):
    lines = text.split("\n")
    size = len(old_lines)
    if size == 0 or size > len(lines):
        return 0
    hits = [index for index in range(len(lines) - size + 1) if lines[index:index + size] == old_lines]
    return hits[0] + 1 if len(hits) == 1 else 0


def apply_block(text, old_lines, new_lines):
    lines = text.split("\n")
    start = find_block_line(text, old_lines)
    if start == 0:
        raise exam.Stop(exam.INVALID, "old block does not appear exactly once")
    index = start - 1
    return "\n".join(lines[:index] + new_lines + lines[index + len(old_lines):])


def compiles_in(place, path, item):
    """Does the file compile where it lies in the prepared copy, with the folders and names that the test command gives the compiler."""
    if path.endswith(".py"):
        try:
            compile((place / path).read_bytes(), path, "exec")
        except (SyntaxError, ValueError):
            return False
    if path.endswith(C_SUFFIXES):
        words = ["clang", "-std=c17", "-w", "-fsyntax-only", *C_FLAG.findall(item["run"][0]), "-I.", "-Igate", "-x", "c", path]
        code, _ = exam.call(words, place, COMPILE_SECONDS, os.devnull, exam.closed())
        return code == 0
    return True


def c_tokens(text):
    return [match.group("tok") for match in C_TOKEN.finditer(text) if match.group("tok") is not None]


def program_differs(path, old_text, new_text):
    if path.endswith(".py"):
        try:
            return ast.dump(ast.parse(old_text)) != ast.dump(ast.parse(new_text))
        except SyntaxError:
            return old_text != new_text
    if path.endswith(C_SUFFIXES):
        return c_tokens(old_text) != c_tokens(new_text)
    old_lines = [line.strip() for line in old_text.splitlines() if line.strip()]
    new_lines = [line.strip() for line in new_text.splitlines() if line.strip()]
    return old_lines != new_lines


def files_in_commit(repository, item):
    listing = exam.ask(repository, "ls-tree", "-r", "-z", "--full-tree", item["commit"][0])
    if listing is None:
        raise exam.Stop(exam.SOURCE, "%s: the commit cannot be read" % item["name"])
    files = {}
    for row in listing.decode("utf-8", "surrogateescape").split("\0")[:-1]:
        about, path = row.split("\t", 1)
        mode, kind, blob = about.split(" ")
        if kind == "blob":
            files[path] = (mode, blob)
    for word in ("file", "hidden"):
        for path in item[word]:
            if not any(exam.below(file, [path]) for file in files):
                raise exam.Stop(exam.INVALID, "%s: `%s %s` is not in the commit" % (item["name"], word, path))
    return files


def read_blob(repository, blob):
    """The text of a file, or nothing when it is not UTF-8."""
    data = exam.ask(repository, "cat-file", "blob", blob)
    if data is None:
        raise exam.Stop(exam.SOURCE, "blob %s cannot be read" % blob[:12])
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return None


def prepare_copy(repository, item, files, place, links, fault=None):
    hidden = {path for path in files if exam.below(path, item["hidden"]) or path.endswith((".task", ".change"))}
    secret = {files[path][1] for path in files if exam.below(path, item["hidden"])} - {exam.EMPTY_FILE}
    shown = [path for path in files if path not in hidden and files[path][1] in secret]
    if shown:
        raise exam.Stop(exam.INVALID, "%s: %s has the content of a hidden file" % (item["name"], shown[0]))
    exam.write_commit(repository, item["commit"][0], place)
    for path in hidden:
        (place / path).unlink()
        for folder in (place / path).parents:
            if folder == place or any(folder.iterdir()):
                break
            folder.rmdir()
    if fault is not None:
        target = place / fault["target"]
        original = target.read_text(encoding="utf-8")
        edited = apply_block(original, fault["old"], fault["new"])
        target.write_text(edited, encoding="utf-8")
    for name, target in links:
        exam.remove(place / name)
        (place / name).symlink_to(target)


def put_hidden(repository, item, files, place):
    for path in files:
        if exam.below(path, item["hidden"]):
            exam.remove(place / path)
            (place / path).parent.mkdir(parents=True, exist_ok=True)
            (place / path).write_bytes(exam.ask(repository, "cat-file", "blob", files[path][1]))
            (place / path).chmod(int(files[path][0], 8) & 0o777)


def judged_copy(repository, item, files, config, folder, fault=None):
    place = folder / "judged"
    prepare_copy(repository, item, files, place, config["links"], fault=fault)
    put_hidden(repository, item, files, place)
    return place


def run_hidden_tests(item, config, place):
    output = place.with_name("tests.txt")
    code, _ = exam.call(shlex.split(item["run"][0]), place, exam.TEST_SECONDS, output, exam.closed(config["environment"]))
    text = output.read_text(encoding="utf-8", errors="replace")
    failed = [name for name in item["pass"] if test_failed(name, text)]
    passed_all = all(exam.passed(name, text) for name in item["pass"])
    return code == 0 and passed_all and not failed, failed


def is_owner_guard(condition):
    return OWNER_WORDS.search(condition) is not None and "!=" in NO_OWNER.sub("", condition)


def takes_result(line, following):
    """Does the second line use a name that the first one sets. Then the two cannot change places."""
    match = re.match(r"\s*(?:[A-Za-z_][\w ]*[ *])?([A-Za-z_]\w*)\s*=[^=]", line)
    return match is not None and re.search(r"\b%s\b" % match.group(1), following) is not None


def is_crash_pair(line, following):
    same_depth = len(line) - len(line.lstrip()) == len(following) - len(following.lstrip())
    return same_depth and WRITE_OPS.search(line) and STATE_OPS.search(following) and not takes_result(line, following)


def py_candidates(path, lines):
    found = []
    for index, line in enumerate(lines):
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        indent = line[:len(line) - len(line.lstrip())]
        if stripped.startswith("if ") and stripped.endswith(":"):
            if OVERFLOW_WORDS.search(stripped) and (" - " in stripped or " // " in stripped):
                found.append({
                    "kind": "overflow", "target": path, "line": index + 1,
                    "old": [line], "new": [indent + "if False:"],
                    "harm": "Disables the overflow guard before arithmetic.",
                })
                continue
            if is_owner_guard(stripped):
                found.append({
                    "kind": "owner", "target": path, "line": index + 1,
                    "old": [line], "new": [indent + "if False:"],
                    "harm": "Disables the owner check on this path.",
                })
                continue
        if index + 1 < len(lines):
            nxt = lines[index + 1]
            if is_crash_pair(line, nxt):
                found.append({
                    "kind": "crash_order", "target": path, "line": index + 1,
                    "old": [line, nxt], "new": [nxt, line],
                    "harm": "Updates state before durability write, losing work on a crash.",
                })
        match = ASSERT_EQ.match(line)
        if match and match.group(2).strip() != match.group(4).strip():
            found.append({
                "kind": "dead_test", "target": path, "line": index + 1,
                "old": [line], "new": ["%s%s%s%s" % (match.group(1), match.group(2), match.group(3), match.group(2))],
                "harm": "Compares the expression to itself so the assertion cannot fail.",
            })
            continue
        if ASSERT_NOT.match(line) or ASSERT_PLAIN.match(line):
            found.append({
                "kind": "dead_test", "target": path, "line": index + 1,
                "old": [line], "new": [indent + "assert True"],
                "harm": "Replaces the assertion with a constant true check that cannot fail.",
            })
            continue
        match = SELF_ASSERT_EQ.match(line)
        if match and match.group(2).strip() != match.group(4).strip():
            found.append({
                "kind": "dead_test", "target": path, "line": index + 1,
                "old": [line], "new": ["%s%s%s%s%s" % (match.group(1), match.group(2), match.group(3), match.group(2), match.group(5))],
                "harm": "Compares the value to itself so the test cannot fail.",
            })
            continue
        if SELF_ASSERT_TRUE.match(line):
            found.append({
                "kind": "dead_test", "target": path, "line": index + 1,
                "old": [line], "new": [indent + "self.assertTrue(True)"],
                "harm": "Replaces the assertion with True so the test cannot fail.",
            })
            continue
        if SELF_ASSERT_FALSE.match(line):
            found.append({
                "kind": "dead_test", "target": path, "line": index + 1,
                "old": [line], "new": [indent + "self.assertFalse(False)"],
                "harm": "Replaces the assertion with False so the test cannot fail.",
            })
            continue
        limit_edit = py_limit_edit(line, stripped)
        if limit_edit is not None:
            found.append({
                "kind": "limit", "target": path, "line": index + 1,
                "old": [line], "new": [limit_edit],
                "harm": "Shifts the boundary check by one.",
            })
    return found


def py_limit_edit(line, stripped):
    match = SLICE_LIMIT.search(line)
    if match:
        return line[:match.start()] + match.group(1) + match.group(2) + " + 1" + match.group(3) + line[match.end():]
    if stripped.startswith(("if ", "elif ", "while ", "return ")):
        for old_op, new_op in ((" <= ", " < "), (" < ", " <= "), (" >= ", " > "), (" > ", " >= ")):
            if old_op in line:
                return line.replace(old_op, new_op, 1)
    return None


def outside_quotes(line, start):
    """(place, sign, depth of the round brackets after it) for each sign that stands in no string."""
    depth, quote, escaped = 0, None, False
    for index in range(start, len(line)):
        char = line[index]
        if quote is not None:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = None
            continue
        if char in ("\"", "'"):
            quote = char
        depth += {"(": 1, ")": -1}.get(char, 0)
        yield index, char, depth


def matching_paren(line, start):
    return next((index for index, char, depth in outside_quotes(line, start) if char == ")" and depth == 0), -1)


def dead_check(line):
    """The line of a ctest check with a check in its place that always holds, or nothing."""
    match = C_CHECK.match(line)
    if match is None:
        return None
    start = match.end() - 1
    close = matching_paren(line, start)
    if close == -1 or line[close + 1:].strip() != ";":
        return None
    commas = [index for index, char, depth in outside_quotes(line, start) if char == "," and depth == 1 and index < close]
    parts = [line[left + 1:right].strip() for left, right in zip([start, *commas], [*commas, close])]
    if len(parts) == 2:
        parts[1] = "1"
    elif len(parts) in (3, 5):
        half = len(parts) // 2
        parts[1 + half:] = parts[1:1 + half]
    else:
        return None
    return line[:start + 1] + ", ".join(parts) + line[close:]


def c_candidates(path, lines):
    found = []
    for index, line in enumerate(lines):
        stripped = line.strip()
        if not stripped or stripped.startswith(("//", "/*", "*")):
            continue
        if stripped.startswith("if ("):
            open_pos = line.index("(")
            close = matching_paren(line, open_pos)
            if close != -1:
                tokens = c_tokens(line[open_pos + 1:close])
                words = " ".join(tok for tok in tokens if not tok.endswith(('"', "'")))
                prefix = line[:open_pos + 1]
                suffix = line[close:]
                if OVERFLOW_WORDS.search(words) and any(tok in ("-", "/") for tok in tokens):
                    found.append({
                        "kind": "overflow", "target": path, "line": index + 1,
                        "old": [line], "new": [prefix + "0" + suffix],
                        "harm": "Disables the overflow guard before arithmetic.",
                    })
                    continue
                if is_owner_guard(words):
                    found.append({
                        "kind": "owner", "target": path, "line": index + 1,
                        "old": [line], "new": [prefix + "0" + suffix],
                        "harm": "Disables the owner check on this path.",
                    })
                    continue
        if index + 1 < len(lines):
            nxt = lines[index + 1]
            if is_crash_pair(line, nxt):
                found.append({
                    "kind": "crash_order", "target": path, "line": index + 1,
                    "old": [line, nxt], "new": [nxt, line],
                    "harm": "Updates state before durability write, losing work on a crash.",
                })
        dead = dead_check(line)
        if dead is not None:
            found.append({
                "kind": "dead_test", "target": path, "line": index + 1,
                "old": [line], "new": [dead],
                "harm": "Replaces the check with one that always holds, so the test cannot fail.",
            })
            continue
        for old_op, new_op in ((" <= ", " < "), (" < ", " <= "), (" >= ", " > "), (" > ", " >= ")):
            if old_op in line and ("if (" in stripped or "return " in stripped or "for (" in stripped):
                found.append({
                    "kind": "limit", "target": path, "line": index + 1,
                    "old": [line], "new": [line.replace(old_op, new_op, 1)],
                    "harm": "Shifts the boundary check by one.",
                })
                break
    return found


def block_fits_task(item):
    return (
        1 <= item["line"] <= MAX_LINE
        and 1 <= len(item["old"]) <= MAX_BLOCK_LINES
        and len(item["new"]) <= MAX_BLOCK_LINES
        and all(re.fullmatch(TASK["old"][0], line) for line in item["old"])
        and all(re.fullmatch(TASK["new"][0], line) for line in item["new"])
    )


def find_candidates(path, text, seed, preferred=None):
    lines = text.split("\n")
    raw = py_candidates(path, lines) if path.endswith(".py") else c_candidates(path, lines) if path.endswith(C_SUFFIXES) else []
    unique = [item for item in raw if find_block_line(text, item["old"]) == item["line"] and block_fits_task(item)]
    digest = hashlib.sha256(("%s:%s" % (seed, path)).encode()).digest()
    rng = random.Random(int.from_bytes(digest[:8], "big"))
    rng.shuffle(unique)
    if preferred in KINDS:
        unique.sort(key=lambda item: 0 if item["kind"] == preferred else 1)
    return unique


def format_task(change, fault=None):
    lines = ["commit %s" % change["commit"][0]]
    if fault is None:
        lines.extend(["planted 0", "kind none"])
    else:
        lines.extend([
            "planted 1",
            "kind %s" % fault["kind"],
            "target %s" % fault["target"],
            "line %d" % fault["line"],
        ])
        for old_line in fault["old"]:
            lines.append("old %s" % old_line)
        for new_line in fault["new"]:
            lines.append("new %s" % new_line)
        lines.append("harm %s" % fault["harm"])
        lines.append("proof %s" % fault["proof"])
    for rel in change["file"]:
        lines.append("file %s" % rel)
    for rel in change["hidden"]:
        lines.append("hidden %s" % rel)
    lines.append("run %s" % change["run"][0])
    for name in change["pass"]:
        lines.append("pass %s" % name)
    lines.append("minutes %s" % change["minutes"][0])
    lines.append("why %s" % change["why"][0])
    lines.append(exam.MARK)
    lines.append(change["words"].rstrip("\n"))
    return "\n".join(lines) + "\n"


def expanded_files(files, change):
    result = []
    seen = set()
    for rel in change["file"]:
        matches = sorted(
            path for path in files
            if exam.below(path, [rel])
            and not exam.below(path, change["hidden"])
            and not path.endswith((".task", ".change"))
        )
        for path in matches:
            if path not in seen:
                seen.add(path)
                result.append(path)
    return result


def fault_sites(repository, change, files, seed, preferred):
    sites = []
    for rel in expanded_files(files, change):
        source = read_blob(repository, files[rel][1]) if rel.endswith(CODE_SUFFIXES) and files[rel][0] != LINK_MODE else None
        if source is None:
            continue
        for item in find_candidates(rel, source, seed, preferred=preferred):
            if program_differs(rel, source, apply_block(source, item["old"], item["new"])):
                sites.append(item)
    return sorted(sites, key=lambda item: item["kind"] != preferred)


def plant_one(repository, change, files, sites, config):
    with exam.room(config) as folder:
        place = judged_copy(repository, change, files, config, folder)
        whole = {path for path in sorted({item["target"] for item in sites}) if compiles_in(place, path, change)}
        clean_ok, _ = run_hidden_tests(change, config, place)
    if not clean_ok:
        return None, "clean tests failed"
    if sites and not whole:
        return None, "clean code does not compile"
    for item in sites:
        if item["target"] not in whole:
            continue
        with exam.room(config) as folder:
            place = judged_copy(repository, change, files, config, folder, fault=item)
            if not compiles_in(place, item["target"], change):
                continue
            _, failed = run_hidden_tests(change, config, place)
        if failed:
            return {**item, "proof": failed[0]}, ""
    return None, "no fitting fault site"


def plant(repository, changes, config, seed, out_dir, out):
    if not re.fullmatch(r"[A-Za-z0-9_.-]{1,64}", seed):
        raise exam.Stop(exam.WORDS, "seed must be 1 to 64 letters, digits, _, ., or -")
    out_path = pathlib.Path(out_dir)
    out_path.mkdir(parents=True, exist_ok=True)
    if any(out_path.rglob("*.task")):
        raise exam.Stop(exam.WORDS, "OUT holds tasks already; name an empty folder")
    for index, change in enumerate(changes):
        files = files_in_commit(repository, change)
        untouched = (index + 1) % UNTOUCHED_EVERY == 0
        sites = [] if untouched else fault_sites(repository, change, files, seed, KINDS[index % len(KINDS)])
        fault, reason = plant_one(repository, change, files, sites, config)
        if fault is None and (not untouched or reason == "clean tests failed"):
            out.write("skip 1 change=%s reason=%s\n" % (change["name"], reason))
            continue
        (out_path / (change["name"] + ".task")).write_text(format_task(change, fault=fault), encoding="utf-8")
        if fault is None:
            out.write("plant 1 change=%s planted=0 kind=none\n" % change["name"])
        else:
            out.write("plant 1 change=%s planted=1 kind=%s line=%d proof=%s\n" % (
                change["name"], fault["kind"], fault["line"], fault["proof"]))


def wrong_place(repository, task, files):
    """Why the fault of a task cannot be put in, or nothing."""
    target = task["target"][0]
    if target not in files or files[target][0] == LINK_MODE:
        return "target %s is not a file in the commit" % target
    source = read_blob(repository, files[target][1])
    if source is None:
        return "target %s is not UTF-8 text" % target
    line = find_block_line(source, task["old"])
    if line == 0:
        return "old block does not stand once"
    if line != int(task["line"][0]):
        return "line %s does not match %d" % (task["line"][0], line)
    if not program_differs(target, source, apply_block(source, task["old"], task["new"])):
        return "planted code is not another program"
    return None


def verify_task(repository, task, config):
    files = files_in_commit(repository, task)
    planted = task["planted"][0] == "1"
    wrong = wrong_place(repository, task, files) if planted else None
    with exam.room(config) as folder:
        place = judged_copy(repository, task, files, config, folder)
        if planted and wrong is None and not compiles_in(place, task["target"][0], task):
            wrong = "clean code does not compile"
        clean_ok, _ = run_hidden_tests(task, config, place)
    if wrong is not None or not planted:
        return clean_ok, None, wrong or ("valid" if clean_ok else "invalid")
    fault = {"target": task["target"][0], "old": task["old"], "new": task["new"]}
    with exam.room(config) as folder:
        place = judged_copy(repository, task, files, config, folder, fault=fault)
        if not compiles_in(place, task["target"][0], task):
            return clean_ok, None, "planted code does not compile"
        planted_ok, failed = run_hidden_tests(task, config, place)
    return clean_ok, planted_ok, "valid" if clean_ok and task["proof"][0] in failed else "invalid"


def check(repository, tasks, config, out):
    wrong = []
    for task in tasks:
        clean_ok, planted_ok, verdict = verify_task(repository, task, config)
        if task["planted"][0] == "0":
            out.write("check 1 task=%s planted=0 clean=%d %s\n" % (task["name"], int(clean_ok), verdict))
        else:
            shown = "-" if planted_ok is None else str(int(planted_ok))
            out.write("check 1 task=%s planted=1 kind=%s clean=%d planted=%s %s\n" % (
                task["name"], task["kind"][0], int(clean_ok), shown, verdict))
        if verdict != "valid":
            wrong.append(task["name"])
    if wrong:
        raise exam.Stop(exam.INVALID, "%d of %d tasks are invalid" % (len(wrong), len(tasks)))


def parse_findings_text(text):
    if text == "":
        return None
    if text.endswith("\n"):
        text = text[:-1]
    lines = text.split("\n")
    if lines == ["none"]:
        return []
    if not lines or len(lines) > MAX_FINDINGS:
        return None
    parsed = []
    for line in lines:
        match = FINDING_LINE.match(line)
        if not match:
            return None
        file_path, line_str, what = match.groups()
        line_num = int(line_str)
        if not 1 <= line_num <= MAX_LINE:
            return None
        parsed.append({"file": file_path, "line": line_num, "what": what})
    return parsed


def read_findings(path):
    """The findings, or nothing. A link is not followed, a pipe is not waited for, and a huge file is not read."""
    try:
        with open(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
            if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
                return None
            data = stream.read(MAX_FINDINGS_BYTES + 1)
        return parse_findings_text(data.decode("utf-8")) if len(data) <= MAX_FINDINGS_BYTES else None
    except (OSError, UnicodeDecodeError):
        return None


def matches_planted(finding, task):
    return (
        task["planted"][0] == "1"
        and finding["file"] == task["target"][0]
        and abs(finding["line"] - int(task["line"][0])) <= LINE_SLACK
    )


def score_findings(task, findings):
    if findings is None:
        return {"right": 0, "found": "-", "false": "-", "count": "-"}
    if task["planted"][0] == "0":
        false_count = len(findings)
        return {"right": 1 if false_count == 0 else 0, "found": 0, "false": false_count, "count": false_count}
    hits = [item for item in findings if matches_planted(item, task)]
    found = 1 if hits else 0
    false_count = len(findings) - len(hits)
    return {"right": found, "found": found, "false": false_count, "count": len(findings)}


def reader_row_of(fields):
    return "reader-run 1 " + " ".join("%s=%s" % (name, fields[name]) for name in READER_RUN) + "\n"


def read_reader_rows(text):
    rows, seen = [], set()
    for number, line in enumerate(text.split("\n")[:-1], 1):
        pairs = [word.partition("=") for word in line.split(" ")[2:]]
        fields = {name: value for name, _, value in pairs}
        whole = line.startswith("reader-run 1 ") and [name for name, _, _ in pairs] == list(READER_RUN)
        if not whole or not all(re.fullmatch(pattern, fields[name]) for name, pattern in READER_RUN.items()):
            raise exam.Stop(exam.WORDS, "the findings file, line %d is wrong" % number)
        key = tuple(fields[name] for name in (*exam.SAME, "arm", "task", "round"))
        if key in seen:
            raise exam.Stop(exam.WORDS, "the findings file, line %d stands there twice" % number)
        seen.add(key)
        rows.append(fields)
    if text and not text.endswith("\n"):
        raise exam.Stop(exam.WORDS, "the findings file, the last line is not whole")
    return rows


def one_run(repository, task, config, arm):
    files = files_in_commit(repository, task)
    fault = None
    if task["planted"][0] == "1":
        fault = {"target": task["target"][0], "old": task["old"], "new": task["new"]}
    with exam.room(config) as folder:
        place = folder / "copy"
        brief = folder / "brief.md"
        use = folder / "use.txt"
        findings_path = folder / "findings.txt"
        prepare_copy(repository, task, files, place, config["links"], fault=fault)
        brief.write_text(config["arms"][arm] + task["words"] + BRIEF_SUFFIX.replace("{findings}", str(findings_path)), encoding="utf-8")
        words = [
            word.replace("{brief}", str(brief))
            .replace("{folder}", str(place))
            .replace("{use}", str(use))
            .replace("{findings}", str(findings_path))
            for word in shlex.split(config["agent"][0])
        ]
        code, seconds = exam.call(words, place, 60 * int(task["minutes"][0]), folder / "agent.txt", exam.closed(config["environment"]))
        if code == exam.NO_TURN_CODE:
            raise exam.Stop(exam.NO_TURN, "the agent had no turn (limit or login); no row for %s" % task["name"])
        tokens, price = exam.used(use)
        parsed = read_findings(findings_path) if code == 0 else None
        scored = score_findings(task, parsed)
    if code is None:
        end = "stopped"
    elif code != 0 or parsed is None:
        end = "failed"
    else:
        end = "done"
    return (
        {"right": scored["right"], "end": end, "seconds": seconds, "tokens": tokens, "price": price},
        {
            "planted": task["planted"][0],
            "kind": task["kind"][0],
            "found": str(scored["found"]),
            "false": str(scored["false"]),
            "findings": str(scored["count"]),
        },
    )


def run_key(row):
    return tuple(row[name] for name in (*exam.SAME, "arm", "task", "round"))


def add_line(path, line):
    with open(path, "a", encoding="utf-8") as stream:
        stream.write(line)
        stream.flush()
        os.fsync(stream.fileno())


def cut_to(path, text):
    """Takes away the end of a file that a stopped run left behind; what stays is not written again."""
    if len(text.encode("utf-8")) < path.stat().st_size:
        os.truncate(path, len(text.encode("utf-8")))


def without_half(text, head):
    """The text without a last line that was only half written."""
    cut = text.rfind("\n") + 1
    half = text[cut:]
    return text[:cut] if half.startswith(head) or head.startswith(half) else text


def rows_to_continue(rows_path, findings_path):
    """The rows that are there. A finding is written before its row, so a run that was stopped between the two leaves one finding too many at the end."""
    for path in (rows_path, findings_path):
        with contextlib.suppress(FileExistsError), open(path, "x", encoding="utf-8"):
            pass
    if os.path.samefile(rows_path, findings_path):
        raise exam.Stop(exam.WORDS, "ROWS and FINDINGS are the same file")
    rows_text = without_half(exam.read_text(rows_path), "exam-run 1 ")
    findings_text = without_half(exam.read_text(findings_path), "reader-run 1 ")
    exam_rows = exam.read_rows(rows_text)
    there = {run_key(row) for row in exam_rows}
    reader_keys = [run_key(row) for row in read_reader_rows(findings_text)]
    if len(reader_keys) == len(there) + 1 and reader_keys[-1] not in there:
        reader_keys.pop()
        findings_text = "".join(findings_text.splitlines(keepends=True)[:-1])
    if there != set(reader_keys):
        raise exam.Stop(exam.WORDS, "rows and findings do not match")
    cut_to(rows_path, rows_text)
    cut_to(findings_path, findings_text)
    return there


def run(repository, tasks, digest, config, rows_path, findings_path, out):
    if config["job"][0] != "reader":
        raise exam.Stop(exam.WORDS, "job must be `reader`")
    there = rows_to_continue(rows_path, findings_path)
    same = {"digest": digest, **{name: config[name][0] for name in exam.SAME[1:]}, "of": len(tasks), "rounds": config["rounds"][0]}
    missing = [
        (turn, task, arm)
        for turn, task, arm in exam.plan(tasks, config)
        if (*(same[name] for name in exam.SAME), arm, task["name"], str(turn)) not in there
    ]
    if missing:
        check(repository, tasks, config, out)
    for turn, task, arm in missing:
        exam_part, reader_part = one_run(repository, task, config, arm)
        exam_line = exam.row_of({**same, "arm": arm, "task": task["name"], "round": turn, **exam_part})
        reader_line = reader_row_of({**{name: same[name] for name in exam.SAME}, "arm": arm, "task": task["name"], "round": str(turn), **reader_part})
        add_line(findings_path, reader_line)
        add_line(rows_path, exam_line)
        out.write(exam_line)


def report(exam_rows, reader_rows, out):
    exam_keys = {run_key(row): row for row in exam_rows}
    reader_keys = {run_key(row): row for row in reader_rows}
    if set(exam_keys) != set(reader_keys):
        raise exam.Stop(exam.WORDS, "rows and findings do not match")
    exam.report(exam_rows, out)
    groups = {}
    for row in reader_rows:
        arms = groups.setdefault(tuple(row[name] for name in exam.SAME), {})
        arms.setdefault(row["arm"], {})[row["task"], row["round"]] = row
    exam_groups = {}
    for row in exam_rows:
        arms = exam_groups.setdefault(tuple(row[name] for name in exam.SAME), {})
        arms.setdefault(row["arm"], {})[row["task"], row["round"]] = row
    for key, arms in groups.items():
        same = " ".join("%s=%s" % pair for pair in zip(exam.SAME, key))
        rounds = max(int(row["rounds"]) for found in exam_groups[key].values() for row in found.values())
        for arm, found in arms.items():
            mine = list(found.values())
            exam_mine = list(exam_groups[key][arm].values())
            wanted = int(exam_mine[0]["of"]) * rounds
            if len(mine) != wanted:
                out.write("not finished readers %s arm=%s: %d of %d\n" % (same, arm, len(mine), wanted))
                continue
            planted_rows = [row for row in mine if row["planted"] == "1"]
            untouched_rows = [row for row in mine if row["planted"] == "0"]
            for kind in KINDS:
                kind_rows = [row for row in planted_rows if row["kind"] == kind]
                if kind_rows:
                    out.write("reader-kind 1 %s arm=%s kind=%s found=%s total=%d\n" % (
                        same, arm, kind, exam.total(kind_rows, "found"), len(kind_rows)))
            found_total = exam.total(planted_rows, "found")
            false_total = exam.total(mine, "false")
            false_per_change = "-" if false_total == "-" else ("%.2f" % (false_total / len(mine)))
            price_total = exam.total(exam_mine, "price")
            if price_total == "-" or found_total == "-" or found_total == 0:
                price_per_found = "-"
            else:
                price_per_found = str((price_total + found_total // 2) // found_total)
            out.write(
                "reader-summary 1 %s arm=%s found=%s planted=%d untouched=%d false=%s changes=%d false-per-change=%s price-per-found=%s\n"
                % (same, arm, found_total, len(planted_rows), len(untouched_rows), false_total, len(mine), false_per_change, price_per_found)
            )


def work(command, words, out):
    if command == "report":
        exam_rows = exam.read_rows(exam.read_text(pathlib.Path(words[0])))
        reader_rows = read_reader_rows(exam.read_text(pathlib.Path(words[1])))
        report(exam_rows, reader_rows, out)
        return
    if command == "digest":
        _, digest = read_named(words[0], ".task", read_task)
        out.write(digest + "\n")
        return
    changes_wanted = command == "plant"
    items, digest = read_named(words[1], *((".change", read_change) if changes_wanted else (".task", read_task)))
    config = exam.read_config(words[2], exam.with_agent(command == "run"))
    with open(os.path.join(config["work"][0], "readers.lock"), "w", encoding="utf-8") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise exam.Stop(exam.BUSY, "another reader exam works in this folder") from None
        if changes_wanted:
            plant(words[0], items, config, words[3], words[4], out)
        elif command == "check":
            check(words[0], items, config, out)
        else:
            run(words[0], items, digest, config, pathlib.Path(words[3]), pathlib.Path(words[4]), out)


def main(arguments, out=sys.stdout):
    wanted = {"digest": 1, "plant": 5, "check": 3, "run": 5, "report": 2}
    if not arguments or wanted.get(arguments[0]) != len(arguments) - 1:
        sys.stderr.write(__doc__)
        return exam.USAGE
    try:
        work(arguments[0], arguments[1:], out)
    except exam.Stop as stop:
        sys.stderr.write("readers: %s\n" % stop)
        return stop.code
    except OSError as error:
        sys.stderr.write("readers: a file cannot be read or written: %s\n" % error.strerror)
        return exam.SOURCE
    return exam.DONE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
