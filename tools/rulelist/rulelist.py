#!/usr/bin/env python3
"""rulelist.py [--root DIR] show [APP...] | check BASE: which agreed rules of an app are really checked?

Reads apps/NAME/rules/rules.tsv (its form: lib/sim/apprules/README.md), the tables of `apprules_rule` in the C files
beside it and the names of the tests below that folder. `check` also compares with the lists of the commit BASE, so that
no rule gets lost and no sentence changes under its old number. It writes no file.

Exit 0: nothing was found, or no app has a list; then it says that it judged nothing.
Exit 1: findings, one line each: `<finding> <file>:<line>: <detail>`; without `:<line>` when no single line is meant.
Exit 2: an input that cannot be read or understood, a bad base commit or bad usage. It never passes then.
"""

import argparse
import collections
import os
import re
import subprocess
import sys

EXIT_CLEAN, EXIT_FINDINGS, EXIT_ERROR = 0, 1, 2
APPS = "apps"
LIST_PATH = re.compile(r"apps/([^/]+)/rules/rules\.tsv")
SKIPPED = ("buck-out", "__pycache__")
CHECKED, NOT_CHECKED, ENDED = "checked", "not checked", "ended"
LIST_IS_WRONG = "not checked, the list is wrong"
PART = re.compile(r"[a-z][a-z0-9_]*(?:\.[a-z][a-z0-9_]*)*")
NUMBER = re.compile(r"[1-9][0-9]{0,2}")
CONTROL = re.compile("[\x00-\x1f\x7f]")
MOST_PART_BYTES = 64
MOST_LIVE_RULES = 64
TOKEN = re.compile(r"""(?P<space>\s+|//[^\n]*|/\*.*?\*/)|(?P<text>"(?:[^"\\\n]|\\.)*")|(?P<sign>'(?:[^'\\\n]|\\.)+')"""
                   r"""|(?P<word>[A-Za-z_]\w*)|(?P<number>[0-9][\w.]*)|(?P<mark>.)""", re.DOTALL)
OPENING, CLOSING = "([{", ")]}"
RULE_TYPE = "apprules_rule"
BRACKETS = tuple(OPENING)
VALUE_ENDS = (",", ";", *CLOSING)
NAME_ENDS = (*VALUE_ENDS, "=", "{", RULE_TYPE)
KNOWN_FIELDS = frozenset(("part", "number", "sentence", "check", "check_end", "memory_bytes"))
MEMORY_OPS = frozenset(("+", "-", "*", "/"))
CAST_TYPE = re.compile(r"u?int(?:8|16|32|64)_t|size_t|unsigned|int|long")

Finding = collections.namedtuple("Finding", "name where detail")
Rule = collections.namedtuple("Rule", "part number state sentence line")
Row = collections.namedtuple("Row", "part number function where")
Case = collections.namedtuple("Case", "name where")
Token = collections.namedtuple("Token", "kind text line")
App = collections.namedtuple("App", "name rules rows cases findings")


class InputError(Exception):
    """Something could not be read or understood, so nothing may be called good."""


def list_path(name):
    return f"{APPS}/{name}/rules/rules.tsv"


def called(rule):
    return f"{rule.part} R{rule.number}"


def refuse_link(root, path):
    if os.path.islink(os.path.join(root, path)):
        raise InputError(f"{path} is a link")


def read_bytes(root, path):
    refuse_link(root, path)
    try:
        with open(os.path.join(root, path), "rb") as handle:
            return handle.read()
    except OSError as error:
        raise InputError(f"cannot read {path}: {error.strerror}") from error


def fault_of(part, number, state, sentence):
    """Why these four fields are no rule; an empty text when they are one."""
    if not PART.fullmatch(part) or len(part) > MOST_PART_BYTES:
        return "the part is no name of a design"
    if not NUMBER.fullmatch(number):
        return "the number is not 1 to 999 without zeros in front"
    if state not in (CHECKED, NOT_CHECKED, ENDED):
        return "the state is not 'checked', 'not checked' or 'ended'"
    if not sentence or CONTROL.search(sentence) or sentence.strip(" ") != sentence:
        return "the sentence is empty, has a control character or a space at an end"
    return ""


def read_rule(line, place):
    """One line of a list as (rule, fault); one of the two is empty."""
    fields = line.split(b"\t")
    if len(fields) != 4:
        return None, f"four fields with one tab between them are needed, here are {len(fields)}"
    try:
        part, number, state, sentence = [field.decode("utf-8") for field in fields]
    except UnicodeDecodeError:
        return None, "this is not UTF-8"
    fault = fault_of(part, number, state, sentence)
    return (None, fault) if fault else (Rule(part, int(number), state, sentence, place), "")


def read_list(data, path):
    """The rules of a list and what is wrong with its form. A line with a fault gives no rule."""
    lines = data.split(b"\n")
    findings, rules = [], []
    if lines.pop() != b"":
        return [], [Finding("list-form", f"{path}:{len(lines) + 1}", "the last line has no line feed")]
    for place, line in enumerate(lines, start=1):
        rule, fault = read_rule(line, place)
        if fault:
            findings.append(Finding("list-form", f"{path}:{place}", fault))
            continue
        if any((rule.part, rule.number) == (other.part, other.number) for other in rules):
            findings.append(Finding("number-used-twice", f"{path}:{place}", f"{called(rule)} stands here again"))
        rules.append(rule)
    live = sum(rule.state != ENDED for rule in rules)
    if live > MOST_LIVE_RULES:
        findings.append(Finding("too-many-rules", path, f"{live} rules are not ended, at most {MOST_LIVE_RULES} fit"))
    return rules, findings


def tokens_of(root, path):
    try:
        text = read_bytes(root, path).decode("utf-8")
    except UnicodeDecodeError as error:
        raise InputError(f"{path} is not UTF-8") from error
    found, line = [], 1
    for match in TOKEN.finditer(text):
        if match.lastgroup != "space":
            found.append(Token(match.lastgroup, match.group(), line))
        line += match.group().count("\n")
    return found


def texts(tokens, start, count):
    return [token.text for token in tokens[start:start + count]]


def closing(tokens, start, path):
    """The place of the bracket that closes the one at `start`."""
    depth = 0
    for place in range(start, len(tokens)):
        if tokens[place].kind == "mark" and tokens[place].text in OPENING:
            depth += 1
        if tokens[place].kind == "mark" and tokens[place].text in CLOSING:
            depth -= 1
            if depth == 0:
                return place
    raise InputError(f"{path}:{tokens[start].line}: this bracket is never closed")


def split_fields(body):
    """The tokens of `{ .part = "a", .number = 1 }` cut at the commas that stand in no inner bracket."""
    fields, depth = [[]], 0
    for token in body:
        if token.kind == "mark":
            depth += (token.text in OPENING) - (token.text in CLOSING)
        if token.kind == "mark" and token.text == "," and depth == 0:
            fields.append([])
        else:
            fields[-1].append(token)
    return [field for field in fields if field]


def sizeof_end(tokens, place, where):
    """The place behind `sizeof NAME` or `sizeof(...)`; `place` is that of the word sizeof."""
    if texts(tokens, place + 1, 1) == ["("]:
        last = closing(tokens, place + 1, where)
        if last > place + 2:
            return last + 1
    elif place + 1 < len(tokens) and tokens[place + 1].kind == "word":
        return place + 2
    raise InputError(f"{where}: the memory_bytes of this row cannot be read")


def operand_end(tokens, place, where):
    """The place behind one number, name, sizeof or bracket, also with a cast to a whole number before it."""
    kind, text = tokens[place][:2] if place < len(tokens) else ("", "")
    if text == "sizeof":
        return sizeof_end(tokens, place, where)
    if kind in ("word", "number"):
        return place + 1
    if text == "(":
        last = closing(tokens, place, where)
        inner = tokens[place + 1:last]
        if inner and all(CAST_TYPE.fullmatch(token.text) for token in inner):
            return operand_end(tokens, last + 1, where)
        check_memory_bytes(inner, where)
        return last + 1
    raise InputError(f"{where}: the memory_bytes of this row cannot be read")


def check_memory_bytes(tokens, where):
    """Operands with + - * / between them. A word behind a complete value could hide a field, so it is an error."""
    place = operand_end(tokens, 0, where)
    while place < len(tokens):
        if tokens[place].text not in MEMORY_OPS:
            raise InputError(f"{where}: the memory_bytes of this row cannot be read")
        place = operand_end(tokens, place + 1, where)


def named_fields(body, where):
    found = {}
    for field in split_fields(body):
        if len(field) < 4 or field[0].text != "." or field[2].text != "=":
            raise InputError(f"{where}: a field of this row has no name")
        name = field[1].text
        if name not in KNOWN_FIELDS:
            raise InputError(f"{where}: unknown field .{name} in this row")
        if name in found:
            raise InputError(f"{where}: field .{name} stands twice in this row")
        found[name] = field[3:]
    return found


def read_row(body, where):
    """One row of a table in C. What it cannot read for sure is an error and never a guess."""
    fields = named_fields(body, where)
    part, number, check = [fields.get(name, []) for name in ("part", "number", "check")]
    sentence, check_end, memory_bytes = [fields.get(name, []) for name in ("sentence", "check_end", "memory_bytes")]
    if not part or any(token.kind != "text" for token in part):
        raise InputError(f"{where}: the part of this row must be a plain text")
    if len(number) != 1 or not NUMBER.fullmatch(number[0].text.rstrip("uU")):
        raise InputError(f"{where}: the number of this row must be plain digits, 1 to 999")
    if check and (len(check) != 1 or check[0].kind != "word"):
        raise InputError(f"{where}: the check of this row must be the name of a function")
    if sentence and any(token.kind != "text" for token in sentence):
        raise InputError(f"{where}: the sentence of this row must be a plain text")
    if check_end and (len(check_end) != 1 or check_end[0].kind != "word"):
        raise InputError(f"{where}: the check_end of this row must be the name of a function")
    if memory_bytes:
        check_memory_bytes(memory_bytes, where)
    function = check[0].text if check and check[0].text != "NULL" else ""
    return Row("".join(token.text[1:-1] for token in part), int(number[0].text.rstrip("uU")), function, where)


def rows_between(tokens, start, end, path):
    """The rows of one table: `{ ... }` or `[PLACE] = { ... }`, with commas between them."""
    for token in tokens[start:end]:
        if token.kind == "mark" and token.text == "#":
            raise InputError(f"{path}:{token.line}: preprocessor directive inside table")
    rows, place = [], start
    while place < end:
        if tokens[place].text == "[":
            back = closing(tokens, place, path)
            if back + 2 >= end or tokens[back + 1].text != "=":
                raise InputError(f"{path}:{tokens[place].line}: this row of the table cannot be read")
            place = back + 2
        if tokens[place].text != "{":
            raise InputError(f"{path}:{tokens[place].line}: this row of the table cannot be read")
        last = closing(tokens, place, path)
        rows.append(read_row(tokens[place + 1:last], f"{path}:{tokens[place].line}"))
        place = last + 2 if tokens[last + 1].text == "," else last + 1
    return rows


def value_end(tokens, place, path):
    """The place of the comma, the semicolon or the closing bracket behind the value that begins at `place`."""
    while place < len(tokens) and tokens[place].text not in VALUE_ENDS:
        place = closing(tokens, place, path) + 1 if tokens[place].text in BRACKETS else place + 1
    return place


def declared_name(tokens, place, path):
    """One declared name with the words around it, each bracket as its opening sign, and the place behind it."""
    outer = []
    while place < len(tokens) and tokens[place].text not in NAME_ENDS:
        outer.append(tokens[place].text)
        place = closing(tokens, place, path) + 1 if tokens[place].text in BRACKETS else place + 1
    return outer, place


def has_table(outer, after, where):
    """Whether rows follow as `NAME[...] = {`. Rows in any other form are an error; a pointer has none of its own."""
    if "*" in outer:
        return False
    is_array, is_plain = "[" in outer, outer[-1:] == ["["]
    if is_array and is_plain and after == ["=", "{"]:
        return True
    is_literal = set(outer) <= {"const", "["} and after == [")", "{"]
    if is_literal or after == ["=", "{"] or (is_array and (not is_plain or after[:1] == ["="])):
        raise InputError(f"{where}: rows are read only from {RULE_TYPE} NAME[...] = {{ ... }}")
    return False


def tables_behind(tokens, place, path):
    """The place of the `{` of every table that is declared with the type before `place`."""
    found, where = [], f"{path}:{tokens[place - 1].line}"
    while True:
        outer, place = declared_name(tokens, place, path)
        if has_table(outer, texts(tokens, place, 2), where):
            found.append(place + 1)
        if texts(tokens, place, 1) == ["="]:
            place = value_end(tokens, place, path)
        if texts(tokens, place, 1) != [","]:
            return found
        place += 1


def rows_of(tokens, path):
    """Every row of every `apprules_rule NAME[...] = { ... }` of one file."""
    rows = []
    for place, token in enumerate(tokens):
        if token.text == RULE_TYPE:
            for first in tables_behind(tokens, place + 1, path):
                rows += rows_between(tokens, first + 1, closing(tokens, first, path), path)
    return rows


def cases_of(tokens, path):
    """The names of the tests in every CTEST_SUITE of one file: the texts that follow a `{`."""
    found = []
    for place, token in enumerate(tokens):
        if token.text != "CTEST_SUITE" or texts(tokens, place + 1, 1) != ["("]:
            continue
        for inner in range(place + 2, closing(tokens, place + 1, path)):
            if tokens[inner - 1].text == "{" and tokens[inner].kind == "text":
                found.append(Case(tokens[inner].text[1:-1], f"{path}:{tokens[inner].line}"))
    return found


def walk_error(error):
    raise InputError(f"cannot look into a folder: {error.strerror}")


def files_below(root, folder):
    """Every file below a folder, sorted, without links, hidden names and build output."""
    found = []
    for directory, folders, names in os.walk(os.path.join(root, folder), onerror=walk_error):
        folders[:] = sorted(name for name in folders if not name.startswith(".") and name not in SKIPPED)
        for name in sorted(names):
            if not os.path.islink(os.path.join(directory, name)):
                found.append(os.path.relpath(os.path.join(directory, name), root))
    return found


def read_app(root, name):
    path = list_path(name)
    rules, findings = read_list(read_bytes(root, path), path)
    rows, cases = [], []
    for file in files_below(root, os.path.dirname(path)):
        if not file.endswith((".c", ".h")):
            continue
        if "tests" in file.split("/")[3:-1]:
            cases += cases_of(tokens_of(root, file), file)
        else:
            rows += rows_of(tokens_of(root, file), file)
    return App(name, rules, rows, cases, findings)


def app_names(root):
    refuse_link(root, APPS)
    folder = os.path.join(root, APPS)
    if not os.path.isdir(folder):
        return []
    return sorted(entry.name for entry in os.scandir(folder)
                  if entry.is_dir(follow_symlinks=False) and not entry.name.startswith("."))


def misplaced_lists(root):
    """A list at any other place below apps would never be judged, so it is a finding."""
    if not os.path.isdir(os.path.join(root, APPS)):
        return []
    return [Finding("list-misplaced", path, "a list stands only at apps/NAME/rules/rules.tsv")
            for path in files_below(root, APPS)
            if path.endswith("/rules/rules.tsv") and not LIST_PATH.fullmatch(path)]


def owners_of(case, rules):
    """The rules whose number the name of a test begins with: r1_... or shop_orders_r1_..."""
    found = []
    for rule in rules:
        short = f"r{rule.number}_"
        if case.name.startswith((short, f"{rule.part.replace('.', '_')}_{short}")):
            found.append(rule)
    return found


def cases_by_rule(app):
    """For each rule its tests; a test that fits more than one rule belongs to none and is a finding."""
    found, findings = collections.defaultdict(list), []
    for case in app.cases:
        owners = owners_of(case, app.rules)
        if len(owners) == 1:
            found[(owners[0].part, owners[0].number)].append(case.name)
        elif owners:
            findings.append(Finding("test-of-two-parts", case.where, f"{case.name} could be the test of "
                                    + " and of ".join(called(rule) for rule in owners)
                                    + "; let its name begin with the part, dots as _"))
    return found, findings


def functions_of(app):
    return {(row.part, row.number) for row in app.rows if row.function}


def row_fault(row, rule, seen):
    """What is wrong between one row of the table in C and the list, as (finding, detail)."""
    if seen:
        return "table-row-twice", "stands in the tables twice"
    if rule is None:
        return "rule-not-in-list", "stands in the table, but not in the list"
    if rule.state == ENDED:
        return "check-of-ended-rule", "is ended in the list, but still stands in the table"
    if rule.state == NOT_CHECKED and row.function:
        return "check-not-said", f"has the check {row.function}, but the list says 'not checked'"
    return "", ""


def judge_table(app):
    listed = {(rule.part, rule.number): rule for rule in app.rules}
    findings, seen = [], set()
    for row in app.rows:
        key = (row.part, row.number)
        name, detail = row_fault(row, listed.get(key), key in seen)
        seen.add(key)
        if name:
            findings.append(Finding(name, row.where, f"{called(row)} {detail}"))
    return findings


def judge_checked(app, cases):
    """A rule that says `checked` has a function in the table and a test with its number."""
    functions, findings = functions_of(app), []
    for rule in app.rules:
        where, key = f"{list_path(app.name)}:{rule.line}", (rule.part, rule.number)
        if rule.state == CHECKED and key not in functions:
            findings.append(Finding("check-missing", where, f"{called(rule)} says 'checked', no table has its check"))
        if rule.state == CHECKED and not cases[key]:
            findings.append(Finding("test-missing", where, f"{called(rule)} says 'checked', no test begins with it"))
    return findings


def judge_app(app):
    if app.findings:
        return app.findings
    cases, findings = cases_by_rule(app)
    return judge_checked(app, cases) + judge_table(app) + findings


def git_output(root, arguments):
    try:
        result = subprocess.run(["git", "-C", root] + arguments, capture_output=True, check=False)
    except OSError as error:
        raise InputError(f"cannot run git: {error.strerror}") from error
    if result.returncode != 0:
        message = result.stderr.decode("utf-8", "replace").strip()
        raise InputError(f"git {arguments[0]} failed: {message or 'exit ' + str(result.returncode)}")
    return result.stdout


def base_lists(root, base):
    """{name of the app: the rules of its list in the commit `base`}."""
    revision = git_output(root, ["rev-parse", "--verify", "--quiet", "--end-of-options", base + "^{commit}"])
    commit = revision.decode("ascii").strip()
    found = {}
    for item in git_output(root, ["ls-tree", "-r", "-z", commit, "--", f"{APPS}/"]).split(b"\0"):
        if not item:
            continue
        meta, sep, raw_path = item.partition(b"\t")
        if not sep:
            raise InputError(f"cannot read ls-tree entry for {base}")
        mode = meta.split(b" ", 1)[0]
        path = raw_path.decode("utf-8", "surrogateescape")
        match = LIST_PATH.fullmatch(path)
        if not match:
            continue
        if mode == b"120000":
            raise InputError(f"{base}:{path} is a link")
        if mode not in (b"100644", b"100755"):
            raise InputError(f"{base}:{path} is not a regular file")
        rules, findings = read_list(git_output(root, ["cat-file", "blob", f"{commit}:{path}"]), path)
        if findings:
            first = findings[0]
            raise InputError(f"{base}:{first.where}: {first.detail}")
        found[match.group(1)] = rules
    return found


def judge_growth(name, before, now):
    """Every rule of the base commit is still there with the same sentence."""
    listed, findings = {(rule.part, rule.number): rule for rule in now}, []
    for old in before:
        rule = listed.get((old.part, old.number))
        if rule is None:
            findings.append(Finding("rule-gone", list_path(name), f"{called(old)} stood here; a rule that is given up "
                                    "stays as 'ended'"))
        elif rule.sentence != old.sentence:
            findings.append(Finding("sentence-changed", f"{list_path(name)}:{rule.line}", f"{called(rule)} has another "
                                    "sentence than before; a changed rule needs a new number"))
    return findings


def judge_base(root, base, apps):
    """Findings and notes against the base commit. An app whose list cannot be read is not compared."""
    findings, notes = [], []
    known = {app.name: app for app in apps}
    for name, before in sorted(base_lists(root, base).items()):
        if name in known:
            findings += [] if known[name].findings else judge_growth(name, before, known[name].rules)
        elif os.path.isdir(os.path.join(root, APPS, name)):
            findings += judge_growth(name, before, [])
        else:
            notes.append(f"{APPS}/{name} is gone, and with it a list of {len(before)} rules")
    return findings, notes


def apps_with_list(root):
    names = app_names(root)
    for name in names:
        refuse_link(root, os.path.dirname(list_path(name)))
    return [name for name in names if os.path.lexists(os.path.join(root, list_path(name)))]


def without_list(root):
    left = sorted(set(app_names(root)) - set(apps_with_list(root)))
    return [f"without a list: {', '.join(left)}"] if left else []


def summary(lists, states):
    if not states:
        return "nothing judged, no app has a rule in a list"
    count = collections.Counter(states)
    unchecked = len(states) - count[CHECKED] - count[ENDED]
    return (f"lists {lists}, rules {len(states)}: {count[CHECKED]} checked, {unchecked} not checked, "
            f"{count[ENDED]} ended")


def run_check(root, base, out):
    apps = [read_app(root, name) for name in apps_with_list(root)]
    findings = misplaced_lists(root)
    for app in apps:
        findings += judge_app(app)
    grown, notes = judge_base(root, base, apps)
    findings += grown
    for finding in findings:
        print(f"{finding.name} {finding.where}: {finding.detail}", file=out)
    for note in without_list(root) + notes:
        print(f"rulelist check: {note}", file=out)
    states = [rule.state for app in apps for rule in app.rules]
    print(f"rulelist check: {summary(len(apps), states)}; findings {len(findings)}", file=out)
    return EXIT_FINDINGS if findings else EXIT_CLEAN


def shown_state(app, rule, cases):
    """What a person may believe: `checked` only with a function and a test."""
    key = (rule.part, rule.number)
    if rule.state == CHECKED and (key not in functions_of(app) or not cases[key]):
        return LIST_IS_WRONG
    return rule.state


def shown_app(app):
    cases, _ = cases_by_rule(app)
    return [(rule.part, f"R{rule.number}", rule.sentence, shown_state(app, rule, cases),
             ", ".join(cases[(rule.part, rule.number)]) or "-") for rule in app.rules]


def print_table(name, lines, out):
    print(f"{APPS}/{name}", file=out)
    widths = [max(len(line[column]) for line in lines) for column in range(4)] if lines else []
    for line in lines:
        padded = [line[column].ljust(widths[column]) for column in range(4)]
        print("  " + "  ".join(padded + [line[4]]), file=out)


def run_show(root, wanted, out):
    names = apps_with_list(root)
    for name in wanted:
        if name not in names:
            raise InputError(f"{list_path(name)} is not there")
    apps = [read_app(root, name) for name in (wanted or names)]
    faults = [finding for app in apps for finding in app.findings]
    for finding in faults:
        print(f"{finding.name} {finding.where}: {finding.detail}", file=out)
    if faults:
        return EXIT_FINDINGS
    states = []
    for app in apps:
        lines = shown_app(app)
        states += [line[3] for line in lines]
        print_table(app.name, lines, out)
    for note in [] if wanted else without_list(root):
        print(f"rulelist show: {note}", file=out)
    print(f"rulelist show: {summary(len(apps), states)}", file=out)
    return EXIT_CLEAN


def arguments(argv):
    parser = argparse.ArgumentParser(prog="rulelist.py", description="Which agreed rules of an app are really checked?")
    parser.add_argument("--root", default=".", help="the repository tree to look at (default: .)")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("show", help="one table for each app").add_argument("apps", nargs="*", metavar="APP")
    commands.add_parser("check", help="red when a list says more than is there").add_argument("base")
    return parser.parse_args(argv)


def main(argv, out):
    options = arguments(argv)
    try:
        if not os.path.isdir(options.root):
            raise InputError(f"{options.root} is no folder")
        if options.command == "show":
            return run_show(options.root, options.apps, out)
        return run_check(options.root, options.base, out)
    except InputError as error:
        print(f"rulelist {options.command}: error: {' '.join(str(error).split())}", file=sys.stderr)
        return EXIT_ERROR


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", errors="backslashreplace")
    sys.exit(main(sys.argv[1:], sys.stdout))
