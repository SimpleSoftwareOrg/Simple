"""toolwords.py CONFIG import ROWS: puts the rows of toolwords-rows into the table `toolcalls` of the lake, one file per day.
toolwords.py CONFIG report DAY: what agents called in the seven UTC days that end with DAY (yyyy-mm-dd).

CONFIG is the file of ../tables. README.md has the columns, the groups and the exit codes, which are those of ../tables.
"""

import datetime
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tables"))

import lake as lake_program
import lake_files
from lake_files import DONE, LAKE, PROGRAM, SOURCE, USAGE, Stop

FEWEST, DAYS, START_SECONDS = 100, 7, 60
READ, CHANGE, GIT, RESULTS, OWN, OTHER = "read", "change", "git", "results", "own scripts", "other"
BEFORE = {READ: 31, GIT: 27, RESULTS: 21, OWN: 14, CHANGE: 5, OTHER: 2}
WORDS = {
    READ: "grep egrep fgrep zgrep rg cat zcat tac sed awk gawk head tail less more ls find wc sort uniq cut tr echo printf date stat file "
          "basename dirname readlink realpath which type diff cmp comm pwd jq column paste nl rev fold od xxd hexdump strings expr bc seq",
    CHANGE: "write replace patch tee rm mv cp mkdir rmdir touch chmod ln",
    GIT: "git gh",
    RESULTS: "buck2 bazel make ctest sleep ws",
    OWN: "python python2 python3 node nodejs perl ruby bash sh",
}
GROUPS = {word: group for group, words in WORDS.items() for word in words.split()}
SCRIPT = re.compile(r"[A-Za-z0-9_.+-]+\.(sh|py|js|mjs|pl|rb)")
NUMBER = r"[0-9]{1,20}"
ROW = re.compile(r"%s\t%s\t[0-9]{1,16}\t(?:[0-9]{1,16})?\t[A-Za-z0-9_.+?: -]{1,120}\t(?:own|box)?\t(?:ended|stopped|late|refused|gone|open)\t"
                 r"(?:-?[0-9]{1,10})?\t(?:[0-9]{1,10})?\t(?:[0-9]{1,10})?\t[01]" % (NUMBER, NUMBER))


def group_of(kind):
    """The first name that does not only read decides. `sleep:` in front is a loop that waits."""
    names = kind.removeprefix("sleep:").split("+")
    groups = [OWN if SCRIPT.fullmatch(name) else GROUPS.get(name.partition(" ")[0], OTHER) for name in names]
    return next((group for group in groups if group != READ), RESULTS if kind.startswith("sleep:") else READ)


def read_rows(path):
    try:
        with open(path, encoding="ascii", newline="\n") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(SOURCE, "the rows cannot be read") from None
    if lines.pop() != "" or not all(ROW.fullmatch(line) for line in lines):
        raise Stop(SOURCE, "the rows are not whole or not from toolwords-rows; nothing is changed")
    rows = [line.split("\t") for line in lines]
    return [row + [group_of(row[4])] for row in rows]


def run_import(config, path):
    rows = read_rows(path)
    lake_files.check_room(config["lake"][0], config["free"][0])
    with lake_files.open_lake(config["lake"][0]):
        lake = lake_files.Lake(config["lake"][0], lake_files.connect())
        lake.set(machine=(config["machine"] or [None])[0])
        with open(lake.work("rows"), "w", encoding="ascii", newline="\n") as stream:
            stream.writelines("\t".join(row) + "\n" for row in rows)
        lake.set(rows=lake.work("rows"))
        run_sql(lake.connection, "toolwords.sql")
        print("toolcalls: %d rows, %d files written" % lake.write("toolcalls"))
        lake.clean()
    return DONE


def run_sql(connection, name):
    with open(os.path.join(HERE, name), encoding="utf-8") as stream:
        connection.execute(stream.read())


def files_of(folder, first):
    days = [(first + datetime.timedelta(days=number)).strftime("%Y%m%d") for number in range(DAYS)]
    paths = [os.path.join(folder, "toolcalls", day[:4] + "-" + day[4:6], "toolcalls-%s.parquet" % day) for day in days]
    return [path for path in paths if os.path.exists(path)]


def in_a_hundred(part, whole):
    return (200 * part + whole) // (2 * whole) if whole else 0


def lines_of(connection, last):
    def rows(table):
        return connection.execute("FROM " + table).fetchall()

    parts, places = dict(rows("parts")), dict(rows("places"))
    total, known = sum(parts.values()), places.get("own", 0) + places.get("box", 0)
    if total < FEWEST:
        return ["toolwords: 7 days to %s: too few calls (%d, at least %d)" % (last, total, FEWEST)]
    lines = ["toolwords: 7 days to %s: %d calls" % (last, total), "in a hundred   now  before"]
    lines += ["%-14s %3d  %6d" % (group, in_a_hundred(parts.get(group, 0), total), before) for group, before in BEFORE.items()]
    lines.append("answered by our words: %d in a hundred; place not known: %d calls" % (in_a_hundred(places.get("own", 0), known), total - known))
    lines.append("most often to the box:")
    lines += ["%6d  %s" % (calls, kind) for kind, calls in rows("boxed")] or ["     0"]
    lines.append("again within a minute after an error:")
    lines += ["%6d  %s  (exit code %s)" % (calls, kind, codes) for kind, calls, codes in rows("again")] or ["     0"]
    lines.append("not judged, a time is not known: %d errors" % rows("unclear")[0][0])
    return lines


def run_report(config, last):
    first = last - datetime.timedelta(days=DAYS - 1)
    if not os.path.isdir(config["lake"][0]):
        raise Stop(LAKE, "there is no lake yet")
    files = files_of(config["lake"][0], first)
    if not files:
        print("toolwords: 7 days to %s: too few calls (0, at least %d)" % (last, FEWEST))
        return DONE
    connection = lake_files.connect()
    connection.execute("SET VARIABLE files = [%s]" % ", ".join(map(lake_files.literal, files)))
    connection.execute("SET VARIABLE first = %s" % lake_files.literal(str(first)))
    connection.execute("SET VARIABLE machine = %s" % lake_files.literal((config["machine"] or [None])[0]))
    run_sql(connection, "report.sql")
    print("\n".join(lines_of(connection, last)))
    return DONE


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake_program.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "%s does not start through uv, offline; nothing is changed" % lake_program.DUCKDB_PIN)


def day_of(text):
    try:
        return datetime.datetime.strptime(text, "%Y-%m-%d").date()
    except ValueError:
        raise Stop(USAGE, "DAY is a date like 2026-01-20") from None


def run(arguments):
    if len(arguments) != 3 or arguments[1] not in ("import", "report"):
        raise Stop(USAGE, "toolwords.py CONFIG import ROWS or CONFIG report DAY")
    config = lake_program.read_config(arguments[0])
    last = day_of(arguments[2]) if arguments[1] == "report" else None
    if not lake_program.has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    try:
        return run_report(config, last) if last else run_import(config, arguments[2])
    except duckdb.Error as error:
        raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None


def main(arguments):
    try:
        return run(arguments)
    except Stop as stop:
        print("toolwords: %s" % stop, file=sys.stderr)
        return stop.code
    except OSError as error:
        print("toolwords: a file cannot be used: %s" % (error.strerror or error), file=sys.stderr)
        return LAKE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
