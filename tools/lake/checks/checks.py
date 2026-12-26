"""checks.py LAKE import FILE...: takes day files of tools/checkrows into the lake.
checks.py LAKE report [--days N]: which checks caught something, which cried wolf, and what they cost.
checks.py LAKE counts --project NAME --list FILE [--taken FILE]: totals of each check for the book, or keeps those that were taken.
checks.py LAKE missed --project NAME [--taken FILE]: checks that were left out and would have seen the fault.

README.md has the tables, the lines and the exit codes.
"""

import collections
import datetime
import fcntl
import glob
import hashlib
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [os.path.join(os.path.dirname(HERE), "tables"), os.path.join(TOOLS, "checkrows")]

import checkrows
import lake_files
from lake_files import CONFIG, DONE, LAKE, PROGRAM, SOURCE, USAGE, Stop

DUCKDB_PIN = "duckdb==2.0.1"
COUNTING = 1
FREE_GB = 10
MEMORY = "4GB"
START_SECONDS = 60
MOST_BYTES = 2**20
MOST_FIGURES, MOST_SLIPS = 65535, 1000
REPORT_DAYS = 30
SLIP_LATER, TREE_ROWS = "1", "3"
UNKNOWN = "-"
EPOCH = datetime.date(1970, 1, 1)
DAY_FILE = re.compile(r"(20[0-9]{2}-[0-9]{2}-[0-9]{2})\.tsv")
NUMBERS = ("cpu_ms", "wait_ms", "runs", "reds", "catches", "false_alarms", "unsteady", "given_up", "left_out", "not_run", "wait_timed", "cpu_timed",
           "began", "last")
FIGURE = re.compile(r"[0-9a-f]{16}\t[0-9a-f]{16}(?:\t[0-9]{1,19}){16}")
SLIP = re.compile(r"[0-9a-f]{16}\t[0-9a-f]{16}\t[0-9a-f]{64}(?:\t[0-9]{1,10}){4}")
LAST, CORNER = 15, 16
REPORTS = ("checks", "days", "late", "dear")
TIME = 12

Known = collections.namedtuple("Known", "number version")


def say(message):
    print("checks: " + message, file=sys.stderr)


def usage():
    return Stop(USAGE, "usage: " + " | ".join(line.partition(": ")[0] for line in __doc__.splitlines() if line.startswith("checks.py")))


def local_day(milliseconds):
    return (datetime.date.fromtimestamp(milliseconds / 1000) - EPOCH).days


def number_of(project, name):
    return hashlib.sha256(f"{project}:{name}".encode()).hexdigest()[:16]


def by_number(line):
    """As the book compares: the number of the check, smallest byte first, then what stands behind it."""
    return int.from_bytes(bytes.fromhex(line[:16]), "little")


def copy_whole(path, copy):
    """No writer is at work while the copy is made. One that was stopped may have left half a block at the end: check_form refuses that."""
    try:
        with open(path, "rb") as source, open(copy, "wb") as target:
            fcntl.flock(source, fcntl.LOCK_SH)
            shutil.copyfileobj(source, target, 2**20)
    except OSError as error:
        raise Stop(SOURCE, f"{path}: cannot be read ({type(error).__name__})") from None


def check_form(path, copy):
    good, words = checkrows.read_file(copy)
    if not good:
        raise Stop(SOURCE, path + words[len(copy) :])


def question_row(path, number, fields):
    milliseconds = int(fields[TIME])
    if checkrows.day_of(milliseconds) != DAY_FILE.fullmatch(os.path.basename(path))[1]:
        raise Stop(SOURCE, f"{path}: question {number} is of another day")
    return "\t".join((str(number), str(local_day(milliseconds)), *fields)) + "\n"


def split_file(lake, path, copy):
    """One file with a row for each question, one with a row for each check behind the number of its question."""
    number = 0
    with (open(copy, encoding="utf-8", errors="replace", newline="\n") as lines, open(lake.work("questions"), "w", encoding="utf-8", newline="\n") as questions,
          open(lake.work("checks"), "w", encoding="utf-8", newline="\n") as checks):
        for line in lines:
            word, _, rest = line.partition("\t")
            if word == "question":
                number += 1
                questions.write(question_row(path, number, rest[:-1].split("\t")))
            elif word == "check":
                checks.write(f"{number}\t{rest}")
    return number


def stored_questions(lake, day):
    path = lake.path("questions", day.replace("-", ""))
    if not os.path.exists(path):
        return 0
    return lake.connection.execute("SELECT count(*) FROM read_parquet(%s)" % lake_files.literal(path)).fetchone()[0]


def import_file(lake, path):
    """The files of this day are made anew from the whole day file, so a second run changes nothing."""
    named = DAY_FILE.fullmatch(os.path.basename(path))
    if not named:
        raise Stop(SOURCE, f"{path}: the name is not that of a day file")
    copy = lake.work("copy")
    copy_whole(path, copy)
    check_form(path, copy)
    asked = split_file(lake, path, copy)
    if asked < stored_questions(lake, named[1]):
        raise Stop(SOURCE, f"{path}: has fewer questions than the lake holds of this day")
    lake.set(question_rows=lake.work("questions"), check_rows=lake.work("checks"))
    with open(os.path.join(HERE, "day.sql"), encoding="utf-8") as stream:
        lake.connection.execute(stream.read())
    ran, first = lake.write("runs")
    _, second = lake.write("questions")
    print(f"{named[1]}: {asked} questions, {ran} lines of checks, {first + second} files written")


def run_import(folder, paths):
    lake_files.check_room(folder, FREE_GB)
    code = DONE
    with lake_files.open_lake(folder):
        lake = lake_files.Lake(folder, connect(folder))
        for path in paths:
            try:
                import_file(lake, path)
            except Stop as stop:
                say(str(stop))
                code = stop.code
        lake.clean()
    return code


def connect(folder):
    connection = lake_files.connect()
    spill = os.path.join(folder, "spill")
    connection.execute("SET memory_limit = %s; SET temp_directory = %s" % (lake_files.literal(MEMORY), lake_files.literal(spill)))
    return connection


def open_figures(folder, since=0):
    """The views of checks.sql over the stored files."""
    if not glob.glob(os.path.join(folder, "runs", "*", "runs-*.parquet")):
        raise Stop(LAKE, "no line of a check is stored yet")
    connection = connect(folder)
    connection.execute("SET VARIABLE lake = %s; SET VARIABLE since = %d" % (lake_files.literal(folder), since))
    with open(os.path.join(HERE, "checks.sql"), encoding="utf-8") as stream:
        connection.execute(stream.read())
    return connection


def one_number(connection, asked):
    return connection.execute("SELECT %s FROM questions" % asked).fetchone()[0]


def run_report(folder, days):
    connection = open_figures(folder)
    connection.execute("SET VARIABLE since = %d" % (one_number(connection, "max(day)") - days + 1))
    for name in REPORTS:
        answer = connection.execute("FROM report_" + name)
        print("# " + name)
        print("\t".join(column[0] for column in answer.description))
        for row in answer.fetchall():
            print("\t".join(UNKNOWN if value is None else str(value) for value in row))
    return DONE


def read_lines(path, form, most):
    """The lines of a list, each one in its form; none when the file is empty."""
    try:
        with open(path, encoding="utf-8", newline="\n") as stream:
            text = stream.read()
    except (OSError, UnicodeDecodeError) as error:
        raise Stop(CONFIG, f"{path}: cannot be read ({type(error).__name__})") from None
    lines = text.split("\n")
    if lines.pop() != "" or len(lines) > most:
        raise Stop(CONFIG, f"{path}: the last line has no end, or there are more than {most}")
    for number, line in enumerate(lines, 1):
        if not form.fullmatch(line):
            raise Stop(CONFIG, f"{path}:{number}: this line has not the form")
    return lines


def read_list(path, project):
    """{name: its number and version} from what `known.py list --versions` printed."""
    known = {}
    for number, line in enumerate(read_lines(path, re.compile("[^\r]+"), MOST_FIGURES), 1):
        fields = line.split("\t")
        if fields[0] != "check":
            continue
        if len(fields) != 9 or fields[1] != number_of(project, fields[2]):
            raise Stop(CONFIG, f"{path}:{number}: this is no line for a check of '{project}'")
        if fields[8] == UNKNOWN and fields[5] != "removed":
            raise Stop(CONFIG, f"{path}:{number}: the version is missing; the list must be made with --versions")
        known[fields[2]] = Known(fields[1], fields[8])
    if not known:
        raise Stop(CONFIG, f"{path}: no check stands in it")
    return known


def series_of(folder):
    """The way of counting of this program, and how often lines of this lake were lost."""
    path = os.path.join(folder, "lost")
    if not os.path.exists(path):
        return COUNTING
    lines = read_lines(path, re.compile("[0-9]{1,6}"), 1)
    return COUNTING + int(lines[0] if lines else 0)


def figure_lines(connection, project, known, series):
    """One line for each check and corner, of the version that stands in the list."""
    columns = ", ".join(NUMBERS)
    rows = connection.execute(f"SELECT name, version, {columns}, corner FROM figures WHERE project = ?", [project]).fetchall()
    lines = []
    for name, version, *numbers in rows:
        check = known.get(name)
        if check and check.version != UNKNOWN and version[:16] == check.version:
            lines.append("\t".join((check.number, check.version, *map(str, numbers), str(series))))
    return sorted(lines, key=lambda line: (by_number(line), int(line.split("\t")[CORNER])))


def figures_name(project):
    """Each project has its own file of kept lines. Its name is free text, so the digest of it stands in the name of the file."""
    return "figures-" + hashlib.sha256(project.encode()).hexdigest()[:16]


def kept_path(folder, name):
    return os.path.join(folder, "taken", name + ".tsv")


def read_kept(folder, name, form):
    path = kept_path(folder, name)
    return read_lines(path, form, sys.maxsize) if os.path.exists(path) else []


def keep(folder, name, lines):
    fresh = os.path.join(folder, "taken." + name)
    with open(fresh, "w", encoding="utf-8", newline="\n") as stream:
        stream.writelines(line + "\n" for line in lines)
    lake_files.put(fresh, kept_path(folder, name))


def place_of(line):
    """The book has one row for a check in a corner, whatever its version."""
    fields = line.split("\t")
    return fields[0], fields[CORNER]


def print_some(lines, most):
    """No more than one text of the store can hold. The others come again after these were taken."""
    size = printed = 0
    for line in lines[:most]:
        size += len(line) + 1
        if size > MOST_BYTES:
            break
        print(line)
        printed += 1
    return printed, len(lines) - printed


def print_counts(folder, project, known):
    connection, series = open_figures(folder), series_of(folder)
    kept = read_kept(folder, figures_name(project), FIGURE)
    taken = set(kept)
    fresh = [line for line in figure_lines(connection, project, known, series) if line not in taken]
    printed, waiting = print_some(fresh, MOST_FIGURES)
    last = one_number(connection, "max(day)")
    first = min(last, max((int(line.split("\t")[LAST]) for line in kept), default=0) or one_number(connection, "min(day)"))
    print(f"counts\t{printed}\t{waiting}\t{series}\t{first}\t{last}", file=sys.stderr)
    if without := one_number(connection, "count(*) FILTER (WHERE project = '-')"):
        say(f"{without} questions name no project and are in no total for the book")
    return DONE


def keep_counts(folder, project, known, path):
    """The book took these lines. Checks that left the list are forgotten, as the book forgets them."""
    numbers = {check.number for check in known.values()}
    rows = {place_of(line): line for line in read_kept(folder, figures_name(project), FIGURE) if line[:16] in numbers}
    rows |= {place_of(line): line for line in read_lines(path, FIGURE, MOST_FIGURES)}
    keep(folder, figures_name(project), sorted(rows.values()))
    return DONE


def slip_lines(connection, project):
    """Each check and red tree once; the first time it was red."""
    query = "SELECT name, version, tree, coalesce(corner, 0), day FROM slips WHERE project = ? AND tree <> '-' ORDER BY time, number"
    found = {}
    for name, version, tree, corner, day in connection.execute(query, [project]).fetchall():
        number = number_of(project, name)
        line = "\t".join((number, "0" * 16 if version == UNKNOWN else version[:16], tree, TREE_ROWS, str(corner), str(day), SLIP_LATER))
        found.setdefault((number, tree), line)
    return sorted(found.values(), key=lambda line: (by_number(line), line.split("\t")[2]))


def pair_of(line):
    return tuple(line.split("\t")[0:3:2])


def print_missed(folder, project):
    taken = {pair_of(line) for line in read_kept(folder, "slips", SLIP)}
    lines = [line for line in slip_lines(open_figures(folder), project) if pair_of(line) not in taken]
    printed, waiting = print_some(lines, MOST_SLIPS)
    print(f"missed\t{printed}\t{waiting}", file=sys.stderr)
    return DONE


def keep_missed(folder, path):
    keep(folder, "slips", sorted({*read_kept(folder, "slips", SLIP), *read_lines(path, SLIP, MOST_SLIPS)}))
    return DONE


def options_of(words, needed, allowed):
    """{option: value}; each option once, always with a value."""
    options = dict(zip(words[::2], words[1::2]))
    if len(words) != 2 * len(options) or not needed <= set(options) <= needed | allowed:
        raise usage()
    return options


def days_of(options):
    text = options.get("--days", str(REPORT_DAYS))
    if not re.fullmatch("[1-9][0-9]{0,4}", text):
        raise Stop(USAGE, "--days needs a number from 1 to 99999")
    return int(text)


def run_asked(folder, command, words):
    if command == "report":
        return run_report(folder, days_of(options_of(words, set(), {"--days"})))
    options = options_of(words, {"--project", "--list"} if command == "counts" else {"--project"}, {"--taken"})
    project, taken = options["--project"], options.get("--taken")
    if command == "missed":
        return keep_missed(folder, taken) if taken else print_missed(folder, project)
    known = read_list(options["--list"], project)
    return keep_counts(folder, project, known, taken) if taken else print_counts(folder, project, known)


def run(words):
    folder, command = os.path.abspath(words[0]), words[1] if len(words) > 1 else ""
    if re.search(r"[*?\[]", folder) or command not in ("import", "report", "counts", "missed") or (command == "import" and not words[2:]):
        raise usage()
    if command == "import":
        return run_import(folder, words[2:])
    if not os.path.isdir(folder):
        raise Stop(LAKE, "there is no lake yet")
    with lake_files.open_lake(folder):
        return run_asked(folder, command, words[2:])


def has_duckdb():
    try:
        import duckdb
    except ImportError:
        return False
    return duckdb.__version__ == DUCKDB_PIN.partition("==")[2]


def start_with_duckdb(words):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, capture_output=True, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + words)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "DuckDB does not start through uv, offline; nothing is changed")


def main(words):
    try:
        if not has_duckdb():
            start_with_duckdb(words)
        import duckdb

        try:
            return run(words or [""])
        except duckdb.Error as error:
            raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError as error:
        say("a file of the lake cannot be written: %s" % (error.strerror or error))
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
