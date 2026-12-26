"""usage.py [--parquet] CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY: limits, tokens and list prices of every account.

Reads the usage histories, transcripts, event streams, databases and session files that CONFIG names, keeps what they say
in tables of STATE_DIRECTORY, runs the programs of PROGRAM_DIRECTORY (usage-windows, usage-collect, usage-report, usage-gaps)
and prints the result.
README.md has the words of CONFIG, the tables and the exit codes.
"""

import collections
import contextlib
import datetime
import fcntl
import hashlib
import json
import os
import re
import sqlite3
import stat
import subprocess
import sys
import time
import urllib.parse

DONE, USAGE, CONFIG, STATE, SOURCE, DUCKDB, OUTPUT, BUSY = range(8)
WINDOWS = {"sd": "seven_day", "fh": "five_hour"}
TEXT = re.compile(r"[ -~]{0,64}")
NAME = re.compile(r"[ -~]{1,64}")
WORD = re.compile(r"[!-~]{1,64}")
ACCOUNT = re.compile(r"[!-~]{1,32}")
NUMBER = re.compile(r"0|[1-9][0-9]{0,18}")
TIME_MOST = 2**63 - 1
SHARE_MOST = 2**32 - 1
LIMIT_COLUMNS = 8
OWNER_COLUMNS = 3
PROGRAM_SECONDS = 60
COLLECT_SECONDS = 3600
METER_SECONDS = 20
DATABASE_SECONDS = 10
DAY_MS = 86400000
DAYS_SHOWN = 7
SESSIONS_SHOWN = 20
EXPORT_AGAIN_MS = 2 * DAY_MS
SESSION_KEYS = ("cliSessionId", "lastAssistantCliSessionId")
UNFIT = re.compile(rb"[\x00-\x1f\x7f]")
PATH_MOST = 512
FIRST_LINE_MOST = 2**20
STREAM_FILE = b"events.jsonl"
EXPORT = re.compile(r"[0-9a-f]{64}\t(?:0|[1-9][0-9]{0,18})\t(?:0|[1-9][0-9]{0,18})")
HERE = os.path.dirname(os.path.abspath(__file__))
PRICES = os.path.join(HERE, os.pardir, "price", "prices.tsv")
DUCKDB_PIN = "duckdb==2.0.1"
HEADER = ("ACCOUNT", "WINDOW", "USED", "RESET", "POINTS/H", "EMPTY AT", "STATE", "NEWEST")

TOKENS_HEADER = ("ANSWERS", "FRESH", "CACHE READ", "WRITE 5M", "WRITE 1H", "TEXT", "THINKING", "LIST PRICE", "UNPRICED",
                 "PARTIAL")
GAPS_HEADER = ("ACCOUNT", "WEEKLY WINDOW", "POINTS USED", "NOT EXPLAINED", "AT ANSWERS WITHOUT ACCOUNT", "STATE")
MESSAGES = """
SELECT id, session_id, json_extract(data, '$.time.completed'), json_extract(data, '$.modelID'),
       json_extract(data, '$.tokens.input'), json_extract(data, '$.tokens.cache.read'),
       json_extract(data, '$.tokens.cache.write'), json_extract(data, '$.tokens.output'),
       json_extract(data, '$.tokens.reasoning')
FROM message WHERE time_created >= ? AND json_extract(data, '$.role') = 'assistant'
"""
PARQUET = """
import os, sys
import duckdb
sql, rows, folder = sys.argv[1:]
connection = duckdb.connect()
connection.execute("SET VARIABLE answers = '" + rows.replace("'", "''") + "'")
connection.execute(open(sql, encoding="utf-8").read())
os.makedirs(folder, exist_ok=True)
for (day,) in connection.execute("SELECT DISTINCT day FROM answers ORDER BY day").fetchall():
    path = os.path.join(folder, day + ".parquet")
    connection.execute("SET VARIABLE day = '" + day + "'")
    connection.execute("COPY (FROM answers_of_day()) TO '" + path.replace("'", "''") + ".new' (FORMAT parquet)")
    with open(path + ".new", "rb") as stream:
        os.fsync(stream.fileno())
    os.replace(path + ".new", path)
"""

Config = collections.namedtuple("Config", "histories anchors transcripts owners pins streams databases meters")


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


def read_history(config, text):
    words = text.split(None, 1)
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]):
        raise ValueError("history ACCOUNT FILE")
    config.histories.append((words[0], os.path.expanduser(words[1])))


def read_reset(config, text):
    words = text.split()
    if len(words) != 3 or not ACCOUNT.fullmatch(words[0]) or not WORD.fullmatch(words[1]):
        raise ValueError("reset ACCOUNT WINDOW TIME")
    at_ms = time_from(words[2])
    config.anchors.append(limit_line(words[0], WINDOWS.get(words[1], words[1]), at_ms, reset=at_ms,
                                     source="configuration"))


def read_claude(config, text):
    if not text:
        raise ValueError("claude DIRECTORY")
    config.transcripts.append(os.path.expanduser(text))


def read_owners_word(config, text):
    words = text.split(None, 1)
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]):
        raise ValueError("owners ACCOUNT DIRECTORY")
    config.owners.append((words[0], os.path.expanduser(words[1])))


def read_pin(config, text):
    words = text.split()
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]) or not WORD.fullmatch(words[1]):
        raise ValueError("pin ACCOUNT SESSION")
    if config.pins.setdefault(words[1], words[0]) != words[0]:
        raise ValueError("this session is pinned to two accounts")


def read_agy_stream(config, text):
    words = text.split(None, 1)
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]):
        raise ValueError("agy-stream ACCOUNT DIRECTORY")
    config.streams.append(("agy-stream", words[0], "-", os.path.expanduser(words[1])))


def read_opencode_stream(config, text):
    words = text.split(None, 2)
    if len(words) != 3 or not ACCOUNT.fullmatch(words[0]) or not WORD.fullmatch(words[1]):
        raise ValueError("opencode-stream ACCOUNT MODEL DIRECTORY")
    config.streams.append(("opencode-stream", words[0], words[1], os.path.expanduser(words[2])))


def read_opencode_database(config, text):
    words = text.split(None, 1)
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]):
        raise ValueError("opencode-database ACCOUNT FILE")
    config.databases.append((words[0], os.path.abspath(os.path.expanduser(words[1]))))


def read_agy_limits(config, text):
    words = text.split(None, 1)
    if len(words) != 2 or not ACCOUNT.fullmatch(words[0]):
        raise ValueError("agy-limits ACCOUNT PROGRAM")
    config.meters.append((words[0], os.path.abspath(os.path.expanduser(words[1]))))


def time_from(text):
    try:
        moment = datetime.datetime.strptime(text, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=datetime.timezone.utc)
    except ValueError:
        raise ValueError("a time looks like 2026-01-02T03:04:05Z") from None
    if moment.timestamp() < 0:
        raise ValueError("a time before 1970")
    return int(moment.timestamp()) * 1000


CONFIG_WORDS = {"history": read_history, "reset": read_reset, "claude": read_claude, "owners": read_owners_word,
                "pin": read_pin, "agy-stream": read_agy_stream, "opencode-stream": read_opencode_stream,
                "opencode-database": read_opencode_database, "agy-limits": read_agy_limits}


def read_config(path):
    try:
        with open(path, encoding="utf-8") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    config = Config([], [], [], [], {}, [], [], [])
    for number, line in enumerate(lines, 1):
        words = line.split(None, 1)
        if not words or words[0].startswith("#"):
            continue
        if words[0] not in CONFIG_WORDS:
            raise Stop(CONFIG, "configuration line %d: unknown word" % number)
        try:
            CONFIG_WORDS[words[0]](config, words[1].strip() if len(words) == 2 else "")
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


def meter_lines(account, answer, now_ms):
    """The limit lines in the usage that an Antigravity program told as JSON."""
    lines = []
    for bucket in [bucket for group in answer["command"]["data"]["groups"] for bucket in group["buckets"]]:
        if bucket.get("disabled") is True:
            continue
        left, reset = bucket["remaining_fraction"], bucket.get("reset_time")
        if type(left) not in (int, float) or not 0 <= left <= 1 or not NAME.fullmatch(bucket["id"]):
            raise ValueError
        lines.append(limit_line(account, bucket["id"], now_ms, round((1 - left) * 1000000),
                                time_from(reset) if reset else "", "agy"))
    if not lines:
        raise ValueError
    return lines


def read_meter(account, program, now_ms):
    try:
        done = subprocess.run([program, "usage", "--json"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, timeout=METER_SECONDS, check=False)
        return meter_lines(account, json.loads(done.stdout), now_ms)
    except OSError:
        raise BadSource("cannot be started") from None
    except subprocess.TimeoutExpired:
        raise BadSource("gave no answer in %d seconds" % METER_SECONDS) from None
    except (ValueError, KeyError, TypeError, AttributeError, RecursionError):
        raise BadSource("answered in another shape") from None


def collect(config, now_ms):
    """All limit lines of the sources, and whether every source could be read."""
    found, whole = set(), True
    for number, (account, program) in enumerate(config.meters, 1):
        try:
            found.update(read_meter(account, program, now_ms))
        except BadSource as error:
            say("agy-limits %d (%s) %s; the others go on" % (number, account, error))
            whole = False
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


def walk(directory):
    """The files below a directory: folder and name, as bytes. A folder that vanishes on the way is left out."""
    top = os.fsencode(directory)

    def refuse(error):
        if error.filename == top or not isinstance(error, FileNotFoundError):
            raise error
    for folder, folders, names in os.walk(top, onerror=refuse):
        folders.sort()
        for name in sorted(names):
            yield folder, name


def session_owners(config):
    """The account of each session that an app names, and whether every folder could be read."""
    found, whole, bad, disagree = {}, True, 0, set()
    for number, (account, directory) in enumerate(config.owners, 1):
        try:
            paths = [os.path.join(folder, name) for folder, name in walk(directory)
                     if name.startswith(b"local_") and name.endswith(b".json")]
        except OSError:
            say("session folder %d (%s) cannot be read; the others go on" % (number, account))
            whole = False
            continue
        for path in paths:
            sessions = sessions_of(path)
            bad += not sessions
            disagree.update(session for session in sessions if found.setdefault(session, account) != account)
    if bad:
        say("%d session files name no session" % bad)
    return found, disagree, whole


def sessions_of(path):
    try:
        with open(path, "rb") as stream:
            session_file = json.load(stream)
        found = [session_file.get(key) for key in SESSION_KEYS]
    except (OSError, ValueError, AttributeError, RecursionError):
        return []
    return [session for session in found if isinstance(session, str) and WORD.fullmatch(session)]


def is_owner(line):
    columns = line.split("\t")
    return (len(columns) == OWNER_COLUMNS and WORD.fullmatch(columns[0]) is not None
            and ACCOUNT.fullmatch(columns[1]) is not None and columns[2] in ("app", "pin"))


def join_owners(old, config):
    """Session to (account, source): a pin beats all, then what was known, then the apps in the order of the file."""
    known = dict((session, (account, source)) for session, account, source in (line.split("\t") for line in old)
                 if source == "app")
    found, disagree, whole = session_owners(config)
    for session, account in found.items():
        if known.setdefault(session, (account, "app"))[0] != account:
            disagree.add(session)
    known.update((session, (account, "pin")) for session, account in config.pins.items())
    disagree -= config.pins.keys()
    if disagree:
        say("%d sessions have more than one account in the apps; the first stays" % len(disagree))
    return known, whole


def stream_kind(path):
    """Which agent program wrote this stream: its first line tells it. Otherwise "unknown", "vanished" or "unreadable"."""
    try:
        with open(path, "rb") as stream:
            line = json.loads(stream.readline(FIRST_LINE_MOST))
    except FileNotFoundError:
        return "vanished"
    except OSError:
        return "unreadable"
    except (ValueError, RecursionError):
        return "unknown"
    if isinstance(line, dict) and isinstance(line.get("event"), str):
        return "agy-stream"
    if isinstance(line, dict) and isinstance(line.get("type"), str) and isinstance(line.get("sessionID"), str):
        return "opencode-stream"
    return "unknown"


def named_files(config):
    """Path to (kind, account, model) of every file in the configured folders, and whether all could be read."""
    found, kinds, whole = {}, {}, True
    folders = [("stream folder %d (%s)" % (number, stream[1]),) + stream
               for number, stream in enumerate(config.streams, 1)]
    folders += [("transcript folder %d" % number, "claude", "-", "-", directory)
                for number, directory in enumerate(config.transcripts, 1)]
    for label, kind, account, model, directory in folders:
        try:
            paths = [os.path.join(os.path.abspath(folder), name) for folder, name in walk(directory)
                     if (name.endswith(b".jsonl") if kind == "claude" else name == STREAM_FILE)]
        except OSError:
            say(label + " cannot be read; the others go on")
            whole = False
            continue
        for path in paths:
            if kind != "claude" and kinds.setdefault(path, stream_kind(path)) != kind:
                continue
            found.setdefault(path, (kind, account, model))
    counts = collections.Counter(kinds.values())
    if counts["unknown"]:
        say("%d files %s begin like no known stream" % (counts["unknown"], STREAM_FILE.decode("ascii")))
    if counts["unreadable"]:
        say("%d files %s cannot be read; the others go on" % (counts["unreadable"], STREAM_FILE.decode("ascii")))
    return found, whole and not counts["unreadable"]


def file_list(files):
    """The lines for usage-collect by change time and path, with the present sizes, and whether all files were reached."""
    lines, unfit, lost = [], 0, 0
    for path, (kind, account, model) in files.items():
        if UNFIT.search(path) or len(path) > PATH_MOST:
            unfit += 1
            continue
        try:
            state = os.lstat(path)
        except FileNotFoundError:
            continue
        except OSError:
            lost += 1
            continue
        if stat.S_ISREG(state.st_mode):
            changed = max(state.st_mtime_ns // 1000, 0)
            head = "%s\t%s\t%s\t%d\t%d\t%d\t" % (kind, account, model, state.st_ino, state.st_size, changed)
            lines.append((changed, path, head.encode("ascii") + path + b"\n"))
    if unfit:
        say("%d transcripts left out: a control character in the path, or more than %d bytes" % (unfit, PATH_MOST))
    if lost:
        say("%d files cannot be reached; the others go on" % lost)
    return b"".join(line[-1] for line in sorted(lines)), not lost


def message_line(row):
    """The answer line of one OpenCode message, "" when it has no tokens or no end yet, None when it is odd."""
    message, session, done_ms, model, fresh, cache_read, cache_write, text, thinking = row
    tokens = [fresh, cache_read, cache_write, 0 if cache_write == 0 else None, text, thinking]
    known = [number for number in tokens if number is not None]
    if done_ms is None or not any(known):
        return ""
    if not all(is_whole(number, TIME_MOST) for number in known + [done_ms]):
        return None
    model = "" if model is None else model
    if not all(isinstance(name, str) and TEXT.fullmatch(name) for name in (message, session, model)) or not message:
        return None
    columns = [message, "opencode", done_ms, "record", "", session, "", "", model]
    return "\t".join(str(column) for column in columns + ["" if number is None else number for number in tokens])


def export_database(database, since_ms, path):
    """Writes the answer lines of an OpenCode database, which is opened for reading only; gives the number of odd messages."""
    odd = 0
    try:
        address = "file:%s?mode=ro" % urllib.parse.quote(os.fsencode(database))
        with contextlib.closing(sqlite3.connect(address, uri=True, timeout=DATABASE_SECONDS)) as connection:
            with open(path, "w", encoding="ascii", newline="\n") as rows:
                for message in connection.execute(MESSAGES, (since_ms,)):
                    line = message_line(message)
                    odd += line is None
                    rows.write(line + "\n" if line else "")
    except sqlite3.Error:
        with contextlib.suppress(FileNotFoundError):
            os.unlink(path)
        raise BadSource("cannot be read as a database of OpenCode") from None
    except OSError:
        raise Stop(OUTPUT, "%s cannot be written" % os.path.basename(path)) from None
    return odd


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


def read_table(path, is_line, torn=False):
    """The lines of a table as a set, and its text; a missing table is empty, a torn end may be allowed."""
    name = os.path.basename(path)
    try:
        with open(path, "rb") as stream:
            text = stream.read().decode("ascii")
    except FileNotFoundError:
        return set(), ""
    except (OSError, UnicodeDecodeError):
        raise Stop(STATE, "%s cannot be read; no table is changed" % name) from None
    lines = text.split("\n")
    if lines.pop() != "" and not torn:
        raise Stop(STATE, "%s has no end of line at its end; no table is changed" % name)
    for number, line in enumerate(lines, 1):
        if not is_line(line):
            raise Stop(STATE, "%s line %d is damaged; no table is changed" % (name, number))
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


def run_program(directory, name, arguments, text=b"", seconds=PROGRAM_SECONDS, good=(0,)):
    try:
        done = subprocess.run([os.path.join(directory, name)] + arguments, input=text, capture_output=True,
                              timeout=seconds, check=False)
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(OUTPUT, "%s did not run to its end" % name) from None
    if done.returncode not in good:
        raise Stop(STATE if done.returncode == 3 else OUTPUT, "%s ended with code %d" % (name, done.returncode))
    return done


def run_windows(directory, now_ms, text):
    return run_program(directory, "usage-windows", [str(now_ms)], text.encode("ascii")).stdout.decode("ascii")


def run_collect(directory, state, listing):
    """Adds the new answers of the listed transcripts; tells whether all of them could be read."""
    done = run_program(directory, "usage-collect", [state], listing, COLLECT_SECONDS, (0, 4))
    counts = dict(re.findall(r"^([a-z-]+) ([0-9]+)$", done.stderr.decode("ascii", "replace"), re.MULTILINE))
    doubts = ["%s %s" % (counts[word], word) for word in ("unreadable", "different", "odd", "malformed", "too-long")
              if counts.get(word, "0") != "0"]
    if doubts:
        say("transcripts: " + ", ".join(doubts))
    if counts.get("marks-ignored", "0") != "0":
        say("the marks could not be used; all transcripts were read again")
    return done.returncode == 0


def run_report(directory, state):
    run_program(directory, "usage-report", [state, PRICES])
    with open(os.path.join(state, "tokens.tsv"), encoding="ascii") as stream:
        return [line.split("\t") for line in stream.read().splitlines()]


def run_gaps(directory, state, now_ms):
    """How much of each weekly window was used while no counted answer of its account ran."""
    done = run_program(directory, "usage-gaps", [state, str(now_ms)])
    outside = re.search(r"^outside ([0-9]+)$", done.stderr.decode("ascii", "replace"), re.MULTILINE)
    if outside and outside[1] != "0":
        say("%s answers lie outside of the last 400 days; they explain no use" % outside[1])
    with open(os.path.join(state, "gaps.tsv"), encoding="ascii") as stream:
        return [line.split("\t") for line in stream.read().splitlines()]


def run_duckdb(code, arguments):
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", DUCKDB_PIN]
    try:
        done = subprocess.run(command + ["python", "-I", "-c", code] + arguments, stdin=subprocess.DEVNULL,
                              stdout=subprocess.DEVNULL, stderr=None if arguments else subprocess.DEVNULL,
                              timeout=COLLECT_SECONDS, check=False)
    except (OSError, subprocess.TimeoutExpired):
        return False
    return done.returncode == 0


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


def print_table(rows):
    widths = [max(len(row[place]) for row in rows) for place in range(len(rows[0]))]
    for row in rows:
        print("  ".join(cell.ljust(width) for cell, width in zip(row, widths)).rstrip())


def dollars(micro):
    return "$%d.%02d" % divmod((int(micro) + 5000) // 10000, 100) if micro else "-"


def weight(row):
    """Orders by list price, then by tokens."""
    return int(row[9] or 0), sum(int(text or 0) for text in row[3:9])


def print_tokens(rows, now_ms):
    first = datetime.datetime.fromtimestamp((now_ms - (DAYS_SHOWN - 1) * DAY_MS) // 1000, datetime.timezone.utc)
    days = sorted(row for row in rows if row[0] == "day" and row[1] >= first.strftime("%Y-%m-%d"))
    parts = [("DAY (UTC)", days)]
    for title, dimension, most in (("MODEL", "model", None), ("ACCOUNT", "account", None),
                                   ("SESSION", "session", SESSIONS_SHOWN), ("AGENT TYPE", "agent_type", None)):
        parts.append((title, sorted((row for row in rows if row[0] == dimension), key=weight, reverse=True)[:most]))
    for title, part in parts:
        print()
        print_table([(title,) + TOKENS_HEADER] + [
            (row[1], row[2]) + tuple(text or "-" for text in row[3:9]) + (dollars(row[9]), row[10], row[11]) for row in part])
    print("\nList prices, not what was paid. Runs of the factory are not in these numbers unless their streams lie in a\n"
          "configured folder.")


def print_gaps(rows):
    if not rows:
        return
    print()
    print_table([GAPS_HEADER] + [(account, window) + tuple(tenths(points) if points else "-" for points in sums) + (state,)
                                 for account, window, *sums, state in rows])
    print("\nNot explained: a weekly limit went down while no counted answer of the account ran. The number is a lower bound: one\n"
          "small answer explains a large rise, and use just before a drop is invisible. Possible causes: use on another\n"
          "machine, sessions without an owner, runs of the factory whose streams are not configured.")


def with_accounts(refusals, owners):
    """The refusals whose session has an account, as limit lines with that account."""
    found, lost = set(), 0
    for line in refusals:
        account, session, rest = line.split("\t", 2)
        account = account or owners.get(session, ("",))[0]
        if account:
            found.add("\t".join((account, session, rest)))
        else:
            lost += 1
    return found, lost


class State:
    """The tables of the state folder that this script keeps."""

    def __init__(self, path):
        self.path = path
        self.texts = {}
        self.limits = {line for line in self.read("limits.tsv", is_limit) if not line.endswith("\ttranscript")}
        self.owner_lines = self.read("owners.tsv", is_owner)
        self.read("refusals.tsv", is_limit, torn=True)

    def read(self, name, is_line, torn=False):
        lines, self.texts[name] = read_table(os.path.join(self.path, name), is_line, torn)
        return lines

    def write(self, name, text):
        if text != self.texts[name]:
            replace(os.path.join(self.path, name), text)
            self.texts[name] = text

    def join_refusals(self, owners):
        """All limits: the samples, and each refusal once under the account of its session."""
        refusals = self.read("refusals.tsv", is_limit, torn=True)
        self.write("refusals.tsv", text_of(refusals))
        found, lost = with_accounts(refusals, owners)
        self.write("limits.tsv", text_of(self.limits | found))
        return self.limits | found, lost


def size_of(path):
    try:
        return os.path.getsize(path)
    except OSError:
        return 0


class Exports:
    """The rows of the OpenCode databases for one run, and until when each database was read by a good run."""

    def __init__(self, state):
        self.state = state
        self.table = os.path.join(state, "exports.tsv")
        self.answers = os.path.join(state, "answers.tsv")
        self.files = {}
        try:
            lines = [line.split("\t") for line in read_table(self.table, EXPORT.fullmatch)[0]]
        except Stop:
            lines = None
        if lines is None or any(int(size) > size_of(self.answers) for _, _, size in lines):
            say("exports.tsv does not fit answers.tsv; the databases are read from their start")
            replace(self.table, "")
        self.times = {key: int(until) for key, until, _ in lines or []} if size_of(self.table) else {}

    def add(self, databases, now_ms):
        """Exports what is new since the last good run and the 2 days before it; tells whether all could be read."""
        whole = True
        for number, (account, database) in enumerate(databases, 1):
            key = hashlib.sha256(os.fsencode(database)).hexdigest()
            path = os.path.join(self.state, "opencode-%d.rows" % number)
            try:
                odd = export_database(database, max(self.times.get(key, 0) - EXPORT_AGAIN_MS, 0), path)
            except BadSource as error:
                say("opencode-database %d (%s) %s; the others go on" % (number, account, error))
                whole = False
                continue
            if odd:
                say("opencode-database %d (%s): %d odd messages left out" % (number, account, odd))
            self.files[os.fsencode(path)] = ("rows", account, "-")
            self.times[key] = now_ms
        return whole

    def remove(self):
        for path in self.files:
            os.unlink(path)

    def keep(self):
        size = size_of(self.answers)
        replace(self.table, "".join("%s\t%d\t%d\n" % (key, self.times[key], size) for key in sorted(self.times)))


def run_tokens(config, path, programs, now_ms):
    """Collects all answers of the configured files and databases; tells whether all of them could be read.

    The files get their sizes before the databases are read: a message that ends in between then waits for the next run,
    where the database comes first and gives it its model.
    """
    files, found = named_files(config)
    listing, reached = file_list(files)
    exports = Exports(path)
    exported = exports.add(config.databases, now_ms)
    try:
        read = run_collect(programs, path, file_list(exports.files)[0] + listing)
    finally:
        exports.remove()
    if read and config.databases:
        exports.keep()
    return exported and found and reached and read


def write_parquet(state):
    arguments = [os.path.join(HERE, "usage.sql"), os.path.join(state, "answers.tsv"), os.path.join(state, "parquet")]
    if not os.path.exists(arguments[1]):
        return
    if not run_duckdb(PARQUET, arguments):
        raise Stop(OUTPUT, "DuckDB could not write the Parquet files")


def has_answers(config):
    return bool(config.transcripts or config.streams or config.databases)


def run_locked(config, path, programs, now_ms):
    state = State(path)
    new, whole = collect(config, now_ms)
    state.limits |= new
    owners, owners_whole = join_owners(state.owner_lines, config)
    state.write("owners.tsv", "".join("%s\t%s\t%s\n" % ((session,) + owners[session]) for session in sorted(owners)))
    limits, lost = state.join_refusals(owners)
    if has_answers(config):
        whole = run_tokens(config, path, programs, now_ms) and whole
        limits, lost = state.join_refusals(owners)
    if lost:
        say("%d refused calls belong to no known account; `owners` or `pin` can name it" % lost)
    windows = run_windows(programs, now_ms, text_of(limits | set(config.anchors)))
    replace(os.path.join(path, "windows.tsv"), windows)
    print_table([HEADER] + [shown(line) for line in windows.splitlines()])
    if has_answers(config):
        print_tokens(run_report(programs, path), now_ms)
        print_gaps(run_gaps(programs, path, now_ms))
    return DONE if whole and owners_whole else SOURCE


def run(arguments, now_ms, parquet=False):
    config_path, state, programs = arguments
    config = read_config(config_path)
    if parquet and not has_answers(config):
        raise Stop(CONFIG, "--parquet needs a line in the configuration that names transcripts, streams or a database")
    if parquet and not run_duckdb("import duckdb", []):
        raise Stop(DUCKDB, "%s does not start through uv, offline; nothing is changed" % DUCKDB_PIN)
    state = os.path.abspath(state)
    with open_state(state):
        code = run_locked(config, state, programs, now_ms)
        if parquet:
            write_parquet(state)
    return code


def main(arguments):
    parquet = "--parquet" in arguments
    arguments = [argument for argument in arguments if argument != "--parquet"]
    if len(arguments) != 3:
        say("usage.py [--parquet] CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY")
        return USAGE
    try:
        return run(arguments, time.time_ns() // 1000000, parquet)
    except Stop as stop:
        say(str(stop))
        return stop.code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
