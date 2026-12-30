"""measures.py CONFIG import [--dry]: writes what machines, steps and taps measured into the lake, by day and by minute, and removes it
at its end date.

README.md has the words of CONFIG, the tables and the exit codes.
"""

import collections
import contextlib
import json
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "tables")]

import lake
import lake_files
import measures_batch
import measures_names as names
import measures_rows
from lake_files import CONFIG, DONE, LAKE, PROGRAM, SOURCE, USAGE, Stop

KEEP = {"machine": 14, "minute": 731, "trace": 14, "few": 90, "use": 30, "rest": 14}
HUBS = 16
KEEP_MOST = 3650
START_SECONDS = 60
Config = collections.namedtuple("Config", "lake program hubs keep")


def say(message):
    print("measures: " + message, file=sys.stderr)


def fitting(pattern, text):
    if not re.fullmatch(pattern, text):
        raise ValueError
    return text


def a_path(text):
    return os.path.normpath(fitting(r"/[^\0]*", os.path.expanduser(text)))


def a_hub(text):
    number, _, folder = text.partition(" ")
    return int(fitting(r"[1-9][0-9]{0,2}", number)), a_path(folder.strip())


def an_end(text):
    word, days = text.split()
    if word not in KEEP or int(fitting(r"[1-9][0-9]{0,3}", days)) > KEEP_MOST:
        raise ValueError
    return word, int(days)


WORDS = {"lake": (a_path, 1), "measureprint": (a_path, 1), "files": (a_hub, HUBS), "keep": (an_end, len(KEEP))}


def read_lines(path):
    try:
        with open(path, encoding="utf-8") as stream:
            return stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None


def fits_together(found, keep):
    hubs = found["files"]
    return (found["lake"] and found["measureprint"] and hubs and len(dict(hubs)) == len(hubs) and len({folder for _, folder in hubs}) == len(hubs)
            and len(dict(found["keep"])) == len(found["keep"]) and keep["few"] >= keep["trace"] and keep["minute"] >= keep["machine"])


def read_config(path):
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
            raise Stop(CONFIG, "configuration line %d: an unknown word, a wrong value or one line too many" % number) from None
    keep = KEEP | dict(found["keep"])
    if not fits_together(found, keep):
        raise Stop(CONFIG, "the lines of the configuration do not fit together, see README.md")
    return Config(found["lake"][0], found["measureprint"][0], sorted(found["files"]), keep)


class Marks:
    """What was read of each file of the hub, one small text for each day of files. Without it the rows would come twice."""

    def __init__(self, folder):
        self.folder = folder

    def read(self, day):
        try:
            with open(os.path.join(self.folder, names.mark_file(day)), encoding="utf-8") as stream:
                marks = json.load(stream)
        except FileNotFoundError:
            return {}
        except ValueError:
            marks = None
        if not isinstance(marks, dict):
            raise Stop(LAKE, "the notes of %s are damaged" % names.day_text(day))
        return marks

    def of(self, raw):
        return self.read(raw.day).get("%d/%s" % (raw.hub, raw.name), {"size": 0, "last": {}})

    def write(self, batch, raw, last):
        marks = self.read(raw.day) | {"%d/%s" % (raw.hub, raw.name): {"size": raw.size, "last": last}}
        measures_batch.write_text(batch.new(names.mark_file(raw.day)), json.dumps(marks, sort_keys=True, indent=0) + "\n")


class Run:
    def __init__(self, config, folder, now_s):
        self.config, self.folder, self.now_s = config, folder, now_s
        self.store = measures_rows.Store(folder, lake_files.connect())
        self.marks = Marks(folder)
        self.counts = collections.Counter()

    def end_machine_day(self, found):
        """R6: the minutes are stored and read back, and only then the seconds go."""
        self.keep_minutes(found)
        self.let_go(found)

    def keep_minutes(self, found):
        """Rows of the day may have gone before, so minutes that are stored win and only missing ones are added."""
        if self.store.missing_minutes(found):
            batch = measures_batch.Batch(self.folder)
            self.store.write_month(batch, found.day)
            batch.finish()
        if self.store.missing_minutes(found):
            raise Stop(PROGRAM, "the minute values of %s are not stored; the day stays" % names.day_text(found.day))

    def let_go(self, found):
        measures_batch.remove(self.folder, found.parts + found.whole + found.few)
        with contextlib.suppress(OSError):
            os.rmdir(os.path.join(self.folder, names.day_folder(found.kind, found.day)))

    def work_on(self, word, found):
        if word == "remove":
            (self.end_machine_day if found.kind == "machine" else self.let_go)(found)
            return
        batch = measures_batch.Batch(self.folder)
        if word == "shorten":
            self.store.shorten(batch, found)
        else:
            self.store.join(batch, found)
            if found.kind == "machine":
                self.store.make_minutes(batch, found)
        batch.finish()

    def tidy(self):
        for word, found in names.work_of(self.folder, self.config.keep, self.now_s):
            self.work_on(word, found)
            self.counts[word] += 1
        measures_batch.remove(self.folder, names.old_files(self.folder, self.config.keep, self.now_s))

    def take_kind(self, batch, raw, kind, last):
        """Reads the new rows of one kind. `last` holds the highest number of each writer and is brought up to date."""
        before = [last.get("%s %d" % (kind, writer), 0) for writer in (1, 2)]
        path = batch.work("rows")
        measures_rows.print_rows(self.config.program, kind, raw.path, before[1 if kind == "closed" else 0], path)
        measures_rows.check_columns(kind, path)
        for writer, number in self.store.load(raw, kind, path).items():
            last["%s %d" % (kind, writer)] = max(number, before[writer - 1])
        first_day = self.now_s // names.DAY_S - names.last_days(self.config.keep, kind)
        over = self.store.leave_out(kind, before, first_day)
        return self.store.write_parts(batch, raw, kind), over

    def take_file(self, raw):
        """All kinds of one file, or nothing of it. Its size was read before: what is written meanwhile comes the next time."""
        mark = self.marks.of(raw)
        if raw.size == mark["size"] or raw.size < names.SMALLEST:
            return
        batch, last, counts = measures_batch.Batch(self.folder), dict(mark["last"]), collections.Counter(files=1)
        try:
            for kind in names.KINDS:
                rows, over = self.take_kind(batch, raw, kind, last)
                counts.update(rows=rows, over=over)
        except measures_rows.Odd as odd:
            say("file %s of %d is passed over: %s" % (raw.name, raw.hub, odd))
            self.counts["odd"] += 1
            batch.drop()
            return
        os.unlink(batch.work("rows"))
        self.marks.write(batch, raw, last)
        batch.finish()
        self.counts.update(counts)

    def take_all(self):
        for hub, folder in self.config.hubs:
            try:
                files = names.raw_files(hub, folder, self.now_s)
            except OSError:
                say("the folder of `files %d` cannot be read; the others go on" % hub)
                self.counts["odd"] += 1
                continue
            for raw in files:
                self.take_file(raw)


def run_import(config, now_s):
    lake_config = lake.read_config(config.lake)
    folder = lake_config["lake"][0]
    with lake_files.open_lake(folder, "measure.lock"):
        measures_batch.recover(folder)
        work = Run(config, folder, now_s)
        work.tidy()
        lake_files.check_room(folder, lake_config["free"][0])
        lake.lake_builds.check_size(folder, lake_config["most"][0])
        work.take_all()
    counts = work.counts
    print("%d files read, %d rows added, %d rows too old; days: %d joined, %d shortened, %d removed" % (
        counts["files"], counts["rows"], counts["over"], counts["join"], counts["shorten"], counts["remove"]))
    return SOURCE if counts["odd"] else DONE


def run_dry(config, now_s):
    folder = lake.read_config(config.lake)["lake"][0]
    for word, found in names.work_of(folder, config.keep, now_s):
        if word == "remove":
            print("\n".join("remove " + name for name in found.parts + found.whole + found.few))
        if word == "shorten":
            print("shorten " + names.day_folder(found.kind, found.day))
    for name in names.old_files(folder, config.keep, now_s):
        print("remove " + name)
    return DONE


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


def run(arguments, now_s):
    if arguments[1:] not in (["import"], ["import", "--dry"]):
        raise Stop(USAGE, "measures.py CONFIG import [--dry]")
    config = read_config(arguments[0])
    if arguments[2:]:
        return run_dry(config, now_s)
    if not lake.has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    try:
        return run_import(config, now_s)
    except duckdb.Error as error:
        raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None


def main(arguments, now_s):
    try:
        return run(arguments, now_s)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError as error:
        say("a file of the lake cannot be written: %s" % (error.strerror or "unknown"))
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], time.time_ns() // 1000000000))
