"""Invented questions and checks, day files with the form of tools/checkrows, and a second computation without any SQL."""

import collections
import contextlib
import hashlib
import io
import os
import pathlib
import random
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    UV = os.environ.get("LAKE_UV") or "uv"
    os.execvp(UV, [UV, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B", os.path.abspath(sys.argv[0])] + sys.argv[1:])

os.environ["TZ"] = "UTC"
time.tzset()

import checks

MINUTE, HOUR, DAY = 60000, 3600000, 86400000
NOW = 20600 * DAY
PROJECT = "shop"
BOX = "lib/ds/box:box_test"
LINE = "lib/fmt/line:line_test"
VERSION = "ab" * 32
KEY = "cd" * 32
FIELDS = checks.NUMBERS + ("corner", "series")

Asked = collections.namedtuple("Asked", "at run place changed lines project tree")


def ran(name=BOX, said="green", key=KEY, version=VERSION, cpu="10", wait="20", corner="2", why="always"):
    red = said == "red"
    return (name, version, key if red else "-", cpu, wait, corner, "1" if red else "0", said, why)


def asked(at, *lines, run="r1", place="edit", changed="product", project=PROJECT, tree=None):
    """One question at `at` milliseconds after midnight of day 20600."""
    return Asked(NOW + at, run, place, changed, lines, project, tree or "%064x" % (at + 1))


def block(question):
    fields = (question.tree, "-", "-", "e1", question.run, "-", str(len(question.lines)), "0", question.project, "-", question.place, question.changed,
              str(question.at), "-")
    lines = ["\t".join(("question", *fields))] + ["\t".join(("check", *line)) for line in sorted(question.lines)]
    return "\n".join(lines) + "\nend\t%d\tcomplete\n" % len(question.lines)


def list_line(name, version=VERSION, state="always", project=PROJECT):
    number = hashlib.sha256(f"{project}:{name}".encode()).hexdigest()[:16]
    return "\t".join(("check", number, name, "none", "test", state, "-", "-", version[:16]))


def invented(seed, count):
    """Questions of 12 runs with 40 checks, every word a check can say, and times that are often more than a day apart."""
    dice, at, questions = random.Random(seed), 0, []
    names = ["lib/ds/n%d:n%d_test" % (number, number) for number in range(40)]
    words = ("green", "red", "left out", "machine failed", "did not build", "nothing to judge")
    for _ in range(count):
        at += dice.choice((1, MINUTE, HOUR, 5 * HOUR))
        lines = [ran(name, dice.choices(words, (60, 20, 8, 4, 4, 4))[0], dice.choice((KEY, "ef" * 32)), cpu=dice.choice(("-", "0", "7")),
                     wait=dice.choice(("-", "0", "1500"))) for name in names if dice.random() < 0.7]
        changed = dice.choice(("product", "test", "nothing", "-", "build file", "test,exception", "nothing", "other"))
        place = dice.choice(("edit", "edit", "before good", "after landing", "trial of old code"))
        questions.append(asked(at, *lines, run="r%d" % dice.randrange(12), changed=changed, place=place))
    return questions


def end_of(changed):
    if "product" in changed:
        return "catches"
    if "-" in changed:
        return None
    if changed & {"test", "check or policy", "exception"}:
        return "false_alarms"
    return "unsteady" if changed == {"nothing"} else None


def causes_of(questions):
    """((the red line, its day), end) of each cause. `questions` are all of one project, in the order of their times."""
    newest, stories = questions[-1].at, collections.defaultdict(list)
    for question in questions:
        if question.place != "trial of old code":
            stories[question.run].append((question, {line[0]: line for line in question.lines}))
    for story, name in ((story, name) for story in stories.values() for name in sorted({name for _, lines in story for name in lines})):
        open_reds, last_red, changed = {}, 0, {}
        for question, lines in story:
            for cause in open_reds:
                changed[cause] |= set(question.changed.split(","))
            line = lines.get(name, ("",) * 9)
            if open_reds and line[7] in ("red", "green") and question.at > last_red + DAY:
                yield from ((row, "given_up") for row in open_reds.values())
                open_reds, changed = {}, {}
            if line[7] == "red":
                last_red = question.at
                changed.setdefault(line[2], set())
                if not open_reds.get(line[2]):
                    open_reds[line[2]] = (line, question.at // DAY) if question.place in ("edit", "after landing") else None
            elif line[7] == "green":
                yield from ((row, end_of(changed[cause])) for cause, row in open_reds.items())
                open_reds, changed = {}, {}
        yield from ((row, "given_up" if newest > last_red + DAY else None) for row in open_reds.values())


def plain_figures(questions):
    """{(name, version, corner): Counter}, counted one line after the other."""
    found, days = collections.defaultdict(collections.Counter), collections.defaultdict(list)
    for question in questions:
        for name, version, _, cpu, wait, corner, _, said, _ in question.lines if question.place in ("edit", "after landing") else ():
            row, place = found[name, version, 1 if corner == "-" else int(corner)], (name, version, 1 if corner == "-" else int(corner))
            row["left_out"] += said == "left out"
            row["not_run"] += said in ("did not build", "machine failed")
            if said in ("red", "green"):
                days[place].append(question.at // DAY)
                row["runs"] += 1
                for word, count, value in (("cpu_ms", "cpu_timed", cpu), ("wait_ms", "wait_timed", wait)):
                    row[count] += value != "-"
                    row[word] += 0 if value == "-" else max(1, int(value))
    for cause, end in causes_of(questions):
        if cause:
            place = cause[0][0], cause[0][1], 1 if cause[0][5] == "-" else int(cause[0][5])
            found[place]["reds"] += 1
            found[place][end or "open"] += 1
    for place, row in found.items():
        row["began"], row["last"] = min(days[place], default=0), max(days[place], default=0)
    return found


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.lake = self.home / "a lake"
        self.known(list_line(BOX), list_line(LINE))
        self.said = ""

    def call(self, *words):
        """(exit code, lines on standard output). `said` holds standard error."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = checks.main([str(self.lake), *map(str, words)])
        self.said = err.getvalue()
        return code, out.getvalue().splitlines()

    def known(self, *lines):
        (self.home / "list").write_text("stage\trecord\t2026-05-01\t-\ncorner\t1\t.\there\n" + "".join(line + "\n" for line in lines), encoding="utf-8")

    def day_files(self, questions):
        """The paths of the day files that hold these questions."""
        days = collections.defaultdict(list)
        for question in sorted(questions, key=lambda each: each.at):
            days[checks.checkrows.day_of(question.at)].append(question)
        paths = []
        for day, each in sorted(days.items()):
            paths.append(self.home / f"{day}.tsv")
            paths[-1].write_text(checks.checkrows.HEAD + "".join(map(block, each)), encoding="utf-8")
        return paths

    def store(self, *questions):
        code, _ = self.call("import", *self.day_files(questions))
        self.assertEqual(code, 0, self.said)

    def counts(self, *more, project=PROJECT):
        code, lines = self.call("counts", "--project", project, "--list", self.home / "list", *more)
        self.assertEqual(code, 0, self.said)
        return lines

    def missed(self, *more):
        code, lines = self.call("missed", "--project", PROJECT, *more)
        self.assertEqual(code, 0, self.said)
        return lines

    def figures(self, name=BOX):
        """{field: number} of the one line for this check."""
        number = checks.number_of(PROJECT, name)
        rows = [line.split("\t") for line in self.counts() if line.startswith(number)]
        self.assertEqual(len(rows), 1, rows)
        return dict(zip(FIELDS, map(int, rows[0][2:])))

    def ends(self, name=BOX):
        """(reds, catches, false alarms, unsteady, given up)"""
        found = self.figures(name)
        return tuple(found[word] for word in ("reds", "catches", "false_alarms", "unsteady", "given_up"))

    def taken(self, lines, command="counts", project=PROJECT):
        path = self.home / "taken"
        path.write_text("".join(line + "\n" for line in lines), encoding="utf-8")
        return self.counts("--taken", path, project=project) if command == "counts" else self.missed("--taken", path)
