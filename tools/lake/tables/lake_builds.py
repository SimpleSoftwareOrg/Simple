"""Buck2 logs: copies them while they are there, reads the copies into the tables `builds` and `actions`, and removes old copies."""

import calendar
import collections
import contextlib
import itertools
import json
import os
import re
import shutil
import subprocess
import threading
import time

import lake_files
from lake_files import FULL, GIGABYTE, PROGRAM, Stop

LEVELS = 6
READ_SECONDS = 600
DAY_SECONDS = 86400
FRESH = "new_events.pb.zst"
UNREADABLE = "unreadable.tsv"
CUT_OFF = b"stream did not finish"
LOG = re.compile(r"([0-9]{8}-[0-9]{6})_([a-z][a-z0-9-]{0,31})_([0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12})_events\.pb\.zst")

Log = collections.namedtuple("Log", "name path at command build")


def entries(folder):
    """What lies in a folder. One that vanished, is a link or cannot be read is empty."""
    try:
        with os.scandir(folder) as found:
            return [] if os.path.islink(folder) else sorted(found, key=lambda entry: entry.name)
    except OSError:
        return []


def folders_in(folder):
    return [entry.path for entry in entries(folder) if entry.is_dir(follow_symlinks=False)]


def logs_in(folder):
    """The regular files whose names have exactly the form of a Buck2 log. Time and build id come from the name."""
    for entry in entries(folder):
        found = LOG.fullmatch(entry.name)
        if found and entry.is_file(follow_symlinks=False):
            with contextlib.suppress(ValueError):
                yield Log(entry.name, entry.path, calendar.timegm(time.strptime(found[1], "%Y%m%d-%H%M%S")), found[2], found[3])


def found_logs(folder, levels=LEVELS):
    """The logs of all output folders below. One with logs is not searched any deeper: it is large."""
    logs = list(logs_in(os.path.join(folder, "log")))
    if logs or levels == 1:
        return logs
    return [log for path in folders_in(folder) for log in found_logs(path, levels - 1)]


def raw_logs(lake_folder):
    """The copies, the oldest first."""
    months = [path for path in folders_in(os.path.join(lake_folder, "raw")) if re.fullmatch(r"[0-9]{4}-[0-9]{2}", os.path.basename(path))]
    return [log for month in months for log in logs_in(month)]


def is_old(log, days, now):
    return log.at < now // 1000 - days * DAY_SECONDS


def old_logs(lake_folder, days, now):
    return [log for log in raw_logs(lake_folder) if is_old(log, days, now)]


def size_of(path):
    """None when it is not there any more."""
    try:
        return os.lstat(path).st_size
    except OSError:
        return None


def check_size(lake_folder, gigabytes):
    size = sum(size_of(os.path.join(folder, name)) or 0 for folder, _, names in os.walk(lake_folder) for name in names)
    if size >= gigabytes * GIGABYTE:
        raise Stop(FULL, "the lake holds %d GB or more; nothing is added" % gigabytes)


@contextlib.contextmanager
def shown(program, path):
    """The log as lines of JSON on `stdout`. They hold command lines and output, so they only go through this pipe."""
    try:
        process = subprocess.Popen([program, "log", "show", path], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except OSError:
        raise Stop(PROGRAM, "the program of `buck2` cannot be started") from None
    killer = threading.Timer(READ_SECONDS, process.kill)
    killer.start()
    try:
        with process:
            try:
                yield process
            finally:
                process.stdout.close()
                process.errors = process.stderr.read()
    finally:
        killer.cancel()


def is_end(line):
    """Whether this is the end of the command. A command that prints such words has them in quotes that are escaped."""
    if b'"SpanEnd"' not in line or b'"Command"' not in line:
        return False
    try:
        return "Command" in json.loads(line)["Event"]["data"]["SpanEnd"]["data"]
    except (ValueError, KeyError, TypeError):
        return False


def is_unfinished(program, path):
    """A log grows while its command runs, and for a moment after it. One that the program cannot read for another reason is not
    unfinished: it is kept as it is."""
    with shown(program, path) as process:
        ends = sum(is_end(line) for line in process.stdout)
    return CUT_OFF in process.errors or (ends == 0 and process.returncode == 0)


class Copier:
    """`waiting` holds the sizes of the unfinished logs: one is looked at again only when its size is another."""

    def __init__(self, lake_folder, program, folders, days):
        self.lake_folder, self.program, self.folders, self.days = lake_folder, program, folders, days
        self.fresh = os.path.join(lake_folder, "raw", FRESH)
        self.waiting = {}

    def look(self, now):
        """The number of new copies."""
        os.makedirs(os.path.dirname(self.fresh), exist_ok=True)
        known = {log.build for log in raw_logs(self.lake_folder)}
        waiting, copied = {}, 0
        for log in [log for folder in self.folders for log in found_logs(folder)]:
            if log.build in known or is_old(log, self.days, now):
                continue
            size = size_of(log.path)
            if size != self.waiting.get(log.path) and self.copy(log):
                known.add(log.build)
                copied += 1
            elif size is not None:
                waiting[log.path] = size
        self.waiting = waiting
        return copied

    def copy(self, log):
        """Copied first and looked at then: the folder of a log can go at any moment."""
        try:
            with open(log.path, "rb") as source:
                with open(self.fresh, "wb") as target:
                    shutil.copyfileobj(source, target)
        except FileNotFoundError:
            return False
        if is_unfinished(self.program, self.fresh):
            os.unlink(self.fresh)
            return False
        lake_files.put(self.fresh, os.path.join(self.lake_folder, "raw", log.name[:4] + "-" + log.name[4:6], log.name))
        return True


def read_unreadable(path):
    """{build id: the version of the program that could not read its log}"""
    try:
        with open(path, encoding="utf-8") as stream:
            return dict(line.rstrip("\n").split("\t") for line in stream)
    except FileNotFoundError:
        return {}


def version_of(program):
    try:
        done = subprocess.run([program, "--version"], capture_output=True, text=True, timeout=READ_SECONDS, check=True)
        return done.stdout.split("\n")[0]
    except (OSError, subprocess.SubprocessError):
        raise Stop(PROGRAM, "the program of `buck2` does not say its version") from None


class Builds:
    """Adds the logs that are not in the tables yet. The actions of a day are written before its builds, so a stop between the two
    is repaired: the build is not in its table, and its actions replace those that are there."""

    def __init__(self, lake, program):
        self.lake, self.program = lake, program
        self.version = version_of(program)
        self.path = os.path.join(lake.folder, UNREADABLE)

    def add(self):
        """(new builds, changed files, logs that cannot be read)"""
        logs = {log.build: log for log in raw_logs(self.lake.folder)}
        known = read_unreadable(self.path)
        bad = {build: version for build, version in known.items() if build in logs}
        done = {build for (build,) in self.lake.read("builds", "build")}
        fresh = [log for log in logs.values() if log.build not in done and bad.get(log.build) != self.version]
        written = 0
        for _, day in itertools.groupby(fresh, key=lambda log: log.name[:8]):
            self.lake.run("builds.sql")
            for log in day:
                bad.pop(log.build, None)
                if not self.read(log):
                    bad[log.build] = self.version
            written += self.write_day()
        if bad != known:
            self.write_unreadable(bad)
        return len(fresh) - sum(log.build in bad for log in fresh), written, len(bad)

    def read(self, log):
        import duckdb

        connection = self.lake.connection
        connection.execute("BEGIN")
        with shown(self.program, log.path) as process:
            self.lake.set(log="/dev/fd/%d" % process.stdout.fileno(), build=log.build, command=log.command)
            try:
                self.lake.run("build_log.sql")
                whole = connection.execute("SELECT count(*) FROM builds WHERE build = getvariable('build')").fetchone() == (1,)
            except duckdb.Error:
                whole = False
        whole = whole and process.returncode == 0
        connection.execute("COMMIT" if whole else "ROLLBACK")
        return whole

    def write_day(self):
        self.lake.connection.execute("CREATE OR REPLACE TEMP TABLE added AS SELECT build FROM builds")
        written = 0
        for table in ("actions", "builds"):
            self.lake.add_old_rows(table, "build NOT IN (FROM added)")
            written += self.lake.write(table)[1]
        return written

    def write_unreadable(self, bad):
        with open(self.lake.work(UNREADABLE), "w", encoding="utf-8") as stream:
            stream.writelines("%s\t%s\n" % (build, bad[build]) for build in sorted(bad))
        lake_files.put(self.lake.work(UNREADABLE), self.path)
