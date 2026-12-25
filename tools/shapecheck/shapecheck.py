#!/usr/bin/env python3
"""shapecheck.py shape FILE... | compare REAL FAKE [--meant FILE] [--today DAY]: does a fake look like the real service?

`shape` reads recorded answers, one JSON object a line with the fields at, status, headers and body (README.md), and prints
their shape: paths, types, counts and lengths. No value of an answer is ever printed, not in an error either.
`compare` puts two shapes side by side and names every difference that the list of --meant does not explain.

Exit 0: the shape was printed; `compare` found nothing.
Exit 1: `compare` found a difference, a line of --meant that nobody needs, or nothing to compare.
Exit 2: a file that cannot be read or understood, named with its line, or bad usage. Nothing is printed on standard output.
"""

import argparse
import collections
import datetime
import json
import re
import sys

EXIT_SAME, EXIT_DIFFERENT, EXIT_ERROR = 0, 1, 2
MOST_NAMES = 40
MOST_DEPTH = 64
FEW_WORDS = 8
TEXTS_FOR_WORDS = 20
SLACK = {"text": 8, "number": 2, "array": 8}
TYPES = ("object", "array", "text", "number", "bool", "null")
ITEM, ANY = "[]", "*"
FIELDS = ("at", "status", "headers", "body")
FIELD_NAME = re.compile(r"[A-Za-z_@$][A-Za-z0-9_.:$-]{0,63}")
HEADER_NAME = re.compile(r"[a-z0-9-]{1,64}")
DAY = re.compile(r"[0-9]{4}-[0-9]{2}-[0-9]{2}")
TYPE_TEXT = re.compile(r"([a-z]+) ([0-9]+)(?: ([0-9]+)\.\.([0-9]+)| words ([0-9]+))?")
KINDS = ("missing", "invented", "type", "presence", "length")

Size = collections.namedtuple("Size", "count low high words")
Entry = collections.namedtuple("Entry", "seen of types")
Shape = collections.namedtuple("Shape", "answers first last status headers paths")
Difference = collections.namedtuple("Difference", "kind path detail")


class InputError(Exception):
    """A file cannot be read or understood. Its text names the place and never quotes what stands there."""


class Number(str):
    """A number as it is written, so that its digits can be counted."""


class Node:
    """What was seen at one path. The texts stay in memory only, and only while they are few."""

    def __init__(self):
        self.count = collections.Counter()
        self.low, self.high = {}, {}
        self.texts, self.names, self.item = set(), {}, None

    def measure(self, kind, low, high):
        self.low[kind] = min(low, self.low.get(kind, low))
        self.high[kind] = max(high, self.high.get(kind, high))

    def remember(self, texts):
        """More than FEW_WORDS different texts are never fixed words again."""
        if self.texts is not None and texts is not None:
            self.texts |= texts
        if self.texts is None or texts is None or len(self.texts) > FEW_WORDS:
            self.texts = None

    def add(self, value, depth, where):
        if depth > MOST_DEPTH:
            raise InputError(f"{where}: more than {MOST_DEPTH} levels")
        kind = kind_of(value)
        self.count[kind] += 1
        if kind == "text":
            self.measure(kind, len(value), len(value))
            self.remember({value})
        elif kind == "number":
            digits = sum(sign.isdigit() for sign in re.split("[eE]", value)[0])
            self.measure(kind, digits, digits)
        elif kind == "array":
            self.measure(kind, len(value), len(value))
            for one in value:
                self.item = self.item or Node()
                self.item.add(one, depth + 1, where)
        elif kind == "object":
            for name, one in value.items():
                self.names.setdefault(name, Node()).add(one, depth + 1, where)

    def join(self, other):
        self.count += other.count
        for kind in other.low:
            self.measure(kind, other.low[kind], other.high[kind])
        self.remember(other.texts)
        if other.item:
            self.item = self.item or Node()
            self.item.join(other.item)
        for name, node in other.names.items():
            self.names.setdefault(name, Node()).join(node)

    def hides_names(self):
        """Too many names at one place, or one that no field would have: then they may be names of people."""
        return len(self.names) > MOST_NAMES or any(not FIELD_NAME.fullmatch(name) for name in self.names)


def kind_of(value):
    if isinstance(value, Number):
        return "number"
    if value is None:
        return "null"
    return {bool: "bool", str: "text", list: "array", dict: "object"}[type(value)]


def refuse_constant(_):
    raise ValueError("no JSON")


def read_lines(path):
    """The lines of a file as text. A file whose last line does not end was cut."""
    try:
        with open(path, "rb") as handle:
            lines = handle.read().split(b"\n")
    except OSError as error:
        raise InputError(f"cannot read {path}: {error.strerror}") from error
    if lines.pop() != b"":
        raise InputError(f"{path}:{len(lines) + 1}: the file was cut, its last line does not end")
    found = []
    for place, line in enumerate(lines, start=1):
        try:
            found.append(line.decode("utf-8"))
        except UnicodeDecodeError as error:
            raise InputError(f"{path}:{place}: this is not UTF-8") from error
    return found


def read_day(text, where):
    try:
        return datetime.date.fromisoformat(text)
    except ValueError as error:
        raise InputError(f"{where}: this is no day") from error


def read_answer(line, where):
    """One recorded answer as a dictionary with checked fields."""
    try:
        answer = json.loads(line, parse_int=Number, parse_float=Number, parse_constant=refuse_constant)
    except (ValueError, RecursionError) as error:
        raise InputError(f"{where}: this is no JSON") from error
    if not isinstance(answer, dict) or not set(answer) <= set(FIELDS) or not {"at", "status"} <= set(answer):
        raise InputError(f"{where}: an answer has at, status, headers and body, and nothing else")
    if kind_of(answer["at"]) != "text" or not DAY.match(answer["at"]):
        raise InputError(f"{where}: at must begin with a day such as 2026-12-24")
    if kind_of(answer["status"]) != "number" or not re.fullmatch("[1-5][0-9][0-9]", answer["status"]):
        raise InputError(f"{where}: status must be 100 to 599")
    headers = answer.get("headers", {})
    if not isinstance(headers, dict) or not all(HEADER_NAME.fullmatch(name.lower()) for name in headers):
        raise InputError(f"{where}: headers must be an object, and each name letters, digits and -")
    return answer


def shape_of(files):
    status, headers, days, root = collections.Counter(), collections.Counter(), [], Node()
    for path in files:
        for place, line in enumerate(read_lines(path), start=1):
            where = f"{path}:{place}"
            answer = read_answer(line, where)
            days.append(read_day(answer["at"][:10], where))
            status[int(answer["status"])] += 1
            headers.update({name.lower() for name in answer.get("headers", {})})
            if "body" in answer:
                root.add(answer["body"], 1, where)
    paths = {}
    if root.count:
        flatten(root, (), len(days), paths)
    return Shape(len(days), min(days, default=None), max(days, default=None), dict(status), dict(headers), paths)


def sizes_of(node):
    found = {}
    for kind in TYPES:
        words = len(node.texts) if kind == "text" and node.texts and node.count[kind] >= TEXTS_FOR_WORDS else None
        low, high = (None, None) if words else (node.low.get(kind), node.high.get(kind))
        if node.count[kind]:
            found[kind] = Size(node.count[kind], low, high, words)
    return found


def flatten(node, path, parents, paths):
    """Writes the node and all below it into `paths`. `parents` is how often it could have been there."""
    seen = sum(node.count.values())
    paths[path] = Entry(seen, parents, sizes_of(node))
    if node.item:
        flatten(node.item, path + (ITEM,), sum(node.item.count.values()), paths)
    if node.hides_names():
        every = Node()
        for name in sorted(node.names):
            every.join(node.names[name])
        flatten(every, path + (ANY,), sum(every.count.values()), paths)
    else:
        for name in sorted(node.names):
            flatten(node.names[name], path + (name,), node.count["object"], paths)


def path_text(path):
    return "/" + "/".join(path)


def size_text(kind, size):
    if size.words is not None:
        return f"{kind} {size.count} words {size.words}"
    return f"{kind} {size.count}" + ("" if size.low is None else f" {size.low}..{size.high}")


def shape_text(shape):
    lines = ["shape\t1", f"answers\t{shape.answers}\t{shape.first or '-'}\t{shape.last or '-'}"]
    lines += [f"status\t{code}\t{shape.status[code]}" for code in sorted(shape.status)]
    lines += [f"header\t{name}\t{shape.headers[name]}" for name in sorted(shape.headers)]
    for path in sorted(shape.paths):
        entry = shape.paths[path]
        types = ", ".join(size_text(kind, entry.types[kind]) for kind in TYPES if kind in entry.types)
        lines.append(f"path\t{path_text(path)}\t{entry.seen}\t{entry.of}\t{types}")
    return "\n".join(lines + [f"end\t{len(lines) + 1}"]) + "\n"


def number_in(text, where):
    if not re.fullmatch("[0-9]{1,15}", text):
        raise InputError(f"{where}: a number was expected")
    return int(text)


def read_types(text, where):
    found = {}
    for part in text.split(", "):
        match = TYPE_TEXT.fullmatch(part)
        if not match or match.group(1) not in TYPES or match.group(1) in found:
            raise InputError(f"{where}: these are no types")
        kind = match.group(1)
        count, low, high, words = [None if item is None else number_in(item, where) for item in match.groups()[1:]]
        if kind in ("object", "bool", "null") and (low is not None or words is not None):
            raise InputError(f"{where}: these are no types")
        if kind in ("number", "array") and low is None:
            raise InputError(f"{where}: these are no types")
        if kind == "text" and low is None and words is None:
            raise InputError(f"{where}: these are no types")
        if low is not None and low > high:
            raise InputError(f"{where}: the shortest is longer than the longest")
        found[kind] = Size(count, low, high, words)
    return found


def read_shape_line(shape, words, where):
    if words[0] == "status" and len(words) == 3:
        code = number_in(words[1], where)
        if code in shape.status:
            raise InputError(f"{where}: this status stands here twice")
        shape.status[code] = number_in(words[2], where)
    elif words[0] == "header" and len(words) == 3:
        if words[1] in shape.headers:
            raise InputError(f"{where}: this header stands here twice")
        shape.headers[words[1]] = number_in(words[2], where)
    elif words[0] == "path" and len(words) == 5 and words[1].startswith("/"):
        path = tuple(part for part in words[1][1:].split("/") if part)
        if path in shape.paths:
            raise InputError(f"{where}: this path stands here twice")
        if not could_hold(path, shape.paths):
            raise InputError(f"{where}: no object or list above it holds this path")
        shape.paths[path] = Entry(number_in(words[2], where), number_in(words[3], where), read_types(words[4], where))
    else:
        raise InputError(f"{where}: this is no line of a shape")


def read_shape(path):
    lines = [line.split("\t") for line in read_lines(path)]
    if not lines or lines[0] != ["shape", "1"]:
        raise InputError(f"{path}:1: this is no shape of version 1")
    if len(lines) < 3 or lines[-1] != ["end", str(len(lines))]:
        raise InputError(f"{path}:{len(lines)}: the shape was cut, its last line is not 'end {len(lines)}'")
    if lines[1][0] != "answers" or len(lines[1]) != 4:
        raise InputError(f"{path}:2: the line of the answers is missing")
    answers = number_in(lines[1][1], f"{path}:2")
    first, last = [read_day(text, f"{path}:2") if answers else None for text in lines[1][2:]]
    shape = Shape(answers, first, last, {}, {}, {})
    for place, words in enumerate(lines[2:-1], start=3):
        read_shape_line(shape, words, f"{path}:{place}")
    return shape


def renamed(path, places):
    """The path with ANY for each name that stands at one of `places`."""
    found = ()
    for name in path:
        found += (ANY if found in places and name != ITEM else name,)
    return found


def places_of_any(paths):
    return {path[:place] for path in paths for place, name in enumerate(path) if name == ANY}


def join_sizes(one, two):
    if one is None or two is None:
        return one or two
    if one.low is None or two.low is None:
        return Size(one.count + two.count, None, None, None)
    return Size(one.count + two.count, min(one.low, two.low), max(one.high, two.high), None)


def join_entries(one, two):
    types = {kind: join_sizes(one.types.get(kind), two.types.get(kind)) for kind in TYPES
             if kind in one.types or kind in two.types}
    return Entry(one.seen + two.seen, one.of + two.of, types)


def with_any(paths, places):
    """The paths with their names hidden at `places`; what falls on one path is joined."""
    found = {}
    for path in sorted(paths):
        entry, name = paths[path], renamed(path, places)
        if name[-1:] == (ANY,):
            entry = entry._replace(of=entry.seen)
        found[name] = join_entries(found[name], entry) if name in found else entry
    for name in list(found):
        if name and name[-1] not in (ITEM, ANY) and any(name[:place] in places for place in range(len(name) - 1)):
            parent = found.get(name[:-1])
            if parent and "object" in parent.types:
                found[name] = found[name]._replace(of=parent.types["object"].count)
    return found


def aligned(real, fake):
    """Both sides with the same places hidden: 41 names on one side and 3 on the other are the same place."""
    places = set()
    while True:
        more = places_of_any(real) | places_of_any(fake)
        if more == places:
            return real, fake
        places = more
        real, fake = with_any(real, places), with_any(fake, places)


def could_hold(path, paths):
    """Whether `paths` has the object or list this path stands in. If the other side has not, the parent was named already."""
    if not path:
        return True
    parent = paths.get(path[:-1])
    return parent is not None and ("array" if path[-1] == ITEM else "object") in parent.types


def far_outside(one, two, kind):
    """The longest of one side is more than twice the longest of the other, and SLACK more."""
    if one.low is None or two.low is None:
        return False
    return max(one.high, two.high) > 2 * min(one.high, two.high) + SLACK[kind]


def compare_entry(path, real, fake):
    found, text = [], path_text(path)
    if set(real.types) != set(fake.types):
        sides = [" or ".join(kind for kind in TYPES if kind in side.types) for side in (real, fake)]
        found.append(Difference("type", text, f"the real one gives {sides[0]}, the fake {sides[1]}"))
    if (real.seen == real.of) != (fake.seen == fake.of):
        found.append(Difference("presence", text, f"the real one has it {real.seen} of {real.of} times, "
                                f"the fake {fake.seen} of {fake.of}"))
    for kind in SLACK:
        one, two = real.types.get(kind), fake.types.get(kind)
        if one and two and far_outside(one, two, kind):
            found.append(Difference("length", text, f"{kind}: the real one has {one.low} to {one.high}, "
                                    f"the fake {two.low} to {two.high}"))
    return found


def compare_names(real, fake, prefix):
    found = [(name, "missing", "the fake never gives it") for name in sorted(set(real) - set(fake))]
    if prefix == "header":
        found += [(name, "invented", "only the fake has it") for name in sorted(set(fake) - set(real))]
    return [Difference(kind, f"{prefix}:{name}", detail) for name, kind, detail in found]


def differences(real, fake):
    """Every difference, and how many paths both sides have."""
    left, right = aligned(real.paths, fake.paths)
    found = compare_names(real.status, fake.status, "status") + compare_names(real.headers, fake.headers, "header")
    for path in sorted(set(left) | set(right)):
        if path in left and path in right:
            found += compare_entry(path, left[path], right[path])
        elif path in left and could_hold(path, right):
            found.append(Difference("missing", path_text(path), "the fake never gives it"))
        elif path in right and could_hold(path, left):
            found.append(Difference("invented", path_text(path), "only the fake has it"))
    return found, len(set(left) & set(right))


def read_meant(path):
    """{(kind, path): (reason, line)} of the differences that somebody wants."""
    found = {}
    for place, line in enumerate(read_lines(path) if path else [], start=1):
        words = line.split("\t")
        if len(words) != 3 or words[0] not in KINDS or not words[2].strip():
            raise InputError(f"{path}:{place}: a kind, a path and a reason are needed, with one tab between them")
        if (words[0], words[1]) in found:
            raise InputError(f"{path}:{place}: this line stands here twice")
        found[(words[0], words[1])] = (words[2], place)
    return found


def age_text(shape, today):
    if not shape.answers:
        return "the real side has no answer"
    if shape.last > today:
        raise InputError("the real answers are from a day after today")
    return f"real answers from {shape.first} to {shape.last}, the newest is {(today - shape.last).days} days old"


def run_compare(options, out):
    real, fake, meant = read_shape(options.real), read_shape(options.fake), read_meant(options.meant)
    today = read_day(options.today, "--today") if options.today else datetime.datetime.now(datetime.UTC).date()
    age = age_text(real, today)
    found, common = differences(real, fake)
    lines = [f"{one.kind} {one.path}: {one.detail}" for one in found if (one.kind, one.path) not in meant]
    needed = {(one.kind, one.path) for one in found}
    lines += [f"stale {options.meant}:{place}: nobody needs this line any more"
              for key, (_, place) in meant.items() if key not in needed]
    if not real.answers or not fake.answers or not common:
        lines.append("nothing compared: one side has no answers, or the two have no path in common")
    for line in lines:
        print(line, file=out)
    print(f"shapecheck: {real.answers} real and {fake.answers} fake answers, {common} paths compared, "
          f"{len(lines)} findings, {len(needed & set(meant))} meant; {age}", file=out)
    return EXIT_DIFFERENT if lines else EXIT_SAME


def arguments(argv):
    parser = argparse.ArgumentParser(prog="shapecheck.py", description="Does a fake still look like the real service?")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("shape", help="print the shape of recorded answers").add_argument("files", nargs="+", metavar="FILE")
    compare = commands.add_parser("compare", help="name what differs between two shapes")
    compare.add_argument("real")
    compare.add_argument("fake")
    compare.add_argument("--meant", help="the differences that somebody wants: kind, path and reason, with tabs")
    compare.add_argument("--today", help="YYYY-MM-DD instead of the day of the clock, in UTC")
    return parser.parse_args(argv)


def main(argv, out):
    options = arguments(argv)
    try:
        if options.command == "shape":
            out.write(shape_text(shape_of(options.files)))
            return EXIT_SAME
        return run_compare(options, out)
    except InputError as error:
        print(f"shapecheck {options.command}: error: {error}", file=sys.stderr)
        return EXIT_ERROR


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main(sys.argv[1:], sys.stdout))
