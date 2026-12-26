"""Keeps rows, alarms and the time of the last look in one private folder, so that a restart goes on where the last run ended."""

import fcntl
import os

BLOCK = 1 << 16
COLUMNS = 11
ROWS = "rows"
ALARMS = "alarms.tsv"
LAST = "last"
DAY_FILE = ROWS + "/commands-%s.tsv"


class State:
    """Only one run works on a folder: the lock is held until the program ends. Raises BlockingIOError when another one holds it."""

    def __init__(self, folder):
        self.folder = folder
        os.makedirs(folder, mode=0o700, exist_ok=True)
        if os.stat(folder).st_mode & 0o077:
            raise PermissionError("others may read it")
        self.lock = os.open(self.path("lock"), os.O_RDWR | os.O_CREAT | os.O_CLOEXEC, 0o600)
        try:
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            self.close()
            raise
        os.makedirs(self.path(ROWS), mode=0o700, exist_ok=True)
        self.written = {}

    def close(self):
        os.close(self.lock)

    def path(self, name):
        return os.path.join(self.folder, name)

    def rows(self, oldest):
        """The rows of all day files from the day `oldest` (yyyymmdd) on. A torn last line is cut from the file."""
        for name in sorted(os.listdir(self.path(ROWS))):
            if DAY_FILE % oldest <= ROWS + "/" + name:
                cut_torn_line(self.path(ROWS + "/" + name))
                for line in read_lines(self.path(ROWS + "/" + name)):
                    row = line.split("\t")
                    if len(row) == COLUMNS and row[2].isdecimal() and (row[8] == "" or row[8].isdecimal()):
                        yield row

    def alarms(self):
        if not os.path.exists(self.path(ALARMS)):
            return []
        cut_torn_line(self.path(ALARMS))
        return read_lines(self.path(ALARMS))

    def last(self):
        """The time of the last whole look, or None."""
        try:
            text = "".join(read_lines(self.path(LAST)))
        except FileNotFoundError:
            return None
        return int(text) if text.isdecimal() else None

    def append(self, name, lines):
        """Adds lines to a file. They are safe only after `sync`."""
        if name not in self.written:
            self.written[name] = os.open(self.path(name), os.O_WRONLY | os.O_APPEND | os.O_CREAT | os.O_CLOEXEC, 0o600)
        write_all(self.written[name], "".join(line + "\n" for line in lines).encode("utf-8"))

    def sync(self):
        for name in list(self.written):
            os.fsync(self.written[name])
            os.close(self.written.pop(name))
        self.sync_folder(ROWS)
        self.sync_folder("")

    def sync_folder(self, name):
        folder = os.open(self.path(name), os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC)
        try:
            os.fsync(folder)
        finally:
            os.close(folder)

    def mark(self, now):
        """The look at the time `now` is whole: its rows and alarms are safe."""
        fresh = os.open(self.path(LAST + ".new"), os.O_WRONLY | os.O_CREAT | os.O_TRUNC | os.O_CLOEXEC, 0o600)
        try:
            write_all(fresh, b"%d\n" % now)
            os.fsync(fresh)
        finally:
            os.close(fresh)
        os.replace(self.path(LAST + ".new"), self.path(LAST))
        self.sync_folder("")


def write_all(file, data):
    while data:
        data = data[os.write(file, data):]


def read_lines(path):
    """The whole lines of a file, without a torn last one."""
    with open(path, encoding="utf-8", errors="replace", newline="\n") as stream:
        for line in stream:
            if line.endswith("\n"):
                yield line[:-1]


def cut_torn_line(path):
    file = os.open(path, os.O_RDWR | os.O_CLOEXEC)
    try:
        size = end = os.fstat(file).st_size
        while end > 0:
            begin = max(0, end - BLOCK)
            found = os.pread(file, end - begin, begin).rfind(b"\n")
            if found >= 0:
                end = begin + found + 1
                break
            end = begin
        if end < size:
            os.ftruncate(file, end)
            os.fsync(file)
    finally:
        os.close(file)
