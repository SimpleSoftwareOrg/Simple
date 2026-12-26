"""The names of the files, the days, and what is to be done with a day now. Nothing here opens a file or needs DuckDB."""

import calendar
import collections
import contextlib
import datetime
import os
import re
import time

DAY_S = 86400
DAY_US = DAY_S * 1000000
WAIT_S = 600
HISTORY_DAYS = 90
SMALLEST = 64
MEASURE, MARKS, MONTHS = "measure", "measure/marks", "minute/machine"
WHOLE, FEW = "day.parquet", "few.parquet"
CLASSES = {"machine": ("machine",), "trace": ("step", "wire", "tap"), "use": ("visit", "seen", "trouble"),
           "rest": ("source", "count", "lost", "closed")}
CLASS_OF = {kind: word for word, kinds in CLASSES.items() for kind in kinds}
KINDS = tuple(CLASS_OF)
LAST = {"machine": "minute", "trace": "few", "use": "use", "rest": "rest"}
RAW = re.compile(r"m-([0-9]{8}T[0-9]{6})-([1-9][0-9]{0,9})\.raw")
PART = re.compile(r"part-[1-9][0-9]{0,2}-[0-9]{8}T[0-9]{6}-[1-9][0-9]{0,9}-[12]-[0-9]{1,20}-[0-9]{1,20}\.parquet")
DAY = re.compile(r"[0-9]{4}-[0-9]{2}-[0-9]{2}")
MONTH = re.compile(r"([0-9]{4}-[0-9]{2})\.parquet")
MARK = re.compile(r"([0-9]{4}-[0-9]{2}-[0-9]{2})\.json")
EPOCH = datetime.date(1970, 1, 1)

Raw = collections.namedtuple("Raw", "hub name path size stamp start day")
Found = collections.namedtuple("Found", "kind day parts whole few")


def day_text(day):
    return (EPOCH + datetime.timedelta(days=day)).isoformat()


def day_of(text):
    """The number of the day since 1970, or None: `2026-02-30` is no day."""
    with contextlib.suppress(ValueError):
        return (datetime.date.fromisoformat(text) - EPOCH).days
    return None


def last_day_of(month):
    year, number = int(month[:4]), int(month[5:])
    return day_of("%s-%02d" % (month, calendar.monthrange(year, number)[1])) if 1 <= number <= 12 and year else None


def is_over(day, days, now_s):
    """Each row is kept at least so many days: they count from the end of its day."""
    return now_s >= (day + 1 + days) * DAY_S


def last_days(keep, kind):
    return keep[LAST[CLASS_OF[kind]]]


def entries(folder):
    """What lies in a folder of ours; nothing when it is not there."""
    try:
        with os.scandir(folder) as found:
            return sorted(found, key=lambda entry: entry.name)
    except (FileNotFoundError, NotADirectoryError):
        return []


def files_like(form, folder):
    return [entry.name for entry in entries(folder) if form.fullmatch(entry.name) and entry.is_file(follow_symlinks=False)]


def read_raw(hub, entry):
    """A file of the hub, or None for every other name and for one that the hub removed just now."""
    found = RAW.fullmatch(entry.name)
    if not found or not entry.is_file(follow_symlinks=False):
        return None
    try:
        at_s, size = calendar.timegm(time.strptime(found[1], "%Y%m%dT%H%M%S")), entry.stat().st_size
    except (ValueError, FileNotFoundError):
        return None
    return Raw(hub, entry.name, entry.path, size, found[1], int(found[2]), at_s // DAY_S)


def raw_files(hub, folder, now_s):
    """The files that may still be read, by name. An error of the folder goes to the caller: a missing folder is not an empty one."""
    with os.scandir(folder) as found:
        files = [read_raw(hub, entry) for entry in found]
    return sorted(raw for raw in files if raw and not is_over(raw.day, HISTORY_DAYS, now_s))


def day_folder(kind, day):
    return "%s/%s/%s" % (MEASURE, kind, day_text(day))


def month_file(day):
    return "%s/%s.parquet" % (MONTHS, day_text(day)[:7])


def mark_file(day):
    return "%s/%s.json" % (MARKS, day_text(day))


def look(lake, kind, day):
    folder = day_folder(kind, day)
    names = files_like(re.compile(r".*"), os.path.join(lake, folder))
    parts = [folder + "/" + name for name in names if PART.fullmatch(name)]
    whole, few = ([folder + "/" + name] if name in names else [] for name in (WHOLE, FEW))
    return Found(kind, day, parts, whole, few)


def days_of(lake, kind):
    """The days of a kind that hold files of ours, the oldest first."""
    days = [day_of(entry.name) for entry in entries(os.path.join(lake, MEASURE, kind))
            if DAY.fullmatch(entry.name) and entry.is_dir(follow_symlinks=False)]
    found = [look(lake, kind, day) for day in days if day is not None]
    return [one for one in found if one.parts or one.whole or one.few]


def due(found, keep, now_s):
    """`remove`, `shorten`, `join` or nothing."""
    word = CLASS_OF[found.kind]
    if is_over(found.day, keep["machine"] if word == "machine" else last_days(keep, found.kind), now_s):
        return "remove"
    if word == "trace" and is_over(found.day, keep["trace"], now_s):
        return "shorten" if found.parts or found.whole else ""
    return "join" if found.parts and now_s >= (found.day + 1) * DAY_S + WAIT_S else ""


def work_of(lake, keep, now_s):
    return [(word, found) for kind in KINDS for found in days_of(lake, kind) if (word := due(found, keep, now_s))]


def old_files(lake, keep, now_s):
    """Months of minute values, and notes about files of the hub that are not read any more."""
    months = [(name, last_day_of(name[:7]), keep["minute"]) for name in files_like(MONTH, os.path.join(lake, MONTHS))]
    marks = [(name, day_of(name[:10]), HISTORY_DAYS) for name in files_like(MARK, os.path.join(lake, MARKS))]
    return [folder + "/" + name for folder, names in ((MONTHS, months), (MARKS, marks))
            for name, day, days in names if day is not None and is_over(day, days, now_s)]
