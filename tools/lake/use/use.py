"""use.py CONFIG build [--day YYYY-MM-DD] [--dry]
use.py CONFIG report [--from YYYY-MM-DD] [--to YYYY-MM-DD] [--current-version VER] [--kind screens|elements|breakdowns|paths|all]

README.md has the configuration words, tables, R15/R16 rules and exit codes.
"""

import collections
import datetime
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "tables")]

import lake
import lake_files
import use_batch
import use_days
import use_rules
import use_store
from lake_files import CONFIG, DONE, LAKE, PROGRAM, SOURCE, USAGE, Stop

EPOCH = datetime.date(1970, 1, 1)
DAY_S = 86400
DEFAULT_KEEP = 731
MAX_KEEP = 3650
MAX_LIMIT = 1000
MAX_ROLES = 64
MAX_PARTS = 64
MAX_PARTS_BYTES = 16 * 1024 * 1024
START_SECONDS = 60
DAY_RE = re.compile(r"[0-9]{4}-[0-9]{2}-[0-9]{2}")
VERSION_RE = re.compile(r"[A-Za-z0-9._-]{1,64}")
HEX8_RE = re.compile(r"[0-9a-f]{8}")
NAME_RE = re.compile(r"[\x21-\x7e]{1,48}")
DIGIT_RE = re.compile(r"[0-9]")

Config = collections.namedtuple("Config", "lake program limit agreed guests staff parts keep")


def say(message):
    print("use: " + message, file=sys.stderr)


def day_of(text):
    if not DAY_RE.fullmatch(text):
        raise ValueError
    return (datetime.date.fromisoformat(text) - EPOCH).days


def _a_path(text):
    path = os.path.normpath(os.path.expanduser(text))
    if not path.startswith("/") or "\0" in path:
        raise ValueError
    return path


def _a_int(text, low, high):
    if not re.fullmatch(r"[0-9]{1,4}", text):
        raise ValueError
    value = int(text)
    if value < low or value > high:
        raise ValueError
    return value


def _a_parts(text):
    version, sep, path = text.partition(" ")
    if not sep or not VERSION_RE.fullmatch(version):
        raise ValueError
    return ("" if version == "-" else version), _a_path(path.strip())


def fnv1a_hex(name):
    value = 2166136261
    for byte in name.encode("ascii"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return "%08x" % value


def read_parts_file(path):
    """Parse a `measureparts` file (`names 1` + 7 tab-separated columns). Refuse malformed files with exit 4."""
    try:
        if os.path.getsize(path) >= MAX_PARTS_BYTES:
            raise Stop(SOURCE, "parts file is larger than 16 MiB: %s" % path)
        with open(path, encoding="ascii") as stream:
            raw = stream.read()
    except (OSError, UnicodeDecodeError):
        raise Stop(SOURCE, "parts file cannot be read: %s" % path) from None
    lines = raw.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    if not lines or lines[0] != "names 1":
        raise Stop(SOURCE, "parts file must start with `names 1`: %s" % path)
    pairs = {}
    for number, line in enumerate(lines[1:], 2):
        fields = line.split("\t")
        if len(fields) != 7:
            raise Stop(SOURCE, "parts file %s line %d: expected 7 columns" % (path, number))
        screen, screen_hash, element, element_hash, elem_type, pressed, _ = fields
        for name in (screen, element):
            if not NAME_RE.fullmatch(name) or DIGIT_RE.search(name):
                raise Stop(SOURCE, "parts file %s line %d: invalid identifier" % (path, number))
        if not HEX8_RE.fullmatch(screen_hash) or screen_hash != fnv1a_hex(screen):
            raise Stop(SOURCE, "parts file %s line %d: screen hash mismatch" % (path, number))
        if not HEX8_RE.fullmatch(element_hash) or element_hash != fnv1a_hex(element):
            raise Stop(SOURCE, "parts file %s line %d: element hash mismatch" % (path, number))
        if not NAME_RE.fullmatch(elem_type) or pressed not in ("yes", "no"):
            raise Stop(SOURCE, "parts file %s line %d: invalid type or pressed flag" % (path, number))
        key = (screen, element)
        if key in pairs:
            raise Stop(SOURCE, "parts file %s line %d: duplicate screen/element pair" % (path, number))
        pairs[key] = (elem_type, pressed == "yes")
    return pairs


def _a_program(text):
    if not use_days.valid_program(text):
        raise ValueError
    return text


def _read_lines(path):
    try:
        with open(path, encoding="utf-8") as stream:
            return stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None


WORDS = {
    "lake": (_a_path, 1),
    "program": (_a_program, 1),
    "limit": (lambda text: _a_int(text, 1, MAX_LIMIT), 1),
    "agreed": (lambda text: (day_of(text), text)[1], 1),
    "guest": (lambda text: _a_int(text, 0, 255), MAX_ROLES),
    "staff": (lambda text: _a_int(text, 0, 255), MAX_ROLES),
    "parts": (_a_parts, MAX_PARTS),
    "keep": (lambda text: _a_int(text, 1, MAX_KEEP), 1),
}


def read_config(path):
    found = {word: [] for word in WORDS}
    for number, line in enumerate(_read_lines(path), 1):
        word, _, value = line.strip().partition(" ")
        if word == "" or word.startswith("#"):
            continue
        try:
            reader, most = WORDS[word]
            if len(found[word]) == most:
                raise ValueError
            found[word].append(reader(value.strip()))
        except (KeyError, ValueError):
            raise Stop(CONFIG, "configuration line %d: unknown word, invalid value or too many lines" % number) from None
    if not found["lake"]:
        raise Stop(CONFIG, "configuration needs `lake`")
    if not found["program"]:
        raise Stop(CONFIG, "configuration needs `program`")
    limit = found["limit"][0] if found["limit"] else use_rules.DEFAULT_LIMIT
    agreed = found["agreed"][0] if found["agreed"] else None
    if limit < use_rules.DEFAULT_LIMIT and not agreed:
        raise Stop(CONFIG, "limit below 5 requires `agreed YYYY-MM-DD`")
    if len(set(found["guest"])) != len(found["guest"]) or len(set(found["staff"])) != len(found["staff"]):
        raise Stop(CONFIG, "duplicate role in `guest` or `staff`")
    guests = frozenset(found["guest"])
    staff = frozenset(found["staff"])
    if guests & staff:
        raise Stop(CONFIG, "a role cannot be both `guest` and `staff`")
    parts_paths = {}
    for version, parts_path in found["parts"]:
        if version in parts_paths:
            raise Stop(CONFIG, "duplicate `parts` entry for version")
        parts_paths[version] = parts_path
    parts = {version: read_parts_file(parts_path) for version, parts_path in parts_paths.items()}
    keep = found["keep"][0] if found["keep"] else DEFAULT_KEEP
    return Config(found["lake"][0], found["program"][0], limit, agreed, guests, staff, parts, keep)


def _is_expired(day_str, keep_days, now_s):
    return now_s >= (day_of(day_str) + 1 + keep_days) * DAY_S


def _parse_build(args):
    day = None
    dry = False
    index = 0
    while index < len(args):
        token = args[index]
        if token == "--dry":
            dry = True
            index += 1
        elif token == "--day" and index + 1 < len(args):
            try:
                day_of(args[index + 1])
            except ValueError:
                raise Stop(USAGE, "invalid --day date") from None
            day = args[index + 1]
            index += 2
        else:
            raise Stop(USAGE, "usage: use.py CONFIG build [--day YYYY-MM-DD] [--dry]")
    return day, dry


def _parse_report(args):
    start_day = None
    end_day = None
    current_version = None
    kind = "all"
    index = 0
    while index < len(args):
        token = args[index]
        if token == "--from" and index + 1 < len(args):
            try:
                day_of(args[index + 1])
            except ValueError:
                raise Stop(USAGE, "invalid --from date") from None
            start_day = args[index + 1]
            index += 2
        elif token == "--to" and index + 1 < len(args):
            try:
                day_of(args[index + 1])
            except ValueError:
                raise Stop(USAGE, "invalid --to date") from None
            end_day = args[index + 1]
            index += 2
        elif token == "--current-version" and index + 1 < len(args):
            ver = args[index + 1]
            current_version = "" if ver == "-" else ver
            index += 2
        elif token == "--kind" and index + 1 < len(args) and args[index + 1] in ("screens", "elements", "breakdowns", "paths", "all"):
            kind = args[index + 1]
            index += 2
        else:
            raise Stop(USAGE, "usage: use.py CONFIG report [--from YYYY-MM-DD] [--to YYYY-MM-DD] [--current-version VER] [--kind NAME]")
    return start_day, end_day, current_version, kind


def _target_days(folder, day, keep_days, now_s):
    if day is not None:
        if _is_expired(day, keep_days, now_s):
            return []
        if not any(use_store.raw_files_for(folder, kind, day) for kind in ("visit", "seen", "trouble")):
            raise Stop(LAKE, "no raw measure files for day %s" % day)
        return [day]
    return [target for target in use_store.available_raw_days(folder) if not _is_expired(target, keep_days, now_s)]


def _run_dry(config, day, now_s):
    folder = lake.read_config(config.lake)["lake"][0]
    _, gone = use_days.old_use_paths(folder, config.program, config.keep, now_s, _is_expired)
    for rel in gone:
        print("remove " + rel)
    for target in _target_days(folder, day, config.keep, now_s):
        print("build " + target)
    return DONE


def _run_build(config, day, now_s):
    lake_config = lake.read_config(config.lake)
    folder = lake_config["lake"][0]
    built = 0
    kept = 0
    seen_any = False
    with lake_files.open_lake(folder, "use.lock"), lake_files.open_lake(folder, "measure.lock"):
        use_days.check_import_clean(folder)
        use_batch.recover(folder)
        days = _target_days(folder, day, config.keep, now_s)
        old_days, gone = use_days.old_use_paths(folder, config.program, config.keep, now_s, _is_expired)
        if gone:
            use_batch.remove(folder, gone)
        lake_files.check_room(folder, lake_config["free"][0])
        connection = lake_files.connect()
        connection.execute("SET memory_limit = '%s'" % use_store.MEMORY)
        for target in days:
            did_build, reason, has_rows = use_store.build_day(folder, connection, target, config)
            seen_any = seen_any or has_rows
            if did_build:
                built += 1
            else:
                kept += 1
                say("day %s stays as stored: %s" % (target, reason))
    if not seen_any:
        say("no rows for program %s" % config.program)
    print("%d days built, %d days kept as stored, %d old days removed" % (built, kept, len(old_days)))
    return LAKE if (day is not None and kept) else DONE


def _print_tsv(head, rows):
    print("\t".join(head))
    for row in rows:
        print("\t".join("" if value is None else str(value) for value in row))


def _run_report(config, start_day, end_day, current_version, kind):
    folder = lake.read_config(config.lake)["lake"][0]
    if not os.path.isdir(folder):
        raise Stop(LAKE, "there is no lake yet")
    connection = lake_files.connect()
    connection.execute("SET memory_limit = '%s'" % use_store.MEMORY)
    sections = ("screens", "elements", "breakdowns", "paths") if kind == "all" else (kind,)
    for index, name in enumerate(sections):
        if kind == "all":
            if index:
                print()
            print("# " + name)
        if name == "screens":
            head, rows = use_store.report_screens(connection, folder, config.program, start_day, end_day)
        elif name == "elements":
            head, rows = use_store.report_elements(connection, folder, config.program, start_day, end_day, current_version, config)
        elif name == "breakdowns":
            head, rows = use_store.report_breakdowns(connection, folder, config.program, start_day, end_day)
        else:
            head, rows = use_store.report_paths(connection, folder, config.program, start_day, end_day)
        _print_tsv(head, rows)
    return DONE


def start_with_duckdb(arguments):
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, capture_output=True, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "DuckDB does not start through uv, offline; nothing is changed")


def run(arguments, now_s):
    if len(arguments) < 2 or arguments[1] not in ("build", "report"):
        raise Stop(USAGE, "use.py CONFIG build [--day YYYY-MM-DD] [--dry] | report [OPTIONS]")
    config = read_config(arguments[0])
    command = arguments[1]
    rest = arguments[2:]
    if command == "build":
        day, dry = _parse_build(rest)
        if dry:
            return _run_dry(config, day, now_s)
        if not lake.has_duckdb():
            start_with_duckdb(arguments)
        import duckdb

        try:
            return _run_build(config, day, now_s)
        except duckdb.Error as error:
            raise Stop(PROGRAM, "DuckDB cannot go on: %s" % str(error).partition("\n")[0]) from None
    start_day, end_day, current_version, kind = _parse_report(rest)
    if current_version is not None and current_version not in config.parts:
        raise Stop(CONFIG, "no `parts` entry for --current-version %s" % (current_version or "-"))
    if not lake.has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    try:
        return _run_report(config, start_day, end_day, current_version, kind)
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
