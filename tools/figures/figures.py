"""figures.py OUT [--windows FILE] [--meter FOLDER]...: the tables accounts.tsv and machines.tsv for a screen.

FILE is windows.tsv of tools/lake/usage/command, a FOLDER is the OUT of one `hwmeter keep`. Each table is written beside
its place in OUT and moved there whole. Exit 0: both tables written. Exit 1: usage. Exit 2: OUT cannot be written.
Exit 3: an input is missing or cannot be used; the message names it, and a table without input stays as it was.
"""

import os
import re
import sys
import time

DONE, USAGE, OUTPUT, INPUT = range(4)
ACCOUNT_HEAD = (
    "account window used_ppm start_ms start_certain speed_ppm_per_hour early_end_ms late_end_ms state newest_ms"
).split()
MACHINE_HEAD = (
    "machine newest_ms cpu_size mem_size_kib curve_end_ms cpu_permille mem_permille read_kib write_kib net_in_kib "
    "net_out_kib cpu_heat disk0_size_kib disk0_free_kib disk1_size_kib disk1_free_kib"
).split()
PLACE = {
    "at_ms": 0, "span_ms": 1, "fold": 2, "machine": 4, "cpu_size": 5, "cpu_free": 8, "mem_size": 11, "mem_free": 14,
    "read_kib": 33, "write_kib": 35, "net_in_kib": 38, "net_out_kib": 39, "cpu_heat": 40, "disk0_size_kib": 44,
    "disk0_free_kib": 45, "disk1_size_kib": 51, "disk1_free_kib": 52, "whole": 58,
}
FIELDS = 59
WORDS = ("fold", "machine")
SHOWN = MACHINE_HEAD[7:]
NUMBER = re.compile(r"0|[1-9][0-9]{0,18}")
WORD = re.compile(r"[!-~]([ -~]{0,62}[!-~])?")
STATE = re.compile(r"[a-z][a-z-]{0,31}")
MACHINE = re.compile(r"[a-z0-9-]{1,32}")
FILE = re.compile(r"hw1([sm])-[0-9]{8}T[0-9]{9}\.csv")
SLOTS = 60
SLOT_MS = 10000
MOST_ROWS = 256
MOST_BYTES = 65536
TAIL_BYTES = 2**20
MOST_FILES = 64


class Missing(Exception):
    """An input is not there or cannot be used; its table is not written."""


def number(text):
    """The value of a field, None when it is empty: not known is never 0."""
    if text == "":
        return None
    if not NUMBER.fullmatch(text):
        raise ValueError(text)
    return int(text)


def account_row(line, place):
    """One row of the accounts from one line of windows.tsv; every empty field stays empty."""
    fields = line.split("\t")
    if len(fields) != len(ACCOUNT_HEAD):
        raise Missing("line %d has %d columns, not %d" % (place, len(fields), len(ACCOUNT_HEAD)))
    account, window, used, start, inferred, speed, early, late, state, newest = fields
    good = all(field == "" or NUMBER.fullmatch(field) for field in (used, start, speed, early, late, newest))
    names = WORD.fullmatch(account) and WORD.fullmatch(window) and STATE.fullmatch(state)
    if not good or not names or inferred not in ("", "0", "1"):
        raise Missing("line %d is not a line of usage-windows" % place)
    certain = {"": "", "0": "1", "1": "0"}[inferred]
    return (account, window, used, start, certain, speed, early, late, state, newest)


def account_rows(path):
    try:
        with open(path, encoding="ascii", newline="\n") as stream:
            text = stream.read()
    except (OSError, UnicodeDecodeError) as error:
        raise Missing("it cannot be read (%s)" % type(error).__name__) from None
    if text and not text.endswith("\n"):
        raise Missing("its last line has no end")
    return [account_row(line, place) for place, line in enumerate(text.split("\n")[:-1], 1)]


def meter_line(text):
    """The needed values of one line of hwmeter, None for the header, a cut line or a damaged one."""
    fields = text.split(",")
    if len(fields) != FIELDS or fields[PLACE["whole"]] != "1":
        return None
    try:
        line = {name: fields[place] if name in WORDS else number(fields[place]) for name, place in PLACE.items()}
    except ValueError:
        return None
    if line["at_ms"] is None or line["span_ms"] is None or not MACHINE.fullmatch(line["machine"]):
        return None
    return line


def end_of(path):
    """The lines at the end of a file, oldest first. Only whole lines count."""
    with open(path, "rb") as stream:
        size = stream.seek(0, os.SEEK_END)
        start = max(0, size - TAIL_BYTES)
        stream.seek(start)
        texts = stream.read(TAIL_BYTES).decode("ascii", "replace").split("\n")
    texts = texts[1 if start else 0:-1]
    return [line for line in map(meter_line, texts) if line is not None]


def files_of(folder, kind):
    """The newest files of one kind, newest first; the time in the name sorts them."""
    names = [name for name in os.listdir(folder) if FILE.fullmatch(name) and name[3] == kind]
    return [os.path.join(folder, name) for name in sorted(names, reverse=True)[:MOST_FILES]]


def newest_minute(folder):
    for path in files_of(folder, "m"):
        means = [line for line in end_of(path) if line["fold"] == "mean"]
        if means:
            return means[-1]
    raise Missing("it has no line of a minute")


def seconds_since(folder, machine, begin):
    """All lines of a second that ended after `begin`."""
    found = []
    for path in files_of(folder, "s"):
        lines = [line for line in end_of(path) if line["fold"] == "one" and line["machine"] == machine]
        found += [line for line in lines if line["at_ms"] > begin]
        if lines and lines[0]["at_ms"] <= begin:
            break
    return found


def share(lines, size, free):
    """What was used, in thousandths of the size, over all lines in which both are known; None without one."""
    known = [line for line in lines if line[size] is not None and line[free] is not None]
    whole = sum(line[size] * line["span_ms"] for line in known)
    used = sum(max(0, line[size] - line[free]) * line["span_ms"] for line in known)
    return used * 1000 // whole if whole else None


def text_of(value):
    return "" if value is None else str(value)


def curve(lines, end, size, free):
    """60 numbers of 10 seconds each, the last one ends at `end`. A slot without a known line is empty."""
    slots = [[] for _ in range(SLOTS)]
    for line in lines:
        place = SLOTS - 1 - (end - line["at_ms"]) // SLOT_MS
        if 0 <= place < SLOTS:
            slots[place].append(line)
    return ",".join(text_of(share(slot, size, free)) for slot in slots)


def machine_row(folder, now_ms):
    end = now_ms // SLOT_MS * SLOT_MS
    try:
        newest = newest_minute(folder)
        lines = seconds_since(folder, newest["machine"], end - SLOTS * SLOT_MS)
    except OSError as error:
        raise Missing("it cannot be read (%s)" % type(error).__name__) from None
    row = [newest["machine"], newest["at_ms"], newest["cpu_size"], newest["mem_size"], end]
    row += [curve(lines, end, "cpu_size", "cpu_free"), curve(lines, end, "mem_size", "mem_free")]
    return tuple(text_of(value) for value in row + [newest[name] for name in SHOWN])


def table_text(head, rows):
    text = "".join("\t".join(row) + "\n" for row in [head, *rows])
    if len(rows) > MOST_ROWS or len(text) > MOST_BYTES:
        raise Missing("it gives %d rows in %d bytes, more than a screen takes" % (len(rows), len(text)))
    return text


def replace(folder, name, text):
    """The file has the old or the new text at every moment, never a part."""
    temporary = os.path.join(folder, "." + name + ".new")
    with open(temporary, "w", encoding="ascii", newline="\n") as stream:
        stream.write(text)
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(temporary, os.path.join(folder, name))


def machine_rows(folders, now_ms, say):
    """One row for each machine by name. A folder without figures is named, the others go on."""
    rows, lost = {}, False
    for folder in folders:
        try:
            row = machine_row(folder, now_ms)
        except Missing as error:
            say("meter folder %s: %s" % (folder, error))
            lost = True
            continue
        if row[0] not in rows or int(rows[row[0]][1]) < int(row[1]):
            rows[row[0]] = row
    if not rows:
        raise Missing("no machine has figures")
    return [rows[name] for name in sorted(rows)], lost


def write_accounts(out, path, say):
    if path is None:
        say("accounts.tsv is not written: no --windows was given")
        return False
    try:
        text = table_text(ACCOUNT_HEAD, account_rows(path))
    except Missing as error:
        say("accounts.tsv is not written: %s: %s" % (path, error))
        return False
    replace(out, "accounts.tsv", text)
    return True


def write_machines(out, folders, now_ms, say):
    if not folders:
        say("machines.tsv is not written: no --meter was given")
        return False
    try:
        rows, lost = machine_rows(folders, now_ms, say)
        text = table_text(MACHINE_HEAD, rows)
    except Missing as error:
        say("machines.tsv is not written: %s" % error)
        return False
    replace(out, "machines.tsv", text)
    return not lost


def read_call(arguments):
    """OUT, the file of the windows and the folders of the meters; None for a wrong call."""
    if not arguments or arguments[0].startswith("-") or len(arguments) % 2 == 0:
        return None
    windows, meters = [], []
    for word, value in zip(arguments[1::2], arguments[2::2], strict=True):
        if word not in ("--windows", "--meter"):
            return None
        (windows if word == "--windows" else meters).append(value)
    if len(windows) > 1:
        return None
    return arguments[0], windows[0] if windows else None, meters


def main(arguments, now_ms, say):
    call = read_call(arguments)
    if call is None:
        say(__doc__.split("\n", 1)[0])
        return USAGE
    out, windows, meters = call
    try:
        accounts = write_accounts(out, windows, say)
        machines = write_machines(out, meters, now_ms, say)
    except OSError as error:
        say("%s cannot be written (%s)" % (out, type(error).__name__))
        return OUTPUT
    return DONE if accounts and machines else INPUT


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], time.time_ns() // 1000000, lambda text: print(text, file=sys.stderr)))
