"""Reads the lines of the disk watch and the reports of `smartctl --json`. Pure: text goes in, numbers come out. What is not given is None."""

import collections
import json
import re

from disks_config import NAME, OTHER

COUNT = r"(0|[1-9][0-9]{0,18})"
FOLDER = r"([0-9a-f]{16})"
FREE = re.compile(r"dk1 F ([0-7]) ([02]) %s %s %s [^ ]+ [.]" % (COUNT, COUNT, COUNT))
SIZE = re.compile(r"dk1 S ([0-7]) ([0-3]) %s %s %s %s %s %s [01] [01] (%s) [.]" % (FOLDER, COUNT, COUNT, COUNT, COUNT, COUNT, NAME))
FOUND = re.compile(r"dk1 N ([0-7]) %s [01] [01] (%s) [.]" % (FOLDER, NAME))
GONE = re.compile(r"dk1 G ([0-7]) %s [.]" % FOLDER)
END = re.compile(r"dk1 E ([0-7]) %s ([01]) [.]" % COUNT)
LARGEST = 2**63 - 1
NVME = "nvme_smart_health_information_log"
NVME_UNIT = 512000
NOT_READ = 3
NOT_MEASURED, NOT_THERE = "not-measured", "not-there"

Watch = collections.namedtuple("Watch", "sizes found unreadable done")
Folder = collections.namedtuple("Folder", "folder bytes files limit_bytes whole")
Report = collections.namedtuple("Report", "at_s used_percent written_bytes errors hours temperature spare_percent spare_least passed")


class Odd(Exception):
    """This source cannot be used. The words never hold a part of it: it may have a serial number or a path."""


def take_line(watch, line):
    """One line that is no END line. Of a folder or a root that stands there twice the last line counts."""
    if size := SIZE.fullmatch(line):
        watch.sizes[size[1], size[3]] = (int(size[1]), size[9], int(size[4]), int(size[6]), size[2] == "0")
    elif found := FOUND.fullmatch(line):
        watch.found[found[1], found[2]] = (int(found[1]), found[3])
    elif free := FREE.fullmatch(line):
        (watch.unreadable.add if free[2] == "2" else watch.unreadable.discard)(int(free[1]))
    elif not GONE.fullmatch(line):
        raise Odd("a line is damaged")


def read_watch(text):
    """All lines or none: the last one is the END line, with the number of folder lines before it."""
    *lines, last, tail = text.split("\n") if text.count("\n") else ("", "")
    end = END.fullmatch(last)
    if tail or not end:
        raise Odd("its last line is no whole END line")
    if int(end[2]) != sum(line[4:5] in ("S", "N", "G") for line in lines):
        raise Odd("its END line does not fit to the lines before")
    watch = Watch({}, {}, set(), end[3] == "1")
    for line in lines:
        take_line(watch, line)
    return watch


def open_labels(folders, watch):
    """The labels of which something may be missing: a folder that was seen and not measured, or that could not be looked for."""
    measured = {(root, name) for root, name, _, _, _ in watch.sizes.values()}
    unsure = {folders.get(place, OTHER) for key, place in watch.found.items() if key not in watch.sizes}
    unsure |= {label for (root, name), label in folders.items()
               if (root, name) not in measured and (not watch.done or root in watch.unreadable)}
    return unsure | ({OTHER} if watch.unreadable or not watch.done else set())


def folders_of(config, watch):
    """(a Folder for each measured label, a word for each other label of the configuration, the labels of the configuration with a gap)."""
    sums, unsure = {}, open_labels(config.folders, watch)
    for root, name, size, files, whole in watch.sizes.values():
        label = config.folders.get((root, name), OTHER)
        before = sums.get(label, (0, 0, label not in unsure))
        sums[label] = (before[0] + size, before[1] + files, before[2] and whole)
    if any(max(size, files) > LARGEST for size, files, _ in sums.values()):
        raise Odd("a sum is larger than 64 bits")
    rows = [Folder(label, size, files, config.limits.get(label), whole) for label, (size, files, whole) in sorted(sums.items())]
    asked = set(config.folders.values()) | set(config.limits)
    words = {label: NOT_MEASURED if label in unsure else NOT_THERE for label in sorted(asked - set(sums))}
    return rows, words, sorted(asked & unsure)


def word_of(folder):
    """A size that is only a least one can prove `over`, never `below`."""
    if folder.limit_bytes is None:
        return "no-limit"
    if folder.bytes > folder.limit_bytes:
        return "over"
    return "below" if folder.whole else "not-known"


def at(value, *keys):
    for key in keys:
        value = value.get(key) if isinstance(value, dict) else None
    return value


def whole(value, least=0):
    """The number, or None for all that is no whole number from `least` to the largest of 64 bits. In Python True is a number too."""
    return value if type(value) is int and least <= value <= LARGEST else None


def first_known(*values):
    return next((value for value in values if value is not None), None)


def times(count, unit):
    return None if count is None or unit is None else whole(count * unit)


def rows_in(value):
    return [row for row in value if isinstance(row, dict)] if isinstance(value, list) else []


def statistic(report, page, offset):
    """One value of the device statistics of a SATA disk; the disk itself says whether it is valid."""
    values = [row for part in rows_in(at(report, "ata_device_statistics", "pages")) if part.get("number") == page
              for row in rows_in(part.get("table")) if row.get("offset") == offset and at(row, "flags", "valid") is True]
    return whole(values[0].get("value")) if values else None


def values_of(report):
    log, sector = at(report, NVME), whole(at(report, "logical_block_size"), 1)
    passed = at(report, "smart_status", "passed")
    return (
        first_known(whole(at(report, "endurance_used", "current_percent")), whole(at(log, "percentage_used"))),
        first_known(times(whole(at(log, "data_units_written")), NVME_UNIT), times(statistic(report, 1, 24), sector)),
        first_known(whole(at(log, "media_errors")), statistic(report, 4, 8)),
        first_known(whole(at(report, "power_on_time", "hours")), whole(at(log, "power_on_hours"))),
        first_known(whole(at(report, "temperature", "current"), -100), whole(at(log, "temperature"), -100)),
        first_known(whole(at(report, "spare_available", "current_percent")), whole(at(log, "available_spare"))),
        first_known(whole(at(report, "spare_available", "threshold_percent")), whole(at(log, "available_spare_threshold"))),
        passed if isinstance(passed, bool) else None)


def read_report(text, now_s):
    """The time is the one inside the report: the name of a file and its change time say nothing about the disk."""
    try:
        report = json.loads(text)
    except (ValueError, RecursionError):
        raise Odd("it is no JSON") from None
    version, status = at(report, "json_format_version"), whole(at(report, "smartctl", "exit_status"))
    if not isinstance(version, list) or version[:1] != [1] or status is None:
        raise Odd("it is no report of smartctl in form 1")
    if status & NOT_READ:
        raise Odd("smartctl could not open the disk")
    at_s, values = whole(at(report, "local_time", "time_t"), 1), values_of(report)
    if at_s is None or at_s > now_s:
        raise Odd("it has no time, or one in the future")
    if all(value is None for value in values[:-1]):
        raise Odd("it holds no value of the disk")
    return Report(at_s, *values)
