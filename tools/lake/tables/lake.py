"""lake.py CONFIG import [--dry]: writes what agents ran, the build queue did and Buck2 built as Parquet, one file per table and day.
lake.py CONFIG copy [--every SECONDS]: copies the logs of Buck2 before their folders are deleted.
lake.py CONFIG ask FILE.sql: runs a query on these tables, read only.

README.md has the words of CONFIG, the tables and the exit codes.
"""

import collections
import datetime
import os
import re
import shlex
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "command", "watch")]

import command_state
import lake_builds
import lake_files
from lake_files import CONFIG, DONE, LAKE, PROGRAM, SOURCE, USAGE, Stop, say

DUCKDB_PIN = "duckdb==2.0.1"
DAY = 86400000
HISTORY_DAYS = 14
RAW_DAYS = 90
MOST = 40
PROGRAM_SECONDS = 60
ANSWER_ROWS = 1000
NOTHING = "/dev/null"
PHASES = ("start", "moved", "end", "stop", "gone")
TIME = re.compile(r"[0-9]{1,14}")
SIZE = re.compile(r"[0-9]{0,18}")
NAME = r"[A-Za-z0-9_.?-]{1,64}"
WHEN = r"([0-9-]{10}T[0-9:]{8}Z)"
CALL = re.compile(r"import(?P<dry>\0--dry)?|(?P<copy>copy)(?:\0--every\0(?P<every>[1-9][0-9]{0,5}))?|ask\0(?P<query>[^\0]+)")
JOB = re.compile(r"%s\t%s\t%s\t(-?[0-9]{1,9})\t[^\t]*\t[^\t]*\t(%s)\t(%s)\t([^\t]*)(?:\t.*)?" % (WHEN, WHEN, WHEN, NAME, NAME))


def fitting(pattern, read=str):
    def read_value(value):
        if not re.fullmatch(pattern, value):
            raise ValueError
        return read(value)
    return read_value


def a_path(value):
    """DuckDB would read *, ? and [ in a path as a pattern."""
    return fitting(r"/[^*?\[]*", os.path.normpath)(os.path.expanduser(value))


def a_program_and_folders(value):
    words = [a_path(word) for word in shlex.split(value)]
    if len(words) < 2:
        raise ValueError
    return words


a_name, a_text, a_number = fitting(NAME), fitting(r"[ -~]{1,64}"), fitting(r"[1-9][0-9]{0,6}", int)
WORDS = {"lake": (a_path, 1), "free": (a_number, 1), "machine": (a_name, 1), "state": (a_path, 1), "answers": (a_path, 1),
         "jobs": (a_path, 1), "programs": (a_path, 1), "pass": (a_name, 16), "front": (a_text, 16), "again": (a_text, 1),
         "cut": (a_number, 1), "buck2": (a_program_and_folders, 1), "raw-days": (a_number, 1), "most": (a_number, 1)}


def read_config(path):
    """For each word its values, in the order of the file."""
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
    if not config["lake"] or not config["free"] or (config["jobs"] and not config["programs"]):
        raise Stop(CONFIG, "the configuration needs `lake` and `free`, and `programs` when it has `jobs`")
    config["raw-days"] = config["raw-days"] or [RAW_DAYS]
    config["most"] = config["most"] or [MOST]
    return config


def day_name(day):
    return time.strftime("%Y%m%d", time.gmtime(day * DAY // 1000))


def is_row(row):
    return len(row) == command_state.COLUMNS and row[0] in PHASES and TIME.fullmatch(row[2]) and SIZE.fullmatch(row[8])


def command_rows(state, oldest, odd):
    """The numbered rows of the day files from the day `oldest` on. The watch may add to them meanwhile: a torn last line is left out."""
    folder = os.path.join(state, command_state.ROWS)
    number = 0
    for name in sorted(os.listdir(folder)):
        if command_state.DAY_FILE % day_name(oldest) <= command_state.ROWS + "/" + name:
            for line in command_state.read_lines(os.path.join(folder, name)):
                row = line.split("\t")
                number += 1
                if is_row(row):
                    yield [str(number)] + row
                else:
                    odd["rows"] += 1


def time_of(text):
    moment = datetime.datetime.strptime(text, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=datetime.timezone.utc)
    return int(moment.timestamp()) * 1000


def split_place(config, text):
    """The word that the queue wrote in front, or an empty one, and the command."""
    for place in config["again"] + config["front"]:
        if text.startswith(place + " "):
            return place, text[len(place) + 1:]
    return "", text


def job_rows(config, oldest, odd):
    """(columns without the kind, command) of each line of the log."""
    for line in command_state.read_lines(config["jobs"][0]):
        found = JOB.fullmatch(line)
        try:
            times = [time_of(text) for text in found.group(1, 2, 3)] if found else []
        except ValueError:
            times = []
        if not times:
            odd["jobs"] += 1
        elif times[0] >= oldest * DAY:
            exit_code, slot, lane, text = found.group(4, 5, 6, 7)
            place, command = split_place(config, text)
            cut = str(len(text) >= config["cut"][0]) if config["cut"] else ""
            yield [str(at) for at in times] + [exit_code, slot, lane, place, str(place in config["again"]), cut], command


def kinds_of(config, commands):
    """The commands go through a pipe and are written nowhere."""
    program = [os.path.join(config["programs"][0], "command-kind")] + [word for name in config["pass"] for word in ("--pass", name)]
    text = "".join(command + "\n" for command in commands).encode("utf-8", "replace")
    try:
        done = subprocess.run(program, input=text, stdout=subprocess.PIPE, timeout=PROGRAM_SECONDS, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(PROGRAM, "command-kind did not run to its end") from None
    kinds = done.stdout.decode("ascii", "replace").splitlines()
    if done.returncode != 0 or len(kinds) != len(commands):
        raise Stop(PROGRAM, "command-kind ended with code %d and %d of %d kinds" % (done.returncode, len(kinds), len(commands)))
    return kinds


def import_commands(lake, config, oldest, odd):
    lake.read_rows("commands.sql", command_rows(config["state"][0], oldest, odd))


def import_jobs(lake, config, oldest, odd):
    jobs = list(job_rows(config, oldest, odd))
    kinds = kinds_of(config, [command for _, command in jobs])
    lake.read_rows("jobs.sql", (row + [kind] for (row, _), kind in zip(jobs, kinds)))


IMPORTS = (("commands", "state", import_commands), ("jobs", "jobs", import_jobs))


def import_builds(lake, config, oldest):
    """Many builds have no log, because their folder was deleted at once: the complete list is the table `jobs`."""
    added, written, unreadable = lake_builds.Builds(lake, config["buck2"][0][0]).add()
    print("builds: %d logs read, %d files written, %d logs cannot be read" % (added, written, unreadable))
    since = "time >= epoch_ms(%d)" % (oldest * DAY)
    jobs = lake.read("jobs", "count(*)", since + " AND contains(kind, 'buck2')")
    builds = lake.read("builds", "count(*)", since)
    print("the last %d days: %s jobs that name buck2, %d builds with a log" % (
        HISTORY_DAYS, jobs[0][0] if jobs else "an unknown number of", builds[0][0] if builds else 0))


def make_room(config, now):
    """Old copies go first. When the lake is still too large, nothing is added."""
    for log in lake_builds.old_logs(config["lake"][0], config["raw-days"][0], now):
        os.unlink(log.path)
    lake_builds.check_size(config["lake"][0], config["most"][0])


def run_dry(config, now):
    for log in lake_builds.old_logs(config["lake"][0], config["raw-days"][0], now):
        print("would remove " + os.path.relpath(log.path, config["lake"][0]))
    return DONE


def end_of_copy(copier):
    """The exit code of a single copy. When a log could not be read, the program itself may be at fault: it is asked for its version."""
    if copier.counts[lake_builds.DAMAGED]:
        lake_builds.version_of(copier.program)
    return SOURCE if copier.counts[lake_builds.CLOSED] else DONE


def run_copy(config, now, every):
    if not config["buck2"]:
        raise Stop(CONFIG, "the configuration needs `buck2`")
    folder, (program, *folders) = config["lake"][0], config["buck2"][0]
    copier = lake_builds.Copier(folder, program, folders, config["raw-days"][0])
    begin, closed_before = time.monotonic(), 0
    while True:
        lake_files.check_room(folder, config["free"][0])
        with lake_files.open_lake(folder, "copy.lock"):
            lake_builds.check_size(folder, config["most"][0])
            copied = copier.look(now + round((time.monotonic() - begin) * 1000))
        closed, damaged = copier.counts[lake_builds.CLOSED], copier.counts[lake_builds.DAMAGED]
        if copied or not every or closed != closed_before:
            print("%d logs copied, %d unfinished, %d passed over" % (copied, len(copier.waiting), closed), flush=True)
        if damaged:
            say("`buck2` cannot read %d of these copies; the logs are copied again when they grow" % damaged)
        if not every:
            return end_of_copy(copier)
        closed_before = closed
        time.sleep(every)


def run_import(config, now):
    """One table after the other; a source that cannot be read does not stop the others."""
    folder, code = config["lake"][0], DONE
    odd, oldest = collections.Counter(), now // DAY - HISTORY_DAYS + 1
    lake_files.check_room(folder, config["free"][0])
    with lake_files.open_lake(folder):
        make_room(config, now)
        lake = lake_files.Lake(folder, lake_files.connect())
        lake.set(machine=(config["machine"] or [None])[0], oldest=str(oldest * DAY))
        for table, word, read in IMPORTS:
            if not config[word]:
                continue
            try:
                read(lake, config, oldest, odd)
            except (FileNotFoundError, PermissionError, NotADirectoryError):
                say("`%s` cannot be read; the other tables go on" % word)
                code = SOURCE
                continue
            print("%s: %d rows, %d files written" % ((table,) + lake.write(table)))
        if config["buck2"]:
            import_builds(lake, config, oldest)
        lake.clean()
    if odd:
        say("left out: %d damaged command rows, %d lines of the queue" % (odd["rows"], odd["jobs"]))
    return code


def make_views(connection, config):
    """Views of tables that do not exist yet are left out."""
    import duckdb

    for name, folders in (("lake", config["lake"]), ("answers", config["answers"] or [NOTHING])):
        connection.execute("SET VARIABLE %s = %s" % (name, lake_files.literal(folders[0])))
    with open(os.path.join(HERE, "views.sql"), encoding="utf-8") as stream:
        for statement in connection.extract_statements(stream.read()):
            try:
                connection.execute(statement)
            except duckdb.CatalogException:
                continue
            except duckdb.IOException as error:
                if "No files found" not in str(error):
                    raise


def lock_connection(connection, config):
    """From here on only the files of the lake can be read."""
    folders = ", ".join(lake_files.literal(folder) for folder in config["lake"] + config["answers"])
    connection.execute("SET allowed_directories = [%s]" % folders)
    connection.execute("SET enable_external_access = false; SET lock_configuration = true")


def print_answers(connection, text):
    import duckdb

    statements = connection.extract_statements(text)
    if any(statement.type != duckdb.StatementType.SELECT for statement in statements):
        raise Stop(USAGE, "only SELECT is allowed")
    for statement in statements:
        answer = connection.execute(statement)
        print("\t".join(column[0] for column in answer.description))
        while rows := answer.fetchmany(ANSWER_ROWS):
            print("\n".join("\t".join("" if value is None else str(value) for value in row) for row in rows))


def run_ask(config, path):
    import duckdb

    if not os.path.isdir(config["lake"][0]):
        raise Stop(LAKE, "there is no lake yet")
    try:
        with open(path, encoding="utf-8") as stream:
            text = stream.read()
    except (OSError, UnicodeDecodeError):
        raise Stop(USAGE, "the query cannot be read") from None
    connection = lake_files.connect()
    make_views(connection, config)
    lock_connection(connection, config)
    try:
        print_answers(connection, text)
    except duckdb.Error as error:
        raise Stop(USAGE, "the query failed: %s" % error) from None
    return DONE


def has_duckdb():
    try:
        import duckdb
    except ImportError:
        return False
    return duckdb.__version__ == DUCKDB_PIN.partition("==")[2]


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=PROGRAM_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "%s does not start through uv, offline; nothing is changed" % DUCKDB_PIN)


def run(arguments, now):
    call = CALL.fullmatch("\0".join(arguments[1:]))
    if call is None:
        raise Stop(USAGE, "lake.py CONFIG import [--dry], CONFIG copy [--every SECONDS] or CONFIG ask FILE.sql")
    config = read_config(arguments[0])
    if call["dry"]:
        return run_dry(config, now)
    if call["copy"]:
        return run_copy(config, now, int(call["every"] or 0))
    if not has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    try:
        return run_ask(config, call["query"]) if call["query"] else run_import(config, now)
    except duckdb.Error as error:
        raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None


def main(arguments):
    try:
        return run(arguments, time.time_ns() // 1000000)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except KeyboardInterrupt:
        return DONE
    except OSError as error:
        say("a file of the lake cannot be written: %s" % (error.strerror or error))
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
