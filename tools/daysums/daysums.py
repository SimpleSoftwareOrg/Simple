"""daysums.py SETTINGS DAY [--send]: the figures of one closed local day, one line for each machine and each account.

DAY is a day like 2026-01-02, or yesterday. --send hands the lines to the command of the settings instead of printing them.
README.md has the settings and the columns. Exit codes: 0 done, 1 usage, 2 the settings are wrong, 3 a source is missing or damaged:
all lines are written and its figures are empty, 4 the day is not over, 6 a program failed for another reason and no line is written,
or the lines were not taken.
"""

import collections
import datetime
import os
import re
import subprocess
import sys
import tempfile
import time
import tomllib
import zoneinfo

DONE, USAGE, SETTINGS, SOURCE, OPEN, PROGRAM = 0, 1, 2, 3, 4, 6
HERE = os.path.dirname(os.path.abspath(__file__))
PRICES = os.path.join(HERE, os.pardir, "lake", "usage", "price", "prices.tsv")
MINUTE = 60000
HOUR = 60 * MINUTE
UTC_DAY = 24 * HOUR
OVERLAP_MS = 1000
UNITS_A_SECOND = 1000000
PPM_A_PERCENT = 10000
PROGRAM_SECONDS = 600
FIELDS = 59
PLACE = {"at_ms": 0, "span_ms": 1, "fold": 2, "cpu_size": 5, "cpu_ours": 6, "cpu_others": 7, "cpu_free": 8, "mem_size": 11, "mem_free": 14,
         "disk0_free_kib": 45, "disk1_free_kib": 52, "whole": 58}
PARTS = ("cpu_size", "cpu_ours", "cpu_others", "cpu_free")
NUMBER = re.compile(r"0|[1-9][0-9]{0,19}")
NAME = re.compile(r"[!-~]{1,32}")
DAY = re.compile(r"[0-9]{4}-[0-9]{2}-[0-9]{2}")
FILE = re.compile(r"hw1m-([0-9]{8})T[0-9]{9}\.csv")
TEXT = re.compile(r"[ -~]{0,64}")
WEEKLY = re.compile(r"seven_day(?:[_:][ -~]*)?|[ -~]+-weekly")
LIMIT_NUMBERS = ((3, 2**63), (4, 2**32), (5, 2**63))
REFUSED = {("usage-report", 2): "the prices or owners.tsv", ("usage-report", 3): "answers.tsv",
           ("usage-gaps", 2): "owners.tsv or limits.tsv", ("usage-gaps", 3): "answers.tsv"}

Settings = collections.namedtuple("Settings", "zone machines accounts state programs goals send")
Span = collections.namedtuple("Span", "day begin end")


class Stop(Exception):
    """The run ends here, with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class Missing(Exception):
    """One source cannot be used; the others go on."""


def is_numbered(rows, words):
    """Tables with exactly these words, each number and each name once."""
    if not isinstance(rows, list) or not all(isinstance(row, dict) and set(row) == {"number", "name", *words} for row in rows):
        return False
    good = all(type(row["number"]) is int and 0 < row["number"] < 2**63 and all(isinstance(row[word], str) for word in ("name", *words))
               and NAME.fullmatch(row["name"]) for row in rows)
    return good and all(len({row[word] for row in rows}) == len(rows) for word in ("number", "name"))


def read_settings(path):
    try:
        with open(path, "rb") as stream:
            data = tomllib.load(stream)
        zone = zoneinfo.ZoneInfo(data.pop("zone"))
    except (OSError, ValueError, KeyError, TypeError, zoneinfo.ZoneInfoNotFoundError):
        raise Stop(SETTINGS, "the settings cannot be read, or have no zone") from None
    data = {"machine": [], "account": [], "state": "", "programs": "", "goals": "", "send": []} | data
    texts = all(isinstance(data[word], str) for word in ("state", "programs", "goals"))
    if len(data) != 6 or not texts or not isinstance(data["send"], list) or not all(isinstance(word, str) for word in data["send"]):
        raise Stop(SETTINGS, "the settings have an unknown word or a wrong value")
    if not is_numbered(data["machine"], ["folder"]) or not is_numbered(data["account"], ["window"]):
        raise Stop(SETTINGS, "each machine needs number, name and folder, each account number, name and window, and no number or name twice")
    if not all(WEEKLY.fullmatch(row["window"]) for row in data["account"]):
        raise Stop(SETTINGS, "the window of an account is a weekly one, in printable ASCII without a tab")
    if data["account"] and not (data["state"] and data["programs"]):
        raise Stop(SETTINGS, "accounts need state and programs")
    return Settings(zone, data["machine"], data["account"], *(os.path.expanduser(data[word]) for word in ("state", "programs", "goals")), data["send"])


def span_of(text, zone, now_ms):
    """The day from midnight to midnight in this zone: 23, 24 or 25 hours."""
    try:
        today = datetime.datetime.fromtimestamp(now_ms / 1000, zone).date()
        day = today - datetime.timedelta(1) if text == "yesterday" else datetime.date.fromisoformat(DAY.fullmatch(text)[0])
        begin, end = (int(datetime.datetime.combine(date, datetime.time(), zone).timestamp()) * 1000 for date in (day, day + datetime.timedelta(1)))
    except (TypeError, ValueError, OverflowError):
        raise Stop(USAGE, "DAY is a day like 2026-01-02, or yesterday") from None
    if end > now_ms:
        raise Stop(OPEN, "the day is not over")
    return Span(day.isoformat(), begin, end)


def number(text):
    """None is not known."""
    if text == "":
        return None
    if not NUMBER.fullmatch(text):
        raise ValueError
    value = int(text)
    if value >= 2**64:
        raise ValueError
    return value


def meter_line(text):
    """The needed values of one line of hwmeter; None for the head line, a cut line and a damaged one."""
    fields = text.split(",")
    if len(fields) != FIELDS or fields[PLACE["whole"]] != "1":
        return None
    try:
        line = {name: fields[place] if name == "fold" else number(fields[place]) for name, place in PLACE.items()}
    except ValueError:
        return None
    return None if line["at_ms"] is None or line["span_ms"] is None else line


def meter_lines(folder, span):
    """The lines that ended inside of the day, in the order of their times."""
    first, last = (time.strftime("%Y%m%d", time.gmtime(at // 1000)) for at in (span.begin, span.end))
    lines = []
    try:
        for name in sorted(os.listdir(folder)):
            found = FILE.fullmatch(name)
            if found and first <= found[1] <= last:
                with open(os.path.join(folder, name), encoding="ascii", errors="replace") as stream:
                    lines += [meter_line(text[:-1]) for text in stream if text.endswith("\n")]
    except OSError:
        raise Missing("the lines of the machine cannot be read") from None
    return sorted((line for line in lines if line and span.begin <= line["at_ms"] < span.end), key=lambda line: line["at_ms"])


def known_minutes(lines):
    """The lines of the means in which all four parts are known. A line that lies inside of the one before is left out."""
    reached, known = 0, []
    for line in lines:
        if line["fold"] != "mean" or None in [line[name] for name in PARTS]:
            continue
        if line["at_ms"] - line["span_ms"] >= reached - OVERLAP_MS:
            known.append(line)
            reached = line["at_ms"]
    return known


def sums_of(known):
    """Seconds of one thread for each of the four parts. Hours without lines are in none of them."""
    if not known:
        return [None] * len(PARTS)
    return [sum(line[name] * line["span_ms"] for line in known) // UNITS_A_SECOND for name in PARTS]


def least(lines, name):
    return min((line[name] for line in lines if line["fold"] == "min" and line[name] is not None), default=None)


def memory_most(lines):
    used = [line["mem_size"] - line["mem_free"] for line in lines if line["fold"] == "min" and None not in (line["mem_size"], line["mem_free"])]
    return max(used, default=None)


def machine_figures(folder, span):
    """(missing minutes, the four sums, most memory, least free space of both disks)"""
    lines = meter_lines(folder, span)
    known = known_minutes(lines)
    missing = max(0, span.end - span.begin - sum(line["span_ms"] for line in known)) // MINUTE
    return [missing, *sums_of(known), memory_most(lines), least(lines, "disk0_free_kib"), least(lines, "disk1_free_kib")]


def read_rows(path, columns):
    """The lines of a table as lists. A missing file is a missing source, never an empty one."""
    try:
        with open(path, encoding="ascii") as stream:
            text = stream.read()
    except (OSError, UnicodeDecodeError):
        raise Missing("%s cannot be read" % os.path.basename(path)) from None
    rows = [line.split("\t") for line in text.split("\n")]
    if rows.pop() != [""] or not all(len(row) == columns for row in rows):
        raise Missing("%s is damaged" % os.path.basename(path))
    return rows


def is_limit(row):
    """The rules of `usage_limit` in tools/lake/usage/record."""
    try:
        numbers = all((number(row[place]) or 0) < most for place, most in LIMIT_NUMBERS)
    except ValueError:
        return False
    texts = all(TEXT.fullmatch(row[place]) for place in (0, 1, 2, 7))
    return numbers and texts and len(row[0]) <= 32 and row[2] != "" and row[3] != "" and row[6] in ("0", "1")


def limits_of(path):
    """The rows of limits.tsv, in the order of account, window and time. One wrong row spoils the table, as in usage-gaps."""
    rows = read_rows(path, 8)
    if not all(is_limit(row) for row in rows):
        raise Missing("limits.tsv is damaged")
    order = [(row[0], row[2], int(row[3])) for row in rows]
    if order != sorted(order):
        raise Missing("limits.tsv is not in order")
    return rows


def day_samples(rows, span):
    """The samples of one account and window: the last one of the hour before the day, then those of the day."""
    samples = [row for row in rows if row[4] != "" and int(row[3]) < span.end]
    before = [row for row in samples if span.begin - HOUR <= int(row[3]) < span.begin]
    return before[-1:] + [row for row in samples if int(row[3]) >= span.begin]


def missing_of(samples, span):
    """Minutes in stretches of more than an hour without a sample."""
    times = [span.begin] + [max(span.begin, int(row[3])) for row in samples] + [span.end]
    if samples and int(samples[0][3]) < span.begin:
        times[0] = times[1] = int(samples[0][3])
    gaps = [(max(span.begin, one), two) for one, two in zip(times, times[1:]) if two - one > HOUR]
    return sum(two - one for one, two in gaps) // MINUTE


def run_program(settings, name, arguments):
    """A table that the program refuses is a missing source; any other failure ends the run."""
    try:
        done = subprocess.run([os.path.join(settings.programs, name)] + arguments, stdin=subprocess.DEVNULL, capture_output=True,
                              timeout=PROGRAM_SECONDS, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(PROGRAM, "%s did not run to its end" % name) from None
    if (name, done.returncode) in REFUSED:
        raise Missing("%s cannot use %s" % (name, REFUSED[name, done.returncode]))
    if done.returncode != 0:
        raise Stop(PROGRAM, "%s ended with code %d" % (name, done.returncode))


def write_table(folder, name, lines):
    with open(os.path.join(folder, name), "w", encoding="ascii", newline="\n") as stream:
        stream.writelines(lines)


def answers_between(settings, folder, begin, end):
    """Copies the answers of this time and the owners into `folder`. Only counts and names of sessions are in them, no text."""
    try:
        with open(os.path.join(settings.state, "answers.tsv"), encoding="ascii") as stream:
            write_table(folder, "answers.tsv", (line for line in stream if line.endswith("\n") and begin <= int(line.split("\t")[2]) < end))
        if os.path.exists(os.path.join(settings.state, "owners.tsv")):
            with open(os.path.join(settings.state, "owners.tsv"), encoding="ascii") as stream:
                write_table(folder, "owners.tsv", stream)
    except (OSError, UnicodeDecodeError, IndexError, ValueError):
        raise Missing("answers.tsv or owners.tsv cannot be used") from None


def tokens_of(settings, span):
    """{account: its row of tokens.tsv}, made by usage-report from the answers of this day alone."""
    with tempfile.TemporaryDirectory(prefix="daysums-") as folder:
        answers_between(settings, folder, span.begin, span.end)
        run_program(settings, "usage-report", [folder, PRICES])
        return {row[1]: row for row in read_rows(os.path.join(folder, "tokens.tsv"), 12) if row[0] == "account"}


def gaps_of(settings, span, samples):
    """{(account, window): its row of gaps.tsv}, made by usage-gaps from the samples of this day alone."""
    rows = [row for key in sorted(samples) for row in samples[key]]
    if not rows:
        return {}
    begin = min(int(row[3]) for row in rows) - HOUR
    with tempfile.TemporaryDirectory(prefix="daysums-") as folder:
        answers_between(settings, folder, begin, span.end)
        write_table(folder, "limits.tsv", ("\t".join(row) + "\n" for row in rows))
        run_program(settings, "usage-gaps", [folder, str(span.end)])
        return {(row[0], row[1]): row for row in read_rows(os.path.join(folder, "gaps.tsv"), 6)}


def goals_of(settings):
    """{account: ppm}, from the table that is written by hand: account, goal_percent, off_points, with a head line."""
    if not settings.goals:
        return {}
    rows = read_rows(settings.goals, 3)
    if rows[:1] != [["account", "goal_percent", "off_points"]] or not all(NUMBER.fullmatch(row[1]) for row in rows[1:]):
        raise Missing("goals.tsv is damaged")
    return {row[0]: int(row[1]) * PPM_A_PERCENT for row in rows[1:]}


def added(row, places):
    """None when no kind of these tokens is known."""
    known = [int(row[place]) for place in places if row[place] != ""]
    return sum(known) if known else None


def token_figures(tokens, account):
    """(tokens in, tokens out, list price, tokens without a price, partial answers)"""
    if tokens is None:
        return [None] * 5
    row = tokens.get(account)
    if row is None:
        return [0] * 5
    return [added(row, (3, 4, 5, 6)), added(row, (7, 8)), number(row[9]), number(row[10]), number(row[11])]


def share_figures(samples, gap, span):
    """(missing minutes, used on this day, share at its end, time of that sample, used but not explained)"""
    inside = [row for row in samples if int(row[3]) >= span.begin]
    used = int(gap[2]) if gap and len(samples) > 1 else None
    unexplained = number(gap[3]) if used is not None else None
    newest = [int(inside[-1][4]), int(inside[-1][3])] if inside else [None, None]
    return [missing_of(samples, span), used, *newest, unexplained]


def tried(work, say, code, *arguments):
    """The result of `work`, or None when its source is missing; then `code` says so at the end."""
    try:
        return work(*arguments)
    except Missing as missing:
        say(str(missing))
        code.add(SOURCE)
        return None


def account_lines(settings, span, say, code):
    limits = tried(limits_of, say, code, os.path.join(settings.state, "limits.tsv")) or []
    keys = [(account["name"], account["window"]) for account in settings.accounts]
    samples = {key: day_samples([row for row in limits if (row[0], row[2]) == key], span) for key in keys}
    tokens = tried(tokens_of, say, code, settings, span)
    gaps = tried(gaps_of, say, code, settings, span, samples) or {}
    goals = tried(goals_of, say, code, settings) or {}
    for account, key in zip(settings.accounts, keys):
        missing, used, share, newest, unexplained = share_figures(samples[key], gaps.get(key), span)
        yield line_of("account-1", span, account, missing, [key[1], used, share, newest, goals.get(key[0]), *token_figures(tokens, key[0]), unexplained])


def machine_lines(settings, span, say, code):
    for machine in settings.machines:
        nothing = [(span.end - span.begin) // MINUTE] + [None] * 7
        figures = tried(machine_figures, say, code, os.path.expanduser(machine["folder"]), span) or nothing
        yield line_of("machine-1", span, machine, figures[0], figures[1:])


def line_of(mark, span, owner, missing, figures):
    fields = [mark, span.day, owner["number"], owner["name"], missing] + figures
    return "\t".join("" if field is None else str(field) for field in fields) + "\n"


def hand_over(command, text):
    try:
        done = subprocess.run(command, input=text.encode("ascii"), stdout=subprocess.DEVNULL, timeout=PROGRAM_SECONDS, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(PROGRAM, "the command of `send` did not run to its end") from None
    if done.returncode != 0:
        raise Stop(PROGRAM, "the lines were not taken: code %d" % done.returncode)


def run(arguments, now_ms, say):
    if len(arguments) not in (2, 3) or arguments[2:] not in ([], ["--send"]):
        raise Stop(USAGE, "daysums.py SETTINGS DAY [--send]")
    settings, code = read_settings(arguments[0]), set()
    if arguments[2:] and not settings.send:
        raise Stop(SETTINGS, "--send needs the word send in the settings")
    span = span_of(arguments[1], settings.zone, now_ms)
    text = "".join(machine_lines(settings, span, say, code))
    if settings.accounts:
        text += "".join(account_lines(settings, span, say, code))
    if arguments[2:]:
        hand_over(settings.send, text)
    else:
        print(text, end="")
    return SOURCE if code else DONE


def main(arguments, now_ms):
    def say(message):
        print("daysums: " + message, file=sys.stderr)
    try:
        return run(arguments, now_ms, say)
    except Stop as stop:
        say(str(stop))
        return stop.code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], time.time_ns() // 1000000))
