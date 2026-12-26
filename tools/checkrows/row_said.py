"""What a run said, read from the files that our tools write. An exit code is never asked."""

import collections
import json
import re

from row_version import CHECK, HEX, digest

RED, GREEN, LEFT_OUT = "red", "green", "left out"
NOT_BUILT, FAILED, NOTHING = "did not build", "machine failed", "nothing to judge"
WORDS = (RED, NOT_BUILT, FAILED, LEFT_OUT, GREEN, NOTHING)
GATE_WORDS = {"red": RED, "green": GREEN, "nothing": NOTHING, "did_not_run": FAILED}

Said = collections.namedtuple("Said", "word findings")
Timed = collections.namedtuple("Timed", "said version cpu_ms wait_ms")


class Unreadable(Exception):
    """This file holds no result."""


def finding_key(rule, module, file, function):
    return digest("\t".join((rule, module, file, function)).encode())


def judged(findings):
    return Said(RED if findings else GREEN, collections.Counter(findings))


def failed():
    return Said(FAILED, collections.Counter())


def once(pairs):
    found = dict(pairs)
    if len(found) != len(pairs):
        raise Unreadable
    return found


def json_lines(text):
    try:
        rows = [json.loads(line, object_pairs_hook=once) for line in text.splitlines()]
    except (ValueError, RecursionError) as error:
        raise Unreadable from error
    if not rows or not all(isinstance(row, dict) for row in rows):
        raise Unreadable
    return rows


def is_count(value):
    return type(value) is int and value >= 0


def said_by_test(name, text):
    """results.jsonl: one line for each case, then the summary, whose numbers must fit."""
    try:
        *cases, last = json_lines(text)
        good = [case for case in cases if case.get("status") == "pass" and is_count(case.get("asserts")) and case["asserts"] > 0]
        red = [case for case in cases if case.get("status") == "fail"]
        names = [case.get("id") for case in cases]
        fits = last == {"summary": {"total": len(cases), "passed": len(good)}} and len(good) + len(red) == len(cases)
        if not cases or not fits or not all(isinstance(case, str) for case in names) or len(set(names)) != len(names):
            return failed()
    except Unreadable:
        return failed()
    return judged([finding_key("test", name, "", case["id"]) for case in red])


def said_by_random(name, text):
    """verdict: 'pass', or 'fail rc=N' with the exit code of the program that was fed."""
    if text == "pass\n":
        return judged([])
    code = re.fullmatch(r"fail (rc=[0-9]{1,3})\n", text)
    return judged([finding_key("random", name, "", code[1])]) if code else failed()


def gate_row(row):
    findings, times = row.get("findings"), (row.get("cpu_ms"), row.get("ms"))
    if not isinstance(row.get("check"), str) or not re.fullmatch("[a-z0-9-]{1,100}", row["check"]) or not HEX.fullmatch(str(row.get("version"))):
        raise Unreadable
    keys = [item.get("key") if isinstance(item, dict) else None for item in findings] if isinstance(findings, list) else [None]
    word = GATE_WORDS.get(str(row.get("said")), FAILED)
    fits = all(isinstance(key, str) and HEX.fullmatch(key) for key in keys) and all(map(is_count, times)) and bool(keys) == (word == RED)
    said = Said(word, collections.Counter(keys)) if fits else failed()
    return CHECK + row["check"], Timed(said, row["version"], *(str(time) if is_count(time) else "-" for time in times))


def said_by_gate(text):
    """{name: Timed} from the lines of the gate's quick run; Unreadable when one line is not."""
    return once([gate_row(row) for row in json_lines(text)])


FINDING = re.compile(r"([a-z0-9-]+) (\S+?)(?::[0-9]+)?: .*")
ENDED = re.compile(r"wave5-check: '(.*)' exited ([0-9]+)")
ALL_PASSED = re.compile(r"wave5-check: 7 of 7 checks passed against \S+")
SOME_FAILED = re.compile(r"wave5-check: ([1-7]) of 7 checks failed against \S+")
HOUSE = {
    "check:evlock-lint": (r"evlock lint: .*, ([0-9]+) findings", r"evlock lint: found no catalog sources; nothing checked", r".*/evlock\.py .* lint"),
    "check:evlock-check": (r"evlock check: .*, ([0-9]+) findings", r"evlock check: found no catalogs; nothing checked", r".*/evlock\.py .* check"),
    "check:evlock-grows": (r"evlock grows: .*, ([0-9]+) findings", r"evlock grows: .*; nothing compared", r".*/evlock\.py .* grows \S+"),
    "check:evborders": (r"evborders: .*; ([0-9]+) findings", None, r".*/evborders\.py .*"),
    "check:evlimits": (r"evlimits: .*; ([0-9]+) findings", None, r".*/evlimits\.py .*"),
    "check:debtcheck": (r"debtcheck: [0-9]+ finding\(s\) beyond the baseline credited as old debt, ([0-9]+) remaining",
                        r"debtcheck: no package touched against \S+, nothing to judge", r".*/debtcheck\.sh \S+"),
    "check:tagtypedefs": (r"tagtypedefs: [0-9]+ files, ([0-9]+) untagged, ([0-9]+) refused, ([0-9]+) pointer-or-array, [0-9]+ array typedefs", None,
                          r".*/tagtypedefs\.py .*"),
}
NO_DEBT = "debtcheck: no finding beyond the baseline"


def plain_keys(lines):
    """Findings as 'RULE FILE:LINE: words'. Notes, and array typedefs, which only inform, are none."""
    found = [FINDING.fullmatch(line) for line in lines if not line.startswith(("application '", "array-typedef "))]
    return [finding_key(match[1], "", match[2], "") for match in found if match]


def debt_keys(lines):
    """Findings as RULE, MODULE, FILE:LINE, FUNCTION, words with tabs. A credited one is printed a second time, behind 'credited'."""
    rows = [line.split("\t") for line in lines if "\t" in line and not line.startswith("count\t")]
    found = collections.Counter()
    for row in rows:
        credited = row[0] == "credited"
        rule, module, place, function = (row[1:] if credited else row)[:4] if len(row) > 4 else ("", "", "", "")
        found[finding_key(rule, module, re.sub(":[0-9]*$", "", place), function)] += -1 if credited else 1
    return list(found.elements())


def said_by_part(name, counts, lines, code):
    """One house rule: the number in its last line, its findings and its exit must all say the same."""
    if counts is None:
        return Said(NOTHING, collections.Counter()) if code == 0 else failed()
    keys = debt_keys(lines) if name == "check:debtcheck" else plain_keys(lines)
    count = sum(map(int, counts))
    return judged(keys) if count == len(keys) and code == (1 if count else 0) else failed()


def named_by(line):
    """(the rule whose last line this is, its numbers), or (None, None). None as numbers: there was nothing to judge."""
    for name, (summary, nothing, _) in HOUSE.items():
        counted = re.fullmatch(summary, line)
        if counted or (nothing and re.fullmatch(nothing, line)):
            return name, counted.groups() if counted else None
    return ("check:debtcheck", ()) if line == NO_DEBT else (None, None)


def codes_of(lines):
    """{name: exit code} of the rules that ended with another one than 0."""
    ended = [match for match in map(ENDED.fullmatch, lines) if match]
    return {name: int(match[2]) for match in ended for name, (_, _, call) in HOUSE.items() if re.fullmatch(call, match[1])}


def is_whole(last, wrong):
    some = SOME_FAILED.fullmatch(last)
    return int(some[1]) == wrong if some else wrong == 0 and ALL_PASSED.fullmatch(last) is not None


def said_by_house(text):
    """{name: Said} for the seven house rules, from all that tools/wave5-check.sh printed, both streams in one file."""
    lines = text.splitlines()
    parts, codes, pending = {}, codes_of(lines), []
    for line in lines:
        name, counts = named_by(line)
        if name and name not in parts:
            parts[name] = (counts, pending)
        pending = [] if name or ENDED.fullmatch(line) else [*pending, line]
    if not lines or not is_whole(lines[-1], len(codes)):
        return {name: failed() for name in HOUSE}
    return {name: said_by_part(name, *parts[name], codes.get(name, 0)) if name in parts else failed() for name in HOUSE}
