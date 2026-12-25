"""things.py CONFIG import: writes tickets, comments and commits as Parquet beside the tables of ../tables, without a title and without a text.

README.md has the words of CONFIG, the tables and the exit codes.
"""

import collections
import filecmp
import glob
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tables"))

import lake
import lake_builds
import lake_files
from lake_files import CONFIG, DONE, PROGRAM, SOURCE, USAGE, Stop

SOURCES = 16
TIME_END = 253402300800000
TITLE_MOST, TEXT_MOST = 200, 1024 * 1024
DAY_OF_ROW = "coalesce(strftime(time, '%Y%m%d'), 'unknown')"
WORDS = {"lake": (lake.a_path, 1), "free": (lake.a_number, 1), "most": (lake.a_number, 1), "machine": (lake.a_name, 1),
         "things": (lake.a_path, SOURCES), "commits": (lake.a_path, SOURCES)}
PROJECT = r"[A-Za-z0-9_.-]{1,64}"
SIGNS = r"[!-~]"
NEEDED = {"id": SIGNS + "{1,128}", "kind": "ticket|review|commit|decision|document|note|message", "project": PROJECT,
          "author": "owner|agent|program|outside"}
OPTIONAL = {"state": "[a-z]{1,16}", "link": SIGNS + "{1,300}", "replaced_by": SIGNS + "{1,128}"}
LINE_SIGNS = re.compile("[\x00-\x1f\x7f\x85\u2028\u2029]")
COLUMNS = ("project", "digest", "time_ms", "pull", "tickets", "files", "added", "removed", "folders", "merge")
COMMIT = re.compile("\t".join((PROJECT, "[0-9a-f]{40}(?:[0-9a-f]{24})?", "[0-9]{0,15}", "[0-9]{0,9}", "(?:[0-9]{1,10}(?:,[0-9]{1,10}){0,7})?",
                               "[0-9]{1,18}", "[0-9]{1,18}", "[0-9]{1,18}", "[A-Za-z0-9%_.,/~-]*", "[01]")))


def say(message):
    print("things: " + message, file=sys.stderr)


def read_config(path):
    try:
        with open(path, encoding="utf-8") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    config = {word: [] for word in WORDS}
    for number, line in enumerate(lines, 1):
        word, _, value = line.strip().partition(" ")
        if word == "" or word.startswith("#"):
            continue
        try:
            read_value, most = WORDS[word]
            if len(config[word]) == most:
                raise ValueError
            config[word].append(read_value(value.strip()))
        except (KeyError, ValueError):
            raise Stop(CONFIG, "configuration line %d: an unknown word, a wrong value or one line too many" % number) from None
    if not config["lake"] or not config["free"] or not (config["things"] or config["commits"]):
        raise Stop(CONFIG, "the configuration needs `lake`, `free`, and `things` or `commits`")
    return config


def files_of(folders, ending):
    """(place of the folder, path) of each file. A project whose first reading has not ended has no about.json: then nothing is taken."""
    for place, folder in enumerate(folders):
        projects = [entry.path for entry in sorted(os.scandir(folder), key=lambda entry: entry.name) if entry.is_dir()]
        if not projects or not all(os.path.isfile(os.path.join(project, "about.json")) for project in projects):
            raise Stop(SOURCE, "a folder of the sources has no project, or one that was not read to its end")
        for project in projects:
            for name in sorted(os.listdir(project)):
                if name.endswith(ending):
                    yield place, os.path.join(project, name)


def once(pairs):
    found = dict(pairs)
    if len(found) != len(pairs):
        raise ValueError
    return found


def size_of(value, most):
    size = len(value.encode("utf-8")) if isinstance(value, str) else most + 1
    if size > most:
        raise ValueError
    return size


def time_of(value):
    """The time as a text, empty when it is unknown."""
    if value is None:
        return ""
    if type(value) is not int or not 0 <= value < TIME_END:
        raise ValueError
    return str(value)


def words_of(thing, forms, needed):
    for name, form in forms.items():
        value = thing.get(name)
        if value is None and not needed:
            value = ""
        elif not isinstance(value, str) or not re.fullmatch(form, value):
            raise ValueError
        yield name, value


def ticket_of(thing):
    """amber-12 for the ticket amber-12 and for its comment amber-12-c7."""
    found = re.fullmatch(re.escape(thing["project"]) + r"(-[0-9]+)(?:-c[0-9]+)?", thing["id"])
    return thing["project"] + found[1] if found and thing["kind"] in ("ticket", "message", "review") else ""


def thing_row(line):
    """The columns of one line, or None when it breaks the form."""
    try:
        thing = json.loads(line, object_pairs_hook=once)
        words = dict(words_of(thing, NEEDED, True), **dict(words_of(thing, OPTIONAL, False)))
        sizes = [size_of(thing.get("title"), TITLE_MOST), size_of(thing.get("text"), TEXT_MOST)]
        if LINE_SIGNS.search(thing["title"]):
            raise ValueError
        return [ticket_of(words), time_of(thing.get("time_ms")), words["project"], words["id"], words["kind"], words["state"], words["author"],
                words["link"], words["replaced_by"]] + [str(size) for size in sizes]
    except (ValueError, AttributeError, RecursionError):
        return None


def commit_row(line):
    text = line.decode("utf-8", "replace").rstrip("\n")
    if not COMMIT.fullmatch(text):
        return None
    row = dict(zip(COLUMNS, text.split("\t"), strict=True))
    if row["time_ms"] and int(row["time_ms"]) >= TIME_END:
        return None
    ticket = "%s-%s" % (row["project"], row["tickets"]) if row["tickets"].isdigit() else ""
    return [ticket, row.pop("time_ms")] + list(row.values())


def lines_of(path, head):
    with open(path, "rb") as stream:
        if head and stream.readline() != head:
            raise Stop(SOURCE, "a file of the commits has other columns")
        yield from stream


def rows_of(folders, ending, head, read, odd):
    """One row for each project and name: a later line takes the place of an earlier one, but never of one from another folder.
    Each folder must give a good line: else its rows would vanish from the table, only because its files are damaged."""
    found, given = {}, set()
    for place, path in files_of(folders, ending):
        for line in lines_of(path, head):
            row = read(line)
            key = tuple(row[2:4]) if row else None
            given.update([place] if row else [])
            if row is None or found.get(key, (place,))[0] != place:
                odd[ending] += 1
            else:
                found[key] = (place, row)
    if len(given) < len(folders):
        raise Stop(SOURCE, "a folder of the sources gives no row")
    return [row for _, row in found.values()]


def path_of(folder, table, day):
    month = day if day == "unknown" else day[:4] + "-" + day[4:6]
    return os.path.join(folder, table, month, "%s-%s.parquet" % (table, day))


def write_days(target, table):
    """The number of rows, of files written and of files removed. A file with the same content stays as it is."""
    days = target.connection.execute("SELECT %s AS day, count(*) FROM %s GROUP BY day ORDER BY day" % (DAY_OF_ROW, table)).fetchall()
    fresh, written = target.work("day.parquet"), 0
    for day, _ in days:
        lake_files.write_parquet(target.connection, "FROM %s WHERE %s = '%s' ORDER BY ALL" % (table, DAY_OF_ROW, day), fresh)
        path = path_of(target.folder, table, day)
        if not (os.path.exists(path) and filecmp.cmp(fresh, path, shallow=False)):
            lake_files.put(fresh, path)
            written += 1
    wanted = {path_of(target.folder, table, day) for day, _ in days}
    gone = [path for path in sorted(glob.glob(os.path.join(target.folder, table, "*", table + "-*.parquet"))) if path not in wanted]
    for path in gone:
        os.unlink(path)
        lake_files.sync(os.path.dirname(path))
    return sum(count for _, count in days), written, len(gone)


TABLES = (("things", ".things.jsonl", None, thing_row), ("commits", ".commits.tsv", ("\t".join(COLUMNS) + "\n").encode(), commit_row))


def run_import(config):
    """One table after the other. A source that cannot be read leaves its table as it is and does not stop the other."""
    folder, code, odd = config["lake"][0], DONE, collections.Counter()
    lake_files.check_room(folder, config["free"][0])
    with lake_files.open_lake(folder):
        lake_builds.check_size(folder, (config["most"] or [lake.MOST])[0])
        target = lake_files.Lake(folder, lake_files.connect())
        target.set(machine=(config["machine"] or [None])[0])
        for table, ending, head, read in TABLES:
            if not config[table]:
                continue
            try:
                rows = rows_of(config[table], ending, head, read, odd)
            except (Stop, FileNotFoundError, PermissionError, NotADirectoryError) as fault:
                say("`%s`: %s; the table stays as it is" % (table, fault if isinstance(fault, Stop) else "cannot be read"))
                code = SOURCE
                continue
            target.read_rows(os.path.join(HERE, "load_%s.sql" % table), rows)
            print("%s: %d rows, %d files written, %d removed" % ((table,) + write_days(target, table)))
        target.clean()
    if odd:
        say("left out: %d damaged things, %d damaged commits" % (odd[".things.jsonl"], odd[".commits.tsv"]))
    return code


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=lake.PROGRAM_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "%s does not start through uv, offline; nothing is changed" % lake.DUCKDB_PIN)


def run(arguments):
    if len(arguments) != 2 or arguments[1] != "import":
        raise Stop(USAGE, "things.py CONFIG import")
    config = read_config(arguments[0])
    if not lake.has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    try:
        return run_import(config)
    except duckdb.Error as error:
        raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None


def main(arguments):
    try:
        return run(arguments)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError as error:
        say("a file of the lake cannot be written: %s" % (error.strerror or error))
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
