"""work.py CONFIG session|run|ticket NAME: all that the lake knows of one agent, one run or one request, in the order of time.

README.md has the words of CONFIG, the lines of the output and the exit codes.
"""

import collections
import glob
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "tables")]

import lake
import lake_files
from lake_files import CONFIG, DONE, LAKE, PROGRAM, SOURCE, USAGE, Stop, literal

NOTHING = 8
FILE_MOST = 64 * 1024 * 1024
UINT64_MOST = (1 << 64) - 1
WORDS = ("lake", "runs", "branches", "tokens")
WAYS = ("session", "run", "ticket")
NAME = r"[!-~]{1,140}"
TICKET = r"[A-Za-z0-9_.-]{1,64}-[1-9][0-9]{0,9}"
RUN = r"[1-9][0-9]{0,19}"
SESSION = r"[!-+\--~]{1,64}"
MS = r"(?:0|[1-9][0-9]{0,13})"
COUNT = r"(?:0|[1-9][0-9]{0,19})?"
FACTORY_BRANCH = re.compile(r"agent/([1-9][0-9]{0,9})-(%s)-[0-9a-f]{8}" % RUN)

Form = collections.namedtuple("Form", "head line")
RUNS = Form("run\tticket\tparent\torigin\tsessions\tpull\tstarted_ms\tended_ms\toutcome", re.compile("\t".join((
    RUN, "(?:%s)?" % TICKET, "(?:%s)?" % RUN, "(?:window|tool)?", "(?:%s(?:,%s){0,15})?" % (SESSION, SESSION), "(?:[1-9][0-9]{0,8})?",
    "(?:%s)?" % MS, "(?:%s)?" % MS, "[a-z-]{0,32}"))))
BRANCHES = Form("project\tbranch\tsession", re.compile(r"[A-Za-z0-9_.-]{1,64}\t[!-~]{1,250}\t(?:%s)?" % SESSION))
TOKENS = re.compile("[a-z_]{1,16}\t[ -~]{1,64}" + ("\t" + COUNT) * 10)
ALARM = re.compile(r"(open|close)\t(%s)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)(?:\t[^\t]*){3}" % MS)

KEYS = "machine VARCHAR, run VARCHAR, ticket VARCHAR, time TIMESTAMP, "
TABLES = {
    "commands": KEYS + "session VARCHAR, agent VARCHAR, kind VARCHAR, ended TIMESTAMP, state VARCHAR, exit VARCHAR",
    "jobs": KEYS + "started TIMESTAMP, ended TIMESTAMP, exit INTEGER, kind VARCHAR",
    "builds": KEYS + "duration_us BIGINT, command VARCHAR, success BOOLEAN",
    "actions": KEYS + "duration_us BIGINT, category VARCHAR, target VARCHAR, exit INTEGER",
    "toolcalls": KEYS + "began TIMESTAMP, kind VARCHAR, state VARCHAR, code INTEGER, duration_ms UINTEGER",
    "disks": KEYS + "disk VARCHAR, used_percent BIGINT",
    "folders": KEYS + "folder VARCHAR, bytes BIGINT",
    "things": KEYS + "id VARCHAR, kind VARCHAR, state VARCHAR",
    "commits": KEYS + "project VARCHAR, digest VARCHAR, pull INTEGER, tickets VARCHAR",
    "answers": "time_ms BIGINT, account VARCHAR, session VARCHAR, agent VARCHAR, model VARCHAR, fresh UBIGINT, cache_read UBIGINT, "
               "write_5m UBIGINT, write_1h UBIGINT, out_text UBIGINT, out_think UBIGINT",
}
LISTS = {
    "runs": "run VARCHAR, ticket VARCHAR, parent VARCHAR, origin VARCHAR, sessions VARCHAR, pull INTEGER, started_ms BIGINT, ended_ms BIGINT, "
            "outcome VARCHAR",
    "branches": "session VARCHAR, run VARCHAR, ticket VARCHAR",
    "alarms": "at_ms BIGINT, closed_ms BIGINT, alarm VARCHAR, session VARCHAR, agent VARCHAR, kind VARCHAR",
    "report": "dimension VARCHAR, name VARCHAR, answers UBIGINT, fresh UBIGINT, cache_read UBIGINT, write_5m UBIGINT, write_1h UBIGINT, "
              "out_text UBIGINT, out_think UBIGINT, list_price UBIGINT, unpriced UBIGINT, partial UBIGINT",
}


def say(message):
    print("work: " + message, file=sys.stderr)


def read_config(path):
    """{word: path}, and the configuration of ../tables behind the word `lake`."""
    try:
        with open(path, encoding="utf-8") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    words = {}
    for number, line in enumerate(lines, 1):
        word, _, value = line.strip().partition(" ")
        if word == "" or word.startswith("#"):
            continue
        try:
            if word not in WORDS or word in words:
                raise ValueError
            words[word] = lake.a_path(value.strip())
        except ValueError:
            raise Stop(CONFIG, "configuration line %d: an unknown word, a wrong value or one line too many" % number) from None
    if "lake" not in words:
        raise Stop(CONFIG, "the configuration needs `lake`")
    return words, lake.read_config(words["lake"])


def read_lines(path, word):
    """The whole lines. A list that ends inside a line was cut off."""
    try:
        with open(path, "rb") as stream:
            text = stream.read(FILE_MOST + 1).decode("ascii")
    except (OSError, UnicodeDecodeError):
        raise Stop(SOURCE, "`%s` cannot be read" % word) from None
    if len(text) > FILE_MOST or (text and not text.endswith("\n")):
        raise Stop(SOURCE, "`%s` is cut off, or larger than 64 MiB" % word)
    return text.split("\n")[:-1]


def read_form(path, word, form):
    lines = read_lines(path, word)
    if not lines or lines[0] != form.head:
        raise Stop(SOURCE, "`%s` begins with another line" % word)
    for number, line in enumerate(lines[1:], 2):
        if not form.line.fullmatch(line):
            raise Stop(SOURCE, "line %d of `%s` is damaged" % (number, word))
    return [line.split("\t") for line in lines[1:]]


def run_rows(path):
    rows, seen = read_form(path, "runs", RUNS), set()
    for number, row in enumerate(rows, 2):
        if row[0] in seen or row[2] == row[0] or (row[6] and row[7] and int(row[7]) < int(row[6])):
            raise Stop(SOURCE, "line %d of `runs`: the run stands there twice, goes on from itself or ends before it begins" % number)
        seen.add(row[0])
    return rows


def branch_rows(path):
    """(rows, how many branches have a name that says no run). Only the names that the factory makes are read, nothing is guessed."""
    rows = read_form(path, "branches", BRANCHES)
    found = [(session, name[2], "%s-%s" % (project, name[1])) for project, branch, session in rows if (name := FACTORY_BRANCH.fullmatch(branch))]
    return found, len(rows) - len(found)


def alarm_rows(folder):
    """One row for each alarm. A torn last line is left out, as the watch does."""
    rows, open_ones = [], {}
    try:
        with open(os.path.join(folder, "alarms.tsv"), encoding="utf-8", errors="replace") as stream:
            lines = stream.read().split("\n")[:-1]
    except FileNotFoundError:
        return rows
    except OSError:
        raise Stop(SOURCE, "the alarms of `state` cannot be read") from None
    for found in filter(None, map(ALARM.fullmatch, lines)):
        word, at_ms, alarm, session, agent, name, kind = found.groups()
        key = (alarm, session, agent, name)
        if word == "open":
            open_ones[key] = [at_ms, "", alarm, session, agent, kind]
            rows.append(open_ones[key])
        elif key in open_ones:
            open_ones.pop(key)[1] = at_ms
    return rows


def token_rows(path):
    lines = read_lines(path, "tokens")
    rows, seen = [], set()
    for number, line in enumerate(lines, 1):
        if not TOKENS.fullmatch(line):
            raise Stop(SOURCE, "line %d of `tokens` is damaged" % number)
        row = line.split("\t")
        key = (row[0], row[1])
        if key in seen or any(value and int(value) > UINT64_MOST for value in row[2:]):
            raise Stop(SOURCE, "line %d of `tokens`: the key stands there twice or a number is too large" % number)
        seen.add(key)
        rows.append(row)
    return rows


def put_list(connection, name, rows):
    connection.execute("CREATE TEMP TABLE %s (%s)" % (name, LISTS[name]))
    if rows:
        places = ", ".join("?" * len(rows[0]))
        connection.executemany("INSERT INTO %s VALUES (%s)" % (name, places), [[value or None for value in row] for row in rows])


def open_tables(connection, config):
    """A view for each table, also for one without a file: then it has no row and is named as a hole."""
    missing = []
    for table, columns in TABLES.items():
        folder = config["answers"][0] if table == "answers" and config["answers"] else os.path.join(config["lake"][0], table)
        pattern = os.path.join(folder, "*.parquet" if table == "answers" else "*/%s-*.parquet" % table)
        connection.execute("CREATE TEMP TABLE none_%s (%s)" % (table, columns))
        rows = "FROM none_%s" % table
        if glob.glob(pattern):
            rows += " UNION ALL BY NAME FROM read_parquet(%s, union_by_name = true)" % literal(pattern)
        else:
            missing.append(table)
        connection.execute("CREATE TEMP VIEW lake_%s AS %s" % (table, rows))
    return missing


def run_file(connection, name):
    with open(os.path.join(HERE, name), encoding="utf-8") as stream:
        connection.execute(stream.read())


def open_work(connection, words, config):
    """All views of keys.sql. Gives the holes that are known before a question is asked."""
    holes = [("no-table", table) for table in open_tables(connection, config)]
    branches, strange = branch_rows(words["branches"]) if "branches" in words else ([], 0)
    put_list(connection, "runs", run_rows(words["runs"]) if "runs" in words else [])
    put_list(connection, "branches", branches)
    put_list(connection, "alarms", alarm_rows(config["state"][0]) if config["state"] else [])
    put_list(connection, "report", token_rows(words["tokens"]) if "tokens" in words else [])
    holes += [("no-list", word) for word in WORDS if word not in words]
    if strange:
        holes.append(("branches-of-no-run", strange))
    run_file(connection, "keys.sql")
    return holes


def print_rows(answer, front=()):
    count = 0
    for row in answer.fetchall():
        print("\t".join("" if value is None else str(value) for value in (*front, *row)))
        count += 1
    return count


def print_trail(connection, way, name, with_report, holes):
    for variable, value in (("way", way), ("name", name)):
        connection.execute("SET VARIABLE %s = %s" % (variable, literal(value)))
    run_file(connection, "trail.sql")
    head = connection.execute("FROM trail_lines")
    print("\t".join(column[0] for column in head.description))
    found = print_rows(head)
    print_rows(connection.execute("FROM trail_sessions"), ("session",))
    print_rows(connection.execute("FROM trail_without_run"), ("without a run",))
    for hole in holes:
        print("hole\t%s\t%s" % hole)
    print_rows(connection.execute("FROM trail_holes" + ("" if with_report else " WHERE hole <> 'tokens-differ'")), ("hole",))
    return found


def has_folder(config):
    if not os.path.isdir(config["lake"][0]):
        raise Stop(LAKE, "there is no lake yet")


def start_with_duckdb(program, arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=lake.PROGRAM_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(program)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "%s does not start through uv, offline" % lake.DUCKDB_PIN)


def run_trail(arguments):
    if len(arguments) != 3 or arguments[1] not in WAYS or not re.fullmatch(NAME, arguments[2]):
        raise Stop(USAGE, "work.py CONFIG session|run|ticket NAME")
    words, config = read_config(arguments[0])
    has_folder(config)
    connection = lake_files.connect()
    holes = open_work(connection, words, config)
    if print_trail(connection, *arguments[1:], "tokens" in words, holes) == 0:
        raise Stop(NOTHING, "the lake knows nothing under this name")
    return DONE


def guarded(program, arguments, run):
    """The exit code of `run`, with DuckDB at hand."""
    try:
        if not lake.has_duckdb():
            start_with_duckdb(program, arguments)
        import duckdb

        try:
            return run(arguments)
        except duckdb.Error as error:
            raise Stop(PROGRAM, "a table cannot be read: %s" % str(error).partition("\n")[0]) from None
    except Stop as stop:
        say(str(stop))
        return stop.code


if __name__ == "__main__":
    sys.exit(guarded(__file__, sys.argv[1:], run_trail))
