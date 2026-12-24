"""The folder of the lake: its lock, its room, and one Parquet file per table and day."""

import contextlib
import fcntl
import filecmp
import glob
import os
import stat
import sys

DONE, USAGE, CONFIG, LAKE, SOURCE, FULL, PROGRAM, BUSY = range(8)
GIGABYTE = 10**9
HERE = os.path.dirname(os.path.abspath(__file__))
DAY_OF_ROW = "strftime(time, '%Y%m%d')"


class Stop(Exception):
    """The run ends here, with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def say(message):
    print("lake: " + message, file=sys.stderr)


def check_room(folder, gigabytes):
    """There is no folder yet at the first run, so the one above it is asked."""
    while not os.path.isdir(folder):
        folder = os.path.dirname(folder)
    room = os.statvfs(folder)
    if room.f_bavail * room.f_frsize < gigabytes * GIGABYTE:
        raise Stop(FULL, "less than %d GB are free; nothing is changed" % gigabytes)


@contextlib.contextmanager
def open_lake(folder, lock_name="lock"):
    """Makes the folder when it is missing, and holds its lock."""
    os.umask(0o077)
    try:
        os.makedirs(folder, mode=0o700, exist_ok=True)
        if stat.S_IMODE(os.stat(folder).st_mode) != 0o700:
            raise Stop(LAKE, "the lake folder must have mode 0700")
        lock = open(os.path.join(folder, lock_name), "ab")
    except OSError:
        raise Stop(LAKE, "the lake folder cannot be used") from None
    with lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            raise Stop(BUSY, "another run is at work; nothing is changed") from None
        yield


def sync(path):
    file = os.open(path, os.O_RDONLY | os.O_CLOEXEC)
    try:
        os.fsync(file)
    finally:
        os.close(file)


def put(fresh, path):
    """The file has the old or the new content at every moment. Its folder and the one above may be new."""
    folder = os.path.dirname(path)
    os.makedirs(folder, exist_ok=True)
    sync(fresh)
    os.replace(fresh, path)
    for changed in (folder, os.path.dirname(folder), os.path.dirname(os.path.dirname(folder))):
        sync(changed)


def literal(text):
    return "NULL" if text is None else "'" + text.replace("'", "''") + "'"


def write_parquet(connection, query, path):
    connection.execute("COPY (%s) TO %s (FORMAT parquet, COMPRESSION zstd)" % (query, literal(path)))


def connect():
    """One thread: the same rows give the same bytes."""
    import duckdb

    connection = duckdb.connect()
    connection.execute("SET threads = 1; SET temp_directory = ''")
    return connection


class Lake:
    """A connection with temporary tables, and the files made from them. A file is made in `work` and renamed when it is whole."""

    def __init__(self, folder, connection):
        self.folder = folder
        self.connection = connection
        os.makedirs(self.work(""), exist_ok=True)
        self.clean()

    def work(self, name):
        return os.path.join(self.folder, "work", name)

    def clean(self):
        for name in os.listdir(self.work("")):
            os.unlink(self.work(name))

    def set(self, **values):
        for name, value in values.items():
            self.connection.execute("SET VARIABLE %s = %s" % (name, literal(value)))

    def run(self, name):
        with open(os.path.join(HERE, name), encoding="utf-8") as stream:
            self.connection.execute(stream.read())

    def read_rows(self, name, rows):
        """Runs the SQL file `name`, which finds the rows in the variable `rows`."""
        with open(self.work("rows"), "w", encoding="utf-8", newline="\n") as stream:
            for row in rows:
                stream.write("\t".join(row) + "\n")
        self.set(rows=self.work("rows"))
        self.run(name)

    def path(self, table, day):
        return os.path.join(self.folder, table, day[:4] + "-" + day[4:6], "%s-%s.parquet" % (table, day))

    def days(self, table):
        return self.connection.execute("SELECT %s AS day, count(*) FROM %s GROUP BY day ORDER BY day" % (DAY_OF_ROW, table)).fetchall()

    def read(self, table, columns, condition="true"):
        """Rows from the files of a table; none when it has no file yet."""
        pattern = os.path.join(self.folder, table, "*", table + "-*.parquet")
        if not glob.glob(pattern):
            return []
        return self.connection.execute("SELECT %s FROM read_parquet(%s) WHERE %s" % (columns, literal(pattern), condition)).fetchall()

    def add_old_rows(self, table, condition):
        """For each day of the temporary table also the rows of its file for which the condition holds."""
        for day, _ in self.days(table):
            path = self.path(table, day)
            if os.path.exists(path):
                self.connection.execute("INSERT INTO %s BY NAME FROM read_parquet(%s) WHERE %s" % (table, literal(path), condition))

    def write(self, table):
        """The number of rows and of files that changed. A file with the same content stays as it is."""
        days, fresh, written = self.days(table), self.work("day.parquet"), 0
        for day, _ in days:
            write_parquet(self.connection, "FROM %s WHERE %s = '%s' ORDER BY ALL" % (table, DAY_OF_ROW, day), fresh)
            path = self.path(table, day)
            if not (os.path.exists(path) and filecmp.cmp(fresh, path, shallow=False)):
                put(fresh, path)
                written += 1
        return sum(count for _, count in days), written
