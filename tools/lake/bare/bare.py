"""bare.py CONFIG [check]: a second copy of the event lake that holds no content of people, or the comparison of both.

README.md has the words of CONFIG, the columns and the exit codes.
"""

import collections
import hashlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(os.path.dirname(HERE), "names"), os.path.join(os.path.dirname(HERE), "tables")]

import lake_files
import typed
from lake_files import CONFIG, DONE, LAKE, PROGRAM, USAGE, Stop, literal, put, sync

DIFFERENT = 8
DUCKDB_PIN = "duckdb==2.0.1"
PROGRAM_SECONDS = 60
HARMLESS = os.path.join(typed.HERE, "harmless.txt")
NUMBER = r"0|[1-9][0-9]{0,4}"
DAY = r"[0-9a-z-]{1,32}"
PART = r"part-[0-9]{1,20}-[0-9]{1,20}\.parquet"
MADE = re.compile(r"(%s)\t(%s)\t([0-9a-f]{64})" % (NUMBER, NUMBER))

Part = collections.namedtuple("Part", "system kind day name")


def say(message):
    print("bare: " + message, file=sys.stderr)


def a_path(value):
    if not re.fullmatch(r"/[^*?\[\0]*", value):
        raise ValueError
    return os.path.normpath(value)


def read_config(path):
    words = {}
    try:
        with open(path, encoding="utf-8") as stream:
            lines = stream.read().split("\n")
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "the configuration cannot be read") from None
    for number, line in enumerate(lines, 1):
        word, _, value = line.strip().partition(" ")
        if word == "" or word.startswith("#"):
            continue
        try:
            if word not in ("lake", "names") or word in words:
                raise ValueError
            words[word] = a_path(value.strip())
        except ValueError:
            raise Stop(CONFIG, "configuration line %d: an unknown word, a wrong value or one line too many" % number) from None
    if len(words) != 2:
        raise Stop(CONFIG, "the configuration needs `lake` and `names`")
    return words["lake"], words["names"]


def folders_in(path, form):
    return sorted(entry.name for entry in os.scandir(path) if entry.is_dir() and re.fullmatch(form, entry.name))


def parts_of(folder):
    """Every file of a lake, full or bare."""
    found = []
    for system in folders_in(folder, NUMBER):
        for kind in folders_in(os.path.join(folder, system), NUMBER):
            for day in folders_in(os.path.join(folder, system, kind), DAY):
                names = os.listdir(os.path.join(folder, system, kind, day))
                found += [Part(int(system), int(kind), day, name) for name in sorted(names) if re.fullmatch(PART, name)]
    return found


def path_of(folder, part):
    return os.path.join(folder, str(part.system), str(part.kind), part.day, part.name)


def bare_columns(kind, harmless):
    """Name and SQL of each harmless column. An array of bytes may be a digest of a text: it never is harmless."""
    for part, fields in (("field", kind.fields), ("record", kind.records)):
        for field in fields:
            if field.role != "reserved" and field.scalar == "u8" and field.count > 1 and not typed.is_content(kind, part, field, harmless):
                raise Stop(CONFIG, "%s %s holds bytes: it cannot be harmless" % (kind.entry, field.name))
    return typed.columns_of(kind, harmless)


def query_of(kind, harmless):
    """SQL with one place for the path. A kind that the names do not know has the columns of the head alone."""
    columns = ["%s AS head_%s" % (name, name) for name, _ in typed.HEAD] + ["nullif(version, 0) AS head_version"]
    names = [column.partition(" AS ")[2] for column in columns]
    fixed = 0
    if kind is not None:
        fixed = kind.fixed
        for name, value in bare_columns(kind, harmless):
            columns.append("%s AS %s" % (value, typed.quoted(name)))
            names.append(typed.quoted(name).strip('"'))
        if len(names) != len(set(names)):
            raise Stop(CONFIG, "two columns of %s have one name" % kind.entry)
    return ("SELECT %s FROM (SELECT *, CASE WHEN octet_length(payload) >= %d THEN hex(payload) END AS bytes "
            "FROM (FROM lake_none UNION ALL BY NAME FROM read_parquet({path}, hive_partitioning = false))) ORDER BY head_seq" % (", ".join(columns), fixed))


def none_of():
    columns = typed.HEAD + (("payload", "BLOB"), ("version", "UINTEGER"))
    return "CREATE VIEW lake_none AS SELECT %s WHERE false;\n" % ", ".join("CAST(NULL AS %s) AS %s" % (kind, name) for name, kind in columns)


def read_listing(path):
    """The name of the file is a value of CONFIG: the message leaves it out."""
    try:
        return typed.read_file(path)
    except typed.Stop:
        raise Stop(CONFIG, "the file of `names` cannot be read") from None


def queries_of(parts, names):
    """(system, kind): SQL. Two kinds of one number cannot stand in the names."""
    try:
        kinds = {}
        for kind in typed.read_names(read_listing(names)):
            key = (kind.system, kind.number)
            if key in kinds:
                raise Stop(CONFIG, "two kinds have system %d kind %d" % key)
            kinds[key] = kind
        harmless = typed.read_harmless(typed.read_file(HARMLESS))
        for kind in kinds.values():
            query_of(kind, harmless)
        found = sorted({(part.system, part.kind) for part in parts})
        return {key: query_of(kinds.get(key), harmless) for key in found}, [key for key in found if key not in kinds]
    except typed.Stop as stop:
        raise Stop(CONFIG, str(stop)) from None


def digest_of(query):
    return hashlib.sha256("".join(typed.macros()).encode() + none_of().encode() + query.encode()).hexdigest()


def read_made(bare):
    """(system, kind): digest of the columns with which its files were made. A damaged list counts as none: then all is made again."""
    try:
        with open(os.path.join(bare, "made"), encoding="ascii") as stream:
            found = [MADE.fullmatch(line) for line in stream.read().splitlines()]
    except (FileNotFoundError, UnicodeDecodeError):
        return {}
    return {(int(line[1]), int(line[2])): line[3] for line in found} if all(found) else {}


def write_made(bare, digests):
    fresh = os.path.join(bare, "work", "made")
    with open(fresh, "w", encoding="ascii") as stream:
        stream.write("".join("%d\t%d\t%s\n" % (*key, digests[key]) for key in sorted(digests)))
    sync(fresh)
    os.replace(fresh, os.path.join(bare, "made"))
    sync(bare)


def make(connection, lake, bare, part, query):
    fresh = os.path.join(bare, "work", "part.parquet")
    lake_files.write_parquet(connection, query.replace("{path}", literal(path_of(lake, part))), fresh)
    put(fresh, path_of(bare, part))


def drop(bare, parts):
    for part in parts:
        os.unlink(path_of(bare, part))
        sync(os.path.dirname(path_of(bare, part)))


def start(bare):
    """The connection, and an empty folder for unfinished files."""
    work = os.path.join(bare, "work")
    os.makedirs(work, exist_ok=True)
    for name in os.listdir(work):
        os.unlink(os.path.join(work, name))
    connection = lake_files.connect()
    connection.execute("".join(typed.macros()) + none_of())
    return connection


def copy(lake, bare, names):
    full, old = parts_of(lake), parts_of(bare)
    queries, unknown = queries_of(full, names)
    digests, made = {key: digest_of(query) for key, query in queries.items()}, read_made(bare)
    connection, there = start(bare), set(old)
    gone = sorted(there - set(full))
    drop(bare, gone)
    changed = {key for key in digests if made.get(key) != digests[key]}
    again = [part for part in full if part in there and (part.system, part.kind) in changed]
    if again:
        write_made(bare, {key: digest for key, digest in made.items() if digests.get(key) == digest})
    for part in again:
        make(connection, lake, bare, part, queries[part.system, part.kind])
    if made != digests:
        write_made(bare, digests)
    fresh = [part for part in full if part not in there]
    for part in fresh:
        make(connection, lake, bare, part, queries[part.system, part.kind])
    print("bare: %d files made, %d made again, %d removed" % (len(fresh), len(again), len(gone)))
    if unknown:
        say("%d kinds are not in the names; only their head is copied" % len(unknown))
    return DONE


def counts_of(connection, folder):
    counts = collections.Counter()
    for part in parts_of(folder):
        rows = connection.execute("SELECT num_rows FROM parquet_file_metadata(%s)" % literal(path_of(folder, part))).fetchone()[0]
        counts[part.system, part.kind, part.day] += rows
    return counts


def check(lake, bare):
    connection = lake_files.connect()
    full, copied = counts_of(connection, lake), counts_of(connection, bare)
    different = [key for key in sorted(set(full) | set(copied)) if full[key] != copied[key]]
    for key in different:
        print("system %d kind %d day %s: %d rows, %d in the copy" % (*key, full[key], copied[key]))
    print("%d rows, %d in the copy, %d days differ" % (sum(full.values()), sum(copied.values()), len(different)))
    return DIFFERENT if different else DONE


def has_duckdb():
    try:
        import duckdb
    except ImportError:
        return False
    return duckdb.__version__ == DUCKDB_PIN.partition("==")[2]


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=PROGRAM_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "%s does not start through uv, offline; nothing is changed" % DUCKDB_PIN)


def run(arguments):
    if len(arguments) not in (1, 2) or arguments[1:] not in ([], ["check"]):
        raise Stop(USAGE, "bare.py CONFIG [check]")
    lake, names = read_config(arguments[0])
    if not os.path.isfile(os.path.join(lake, "marks")):
        raise Stop(LAKE, "the folder of `lake` has no file `marks`: it is no event lake")
    if not has_duckdb():
        start_with_duckdb(arguments)
    import duckdb

    bare = os.path.join(lake, "bare")
    try:
        with lake_files.open_lake(bare):
            return check(lake, bare) if len(arguments) == 2 else copy(lake, bare, names)
    except duckdb.Error:
        raise Stop(PROGRAM, "DuckDB cannot go on: a file of the lake is damaged or has other columns") from None


def main(arguments):
    try:
        return run(arguments)
    except Stop as stop:
        say(str(stop))
        return stop.code
    except OSError as error:
        say("a file of the lake cannot be used: %s" % (error.strerror or error))
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
