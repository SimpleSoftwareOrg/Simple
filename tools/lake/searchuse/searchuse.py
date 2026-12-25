"""searchuse.py CONFIG [--today DAY]: says whether the search is used enough to stay: go, stop, too early or cannot tell.

README.md has the words of CONFIG, the rule, the table and the exit codes. This program switches nothing off.
"""

import collections
import datetime
import os
import re
import subprocess
import sys
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tables"))

import lake
import lake_files

USAGE, CONFIG, LAKE, PROGRAM = 3, 4, 5, 6
CODES = {"go": 0, "too early": 0, "stop": 1, "cannot tell": 2}
WEEK = datetime.timedelta(days=7)
MISSING_MOST = 2
LAST_WEEKS = 4
WEEKS_LEAST = 2
SESSIONS_MOST = 256
START_SECONDS = 60
ENDS = {"0": "found", "1": "nothing", None: "unknown"}
HEAD = ("week", "days", "counted", "searches", "searching", "sessions", "nothing", "failed", "unknown", "nothing_percent", "failed_percent")
ROWS = """SELECT time::DATE AS day, session, coalesce(regexp_matches(kind, '(^|[+:])search[.]py([+]|$)'), false) AS search, exit, count(*)
FROM commands
WHERE time >= ? AND time < ?
GROUP BY ALL
ORDER BY ALL"""

Rule = collections.namedtuple("Rule", "lake start least days left_out")
Week = collections.namedtuple("Week", "monday days searches searching sessions nothing failed unknown")


class Fault(Exception):
    """There is no answer. The codes of the lake never leave this program: its 1 and 2 would read as `stop` and `cannot tell`."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def fitting(pattern, text):
    if not re.fullmatch(pattern, text):
        raise ValueError
    return text


def a_day(text):
    return datetime.date.fromisoformat(fitting(r"2[0-9]{3}-[0-9]{2}-[0-9]{2}", text))


def a_path(text):
    return fitting(r"/.*", os.path.expanduser(text))


def a_session(text):
    return fitting(r"[A-Za-z0-9_-]{1,64}", text)


def a_number(text):
    return int(fitting(r"[1-9][0-9]{0,3}", text))


WORDS = {"lake": (a_path, 1), "start": (a_day, 1), "least": (a_number, 1), "days": (a_number, 1), "leave": (a_session, SESSIONS_MOST)}


def read_lines(path):
    try:
        with open(path, encoding="utf-8") as stream:
            return stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Fault(CONFIG, "the configuration cannot be read") from None


def read_rule(path):
    found = {word: [] for word in WORDS}
    for number, line in enumerate(read_lines(path), 1):
        word, _, value = line.strip().partition(" ")
        if word == "" or word.startswith("#"):
            continue
        try:
            read_value, most = WORDS[word]
            if len(found[word]) == most:
                raise ValueError
            found[word].append(read_value(value.strip()))
        except (KeyError, ValueError):
            raise Fault(CONFIG, "configuration line %d: an unknown word, a wrong value or one line too many" % number) from None
    if not found["lake"] or not found["start"]:
        raise Fault(CONFIG, "the configuration needs `lake` and `start`")
    return Rule(found["lake"][0], found["start"][0], (found["least"] or [20])[0], (found["days"] or [30])[0], frozenset(found["leave"]))


def full_weeks(start, today):
    """The Mondays of all weeks that begin on the start day or later and are over today. Today itself is not over."""
    monday, mondays = start + datetime.timedelta(days=-start.weekday() % 7), []
    while monday + WEEK <= today:
        mondays.append(monday)
        monday += WEEK
    return mondays


def week_of(monday, rows, left_out):
    """A day counts as there with any row, also with one of a session that is left out: the table was written on that day."""
    days, sessions, searching, ends = set(), set(), set(), collections.Counter()
    for day, session, search, end, number in rows:
        days.add(day)
        if session in left_out:
            continue
        sessions.add(session)
        if search:
            searching.add(session)
            ends[ENDS.get(end, "failed")] += number
    return Week(monday, len(days), ends.total(), len(searching - {None}), len(sessions - {None}), ends["nothing"], ends["failed"], ends["unknown"])


def weeks_of(rows, mondays, left_out):
    parts = collections.defaultdict(list)
    for row in rows:
        parts[row[0] - datetime.timedelta(days=row[0].weekday())].append(row)
    return [week_of(monday, parts[monday], left_out) for monday in mondays]


def is_counted(week):
    return 7 - week.days <= MISSING_MOST


def judge(rule, weeks, today):
    """No division: the mean of the counted weeks is `least` or more exactly when their sum is `least` times their number or more."""
    if (today - rule.start).days <= rule.days:
        return "too early"
    counted = [week for week in weeks[-LAST_WEEKS:] if is_counted(week)]
    if len(counted) < WEEKS_LEAST:
        return "cannot tell"
    return "go" if sum(week.searches for week in counted) >= rule.least * len(counted) else "stop"


def percent(part, whole):
    """One digit behind the point, half up; empty when there is nothing to share."""
    return "%d.%d" % divmod((2000 * part + whole) // (2 * whole), 10) if whole else ""


def line_of(week):
    """A week without a single row says nothing about searches: its fields are empty, not 0."""
    first = [week.monday.isoformat(), str(week.days), "yes" if is_counted(week) else "no"]
    if week.days == 0:
        return first + [""] * (len(HEAD) - len(first))
    known = week.searches - week.unknown
    numbers = [week.searches, week.searching, week.sessions, week.nothing, week.failed, week.unknown]
    return first + [str(number) for number in numbers] + [percent(week.nothing, known), percent(week.failed, known)]


def read_rows(config, since, until):
    """None when there is no table."""
    if not os.path.isdir(config["lake"][0]):
        return None
    connection = lake_files.connect()
    lake.make_views(connection, config)
    lake.lock_connection(connection, config)
    if connection.execute("SELECT count(*) FROM information_schema.tables WHERE table_name = 'commands'").fetchone() == (0,):
        return None
    return connection.execute(ROWS, [since, until]).fetchall()


def rows_of(rule, since, until):
    import duckdb

    try:
        rows = read_rows(lake.read_config(rule.lake), since, until)
    except lake_files.Stop as stop:
        raise Fault(CONFIG, "the configuration of the lake: %s" % stop) from None
    except duckdb.Error as error:
        raise Fault(LAKE, "the lake cannot be read: %s" % str(error).partition("\n")[0]) from None
    if rows is None:
        print("searchuse: the lake has no table `commands`", file=sys.stderr)
    return rows or []


def run(path, today):
    rule = read_rule(path)
    mondays = full_weeks(rule.start, today)
    since, until = (mondays[0], mondays[-1] + WEEK) if mondays else (rule.start, rule.start)
    rows = rows_of(rule, since, until)
    weeks = weeks_of(rows, mondays, rule.left_out)
    word = judge(rule, weeks, today)
    print("\n".join([word, "\t".join(HEAD)] + ["\t".join(line_of(week)) for week in weeks]))
    return CODES[word]


def read_arguments(arguments, today):
    if len(arguments) == 1 and not arguments[0].startswith("-"):
        return arguments[0], today
    try:
        path, word, day = arguments
        if word != "--today":
            raise ValueError
        return path, a_day(day)
    except ValueError:
        raise Fault(USAGE, "searchuse.py CONFIG [--today DAY]") from None


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, capture_output=True, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Fault(PROGRAM, "DuckDB does not start through uv, offline")


def main(arguments, today):
    try:
        path, day = read_arguments(arguments, today)
        if not lake.has_duckdb():
            start_with_duckdb(arguments)
        return run(path, day)
    except Fault as fault:
        print("searchuse: %s" % fault, file=sys.stderr)
        return fault.code
    except Exception:
        traceback.print_exc()
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], datetime.datetime.now(datetime.timezone.utc).date()))
