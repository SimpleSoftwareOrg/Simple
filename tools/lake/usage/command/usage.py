"""usage.py CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY: share, reset and forecast of every limit window.

Reads the usage histories that CONFIG names, keeps their samples in STATE_DIRECTORY/limits.tsv, runs usage-windows of
PROGRAM_DIRECTORY and writes windows.tsv. README.md has the words of CONFIG, the columns and the exit codes.
"""

import collections
import datetime
import fcntl
import json
import os
import re
import stat
import subprocess
import sys
import time

DONE, USAGE, CONFIG, STATE, SOURCE, OUTPUT, BUSY = 0, 1, 2, 3, 4, 6, 7
WINDOWS = {"sd": "seven_day", "fh": "five_hour"}
TEXT = re.compile(r"[ -~]{0,64}")
NAME = re.compile(r"[ -~]{1,64}")
WORD = re.compile(r"[!-~]{1,64}")
ACCOUNT = re.compile(r"[!-~]{1,32}")
NUMBER = re.compile(r"0|[1-9][0-9]{0,18}")
TIME_MOST = 2**63 - 1
SHARE_MOST = 2**32 - 1
LIMIT_COLUMNS = 8
PROGRAM_SECONDS = 60
HEADER = ("ACCOUNT", "WINDOW", "USED", "RESET", "POINTS/H", "EMPTY AT", "STATE", "NEWEST")

Config = collections.namedtuple("Config", "histories anchors")


class Stop(Exception):
    """The run ends here, with an exit code and a message."""

    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class BadSource(Exception):
    """One source cannot be used; the others go on."""


def say(message):
    print("usage: " + message, file=sys.stderr)


def limit_line(account, window, time_ms, share="", reset="", source=""):
    return "\t".join((account, "", window, str(time_ms), str(share), str(reset), "0", source))


def read_history(config, words):
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]):
        raise ValueError("history ACCOUNT FILE")
    config.histories.append((words[0], os.path.expanduser(words[1])))


def read_reset(config, words):
    parts = words[1].split() if len(words) == 2 else []
    if len(parts) != 2 or not ACCOUNT.fullmatch(words[0]) or not WORD.fullmatch(parts[0]):
        raise ValueError("reset ACCOUNT WINDOW TIME")
    at_ms = time_from(parts[1])
    config.anchors.append(limit_line(words[0], WINDOWS.get(parts[0], parts[0]), at_ms, reset=at_ms,
                                     source="configuration"))


def time_from(text):
    try:
        moment = datetime.datetime.strptime(text, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=datetime.timezone.utc)
    except ValueError:
        raise ValueError("a time looks like 2026-01-02T03:04:05Z") from None
    if moment.timestamp() < 0:
        raise ValueError("a time before 1970")
    return int(moment.timestamp()) * 1000


CONFIG_WORDS = {"history": read_history, "reset": read_reset}


def read_config(path):
    try:
        with open(path, encoding="utf-8") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    config = Config([], [])
    for number, line in enumerate(lines, 1):
        words = line.split(None, 2)
        if not words or words[0].startswith("#"):
            continue
        if words[0] not in CONFIG_WORDS:
            raise Stop(CONFIG, "configuration line %d: unknown word" % number)
        try:
            CONFIG_WORDS[words[0]](config, [word.strip() for word in words[1:]])
        except ValueError as error:
            raise Stop(CONFIG, "configuration line %d: %s" % (number, error)) from None
    return config


def is_whole(value, most):
    return type(value) is int and 0 <= value <= most


def share_of(percent):
    if type(percent) not in (int, float) or not 0 <= percent <= SHARE_MOST // 10000:
        return None
    return round(percent * 10000)


def sample_lines(account, sample):
    """The limit lines of one sample; None stands for a value that is no share or no window name."""
    if not isinstance(sample, dict) or not is_whole(sample.get("t"), TIME_MOST) or not isinstance(sample.get("u"), dict):
        return [None]
    lines = []
    for name, percent in sample["u"].items():
        window, share = WINDOWS.get(name, name), share_of(percent)
        good = NAME.fullmatch(window) and share is not None
        lines.append(limit_line(account, window, sample["t"], share, source="history") if good else None)
    return lines


def history_samples(path):
    try:
        with open(path, "rb") as stream:
            samples = json.load(stream)["samples"]
    except (OSError, ValueError, KeyError, TypeError, RecursionError):
        raise BadSource("cannot be read as a usage history") from None
    if not isinstance(samples, list):
        raise BadSource("cannot be read as a usage history")
    owners = {str(sample["org"]) for sample in samples if isinstance(sample, dict) and "org" in sample}
    if len(owners) > 1:
        raise BadSource("holds samples of more than one account")
    return samples


def collect(config):
    """All limit lines of the sources, and whether every source could be read."""
    found, whole = set(), True
    for number, (account, path) in enumerate(config.histories, 1):
        try:
            lines = [line for sample in history_samples(path) for line in sample_lines(account, sample)]
        except BadSource as error:
            say("history %d (%s) %s; the others go on" % (number, account, error))
            whole = False
            continue
        odd = lines.count(None)
        if odd:
            say("history %d (%s): %d odd values left out" % (number, account, odd))
        found.update(line for line in lines if line is not None)
    return found, whole


def is_limit(line):
    columns = line.split("\t")
    if len(columns) != LIMIT_COLUMNS or not all(TEXT.fullmatch(columns[place]) for place in (0, 1, 2, 7)):
        return False
    account, _, window, time_ms, share, reset, refused, _ = columns
    if len(account) > 32 or not window or not NUMBER.fullmatch(time_ms) or refused not in ("0", "1"):
        return False
    numbers = ((time_ms, TIME_MOST), (share, SHARE_MOST), (reset, TIME_MOST))
    return all(text == "" or (NUMBER.fullmatch(text) and int(text) <= most) for text, most in numbers)


def order_of(line):
    account, _, window, time_ms = line.split("\t")[:4]
    return account, window, int(time_ms), line


def text_of(lines):
    return "".join(line + "\n" for line in sorted(lines, key=order_of))


def read_limits(path):
    try:
        with open(path, "rb") as stream:
            text = stream.read().decode("ascii")
    except FileNotFoundError:
        return set(), ""
    except (OSError, UnicodeDecodeError):
        raise Stop(STATE, "limits.tsv cannot be read; nothing is changed") from None
    lines = text.split("\n")
    if lines.pop() != "":
        raise Stop(STATE, "limits.tsv has no end of line at its end; nothing is changed")
    for number, line in enumerate(lines, 1):
        if not is_limit(line):
            raise Stop(STATE, "limits.tsv line %d is damaged; nothing is changed" % number)
    return set(lines), text


def replace(path, text):
    """The file has the old or the new text at every moment, never a part."""
    temporary = path + ".new"
    try:
        with open(temporary, "w", encoding="ascii", newline="\n") as stream:
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
        directory = os.open(os.path.dirname(path), os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(directory)
        finally:
            os.close(directory)
    except OSError:
        raise Stop(OUTPUT, "%s cannot be written" % os.path.basename(path)) from None


def open_state(path):
    """Makes the state folder when it is missing, and takes its lock; the caller keeps the lock file open."""
    os.umask(0o077)
    try:
        if not os.path.isdir(path):
            os.mkdir(path, 0o700)
        if stat.S_IMODE(os.stat(path).st_mode) != 0o700:
            raise Stop(STATE, "the state folder must have mode 0700")
        lock = open(os.path.join(path, "lock"), "ab")
    except OSError:
        raise Stop(STATE, "the state folder cannot be used") from None
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        lock.close()
        raise Stop(BUSY, "another run is at work; nothing is changed") from None
    return lock


def run_windows(directory, now_ms, text):
    program = os.path.join(directory, "usage-windows")
    try:
        done = subprocess.run([program, str(now_ms)], input=text.encode("ascii"), stdout=subprocess.PIPE,
                              timeout=PROGRAM_SECONDS, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(OUTPUT, "usage-windows did not run to its end") from None
    if done.returncode != 0:
        raise Stop(OUTPUT, "usage-windows ended with code %d" % done.returncode)
    return done.stdout.decode("ascii")


def tenths(text):
    """Parts per million as percent, without zeros at the end."""
    return ("%d.%04d" % divmod(int(text), 10000)).rstrip("0").rstrip(".")


def clock(text):
    try:
        return datetime.datetime.fromtimestamp(int(text) // 1000).strftime("%Y-%m-%d %H:%M")
    except (ValueError, OverflowError, OSError):
        return "far away"


def shown(line):
    account, window, used, reset, inferred, rate, early, late, state, newest = line.split("\t")
    ends = "%s to %s" % (clock(early), clock(late) if late else "open") if early else "-"
    return (account, window, tenths(used) + "%" if used else "-",
            clock(reset) + (" inferred" if inferred == "1" else "") if reset else "-",
            tenths(rate) if rate else "-", ends, state, clock(newest) if newest else "-")


def print_table(text):
    rows = [HEADER] + [shown(line) for line in text.splitlines()]
    widths = [max(len(row[place]) for row in rows) for place in range(len(HEADER))]
    for row in rows:
        print("  ".join(cell.ljust(width) for cell, width in zip(row, widths)).rstrip())


def run(arguments, now_ms):
    config_path, state, programs = arguments
    config = read_config(config_path)
    state = os.path.abspath(state)
    with open_state(state):
        limits = os.path.join(state, "limits.tsv")
        old, old_text = read_limits(limits)
        new, whole = collect(config)
        text = text_of(old | new)
        if text != old_text:
            replace(limits, text)
        windows = run_windows(programs, now_ms, text_of(old | new | set(config.anchors)))
        replace(os.path.join(state, "windows.tsv"), windows)
        print_table(windows)
    return DONE if whole else SOURCE


def main(arguments):
    if len(arguments) != 3:
        say("usage.py CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY")
        return USAGE
    try:
        return run(arguments, time.time_ns() // 1000000)
    except Stop as stop:
        say(str(stop))
        return stop.code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
