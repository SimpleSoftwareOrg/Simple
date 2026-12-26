"""disks.py CONFIG import: writes the size of folders and the wear of disks into the lake, and the wear once more as a small text file.

README.md has the words of CONFIG, the two tables and the exit codes. It measures nothing, deletes nothing and needs no rights of root.
"""

import datetime
import os
import re
import stat
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "tables")]

import disks_config
import disks_read
import lake
import lake_files
from disks_read import Odd
from lake_files import DONE, PROGRAM, SOURCE, USAGE, Stop

SECOND_MS, DAY_S = 1000, 86400
FRESH_S = 129600
WEAR_DAYS = 14
FILE_MOST = 4 * 1024 * 1024
REPORTS_MOST = 4096
REPORT_NAME = re.compile(r"([a-z0-9-]{1,32})(?:[.][A-Za-z0-9_-]{1,64})?[.]json")
START_SECONDS = 60
FLAGS = os.O_RDONLY | os.O_CLOEXEC | os.O_NONBLOCK
KEY = "concat(machine, ' ', %s, ' ', epoch_ms(time))"


def say(message):
    print("disks: " + message, file=sys.stderr)


def read_text(path):
    """(text, change time in milliseconds), both from the one open file."""
    try:
        with open(os.open(path, FLAGS), "rb") as stream:
            state = os.fstat(stream.fileno())
            content = stream.read(FILE_MOST + 1)
    except OSError:
        raise Odd("it cannot be read") from None
    if not stat.S_ISREG(state.st_mode) or len(content) > FILE_MOST:
        raise Odd("it is no file, or larger than 4 MiB")
    return content.decode("utf-8", "replace"), state.st_mtime_ns // 1000000


def is_old(at_s, now_s):
    return now_s - at_s > FRESH_S


def text_of(value):
    return "" if value is None else str(value)


def moment(at_s):
    return datetime.datetime.fromtimestamp(at_s, datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def take_watch(config, now_s):
    """(rows for the table, whether all is well). The lines hold no time, so the change time of the file is the time."""
    try:
        text, changed_ms = read_text(config.watch)
        if changed_ms > now_s * SECOND_MS + SECOND_MS:
            raise Odd("it is from the future")
        folders, missing, gaps = disks_read.folders_of(config, disks_read.read_watch(text))
    except Odd as odd:
        say("the file of the disk watch is not used: %s" % odd)
        return [], False
    for folder in folders:
        print("\t".join(("folder", folder.folder, str(folder.bytes), text_of(folder.limit_bytes), disks_read.word_of(folder))))
    for label, word in missing.items():
        print("\t".join(("folder", label, "", text_of(config.limits.get(label)), word)))
    for label in gaps:
        say("not all folders of %s were measured" % label)
    old = is_old(changed_ms // SECOND_MS, now_s)
    if old:
        say("the file of the disk watch is old: " + moment(changed_ms // SECOND_MS))
    return [(changed_ms, *folder) for folder in folders], not old and not gaps


def report_files(config):
    """([(label, path)] in the order of the names, how many reports belong to no disk of the configuration)."""
    try:
        names = sorted(name for name in os.listdir(config.reports) if name.endswith(".json"))
    except OSError:
        raise Odd("it cannot be read") from None
    if len(names) > REPORTS_MOST:
        raise Odd("it holds more than %d reports" % REPORTS_MOST)
    known = [(found[1], os.path.join(config.reports, name)) for name in names
             if (found := REPORT_NAME.fullmatch(name)) and found[1] in config.disks]
    return known, len(names) - len(known)


def read_reports(config, now_s):
    """({(label, time): Report}, whether every report was good). A name without a known label may be a serial number: it is only counted."""
    try:
        files, strange = report_files(config)
    except Odd as odd:
        say("the folder of the reports is not used: %s" % odd)
        return {}, False
    if strange:
        say("%d reports belong to no `disk` line" % strange)
    reports, good = {}, strange == 0
    for label, path in files:
        try:
            report = disks_read.read_report(read_text(path)[0], now_s)
            reports.setdefault((label, report.at_s), report)
        except Odd as odd:
            say("a report of %s is not used: %s" % (label, odd))
            good = False
    return reports, good


def take_reports(config, now_s):
    """(rows for the table, whether all is well). A disk without a fresh report is said: silence is not health."""
    reports, good = read_reports(config, now_s)
    for disk in config.disks:
        times = [at_s for label, at_s in reports if label == disk]
        word = "none" if not times else "old" if is_old(max(times), now_s) else "fresh"
        print("\t".join(("disk", disk, moment(max(times)) if times else "", word)))
        good = good and word == "fresh"
    return [(report.at_s * SECOND_MS, label, *report[1:]) for (label, _), report in sorted(reports.items())], good


def write_table(store, table, column, rows):
    """The days of these rows are written anew, together with what their files hold already."""
    if not rows:
        return
    store.read_rows(os.path.join(HERE, table + ".sql"), ([text_of(value) for value in row] for row in rows))
    key = KEY % column
    store.connection.execute("CREATE OR REPLACE TEMP TABLE added AS SELECT %s AS key FROM %s" % (key, table))
    store.add_old_rows(table, key + " NOT IN (FROM added)")
    print("%s: %d rows, %d files written" % (table, len(rows), store.write(table)[1]))


def wear_text(config, rows):
    """One line for each disk and day, the last look of the day, the oldest first. `-` is not known."""
    last = {}
    for disk, at_s, *values in sorted(rows, key=lambda row: row[1]):
        if disk in config.disks:
            last[at_s // DAY_S, disk] = (at_s, disk, values)
    return "".join("disk %s %d %s\n" % (disk, at_s, " ".join("-" if value is None else str(value) for value in values))
                   for at_s, disk, values in sorted(last.values(), key=lambda row: row[:2]))


def write_wear(store, config, machine, now_s):
    since = (now_s // DAY_S - WEAR_DAYS + 1) * DAY_S * SECOND_MS
    condition = "time >= epoch_ms(%d) AND machine IS NOT DISTINCT FROM %s" % (since, lake_files.literal(machine))
    text = wear_text(config, store.read("disks", "disk, epoch_ms(time) // 1000, used_percent, spare_percent, spare_least, errors", condition))
    try:
        with open(config.wear, encoding="ascii") as stream:
            if stream.read() == text:
                return
    except (FileNotFoundError, UnicodeDecodeError):
        pass
    fresh = config.wear + ".new"
    with open(fresh, "w", encoding="ascii", newline="\n") as stream:
        stream.write(text)
    lake_files.put(fresh, config.wear)


def run(path, now_s):
    config = disks_config.read_config(path)
    lake_config = lake.read_config(config.lake)
    folder, machine = lake_config["lake"][0], (lake_config["machine"] or [None])[0]
    lake_files.check_room(folder, lake_config["free"][0])
    folders, folders_good = take_watch(config, now_s) if config.watch else ([], True)
    disks, disks_good = take_reports(config, now_s) if config.reports else ([], True)
    with lake_files.open_lake(folder):
        lake.lake_builds.check_size(folder, lake_config["most"][0])
        store = lake_files.Lake(folder, lake_files.connect())
        store.set(machine=machine)
        write_table(store, "folders", "folder", folders)
        write_table(store, "disks", "disk", disks)
        if config.wear:
            write_wear(store, config, machine, now_s)
        store.clean()
    return DONE if folders_good and disks_good else SOURCE


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, capture_output=True, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "DuckDB does not start through uv, offline; nothing is changed")


def run_with_duckdb(arguments, now_s):
    if len(arguments) != 2 or arguments[1] != "import":
        raise Stop(USAGE, "disks.py CONFIG import")
    if not lake.has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    try:
        return run(arguments[0], now_s)
    except duckdb.Error as error:
        raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None


def main(arguments, now_s):
    try:
        return run_with_duckdb(arguments, now_s)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError as error:
        say("a file cannot be written: %s" % (error.strerror or "unknown"))
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], time.time_ns() // 1000000000))
