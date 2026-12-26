"""check.py CONFIG: does every table of the lake begin with machine, run, ticket and time?

A table without them must stand in without_keys.tsv with a reason. Exit codes as in README.md; 8: at least one table is red.
"""

import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import work
from work import DONE, NOTHING, USAGE, CONFIG, Stop, lake_files, literal

LIST = os.path.join(HERE, "without_keys.tsv")
KEYS = [("machine", "VARCHAR"), ("run", "VARCHAR"), ("ticket", "VARCHAR"), ("time", "TIMESTAMP")]
NO_TABLES = ("raw", "work")
EXCEPTION = re.compile(r"([a-z][a-z0-9_-]{0,31})\t([ -~]{10,200})")
GOOD, EXCEPTED, RED, NEEDLESS = "good", "excepted", "red", "needless"


def read_exceptions(path):
    """{table: reason}, each table once."""
    found = {}
    try:
        with open(path, encoding="ascii") as stream:
            text = stream.read()
    except (OSError, UnicodeDecodeError):
        raise Stop(CONFIG, "without_keys.tsv cannot be read") from None
    lines = text.split("\n")
    if lines[-1] == "":
        lines.pop()
    for number, line in enumerate(lines, 1):
        row = EXCEPTION.fullmatch(line)
        if row is None or row[1] in found:
            raise Stop(CONFIG, "line %d of without_keys.tsv is damaged or stands there twice" % number)
        found[row[1]] = row[2]
    return found


def tables_of(config):
    """{table: pattern of its files}. A folder without any Parquet file is no table."""
    folder = config["lake"][0]
    found = {}
    for name in sorted(os.listdir(folder)):
        pattern = os.path.join(folder, glob.escape(name), "**", "*.parquet")
        if name not in NO_TABLES and glob.glob(pattern, recursive=True):
            found[name] = pattern
    if config["answers"] and glob.glob(os.path.join(config["answers"][0], "*.parquet")):
        found["answers"] = os.path.join(config["answers"][0], "*.parquet")
    return found


def without_keys(connection, pattern):
    """How many files do not begin with the four columns, and how many there are."""
    rows = connection.execute("SELECT file_name, list((name, duckdb_type) ORDER BY column_id) FROM parquet_schema(%s) "
                              "WHERE column_id BETWEEN 1 AND 4 GROUP BY file_name" % literal(pattern)).fetchall()
    return sum(columns != KEYS for _, columns in rows), len(rows)


def word_of(bad, reason):
    if reason is None:
        return RED if bad else GOOD
    return EXCEPTED if bad else NEEDLESS


def run_check(arguments, exceptions=LIST):
    if len(arguments) != 1:
        raise Stop(USAGE, "check.py CONFIG")
    _, config = work.read_config(arguments[0])
    work.has_folder(config)
    reasons, code = read_exceptions(exceptions), DONE
    connection = lake_files.connect()
    for table, pattern in tables_of(config).items():
        bad, count = without_keys(connection, pattern)
        word = word_of(bad, reasons.get(table))
        print("\t".join((table, word, "%d of %d files" % (bad, count), reasons.get(table, ""))))
        code = NOTHING if word in (RED, NEEDLESS) else code
    return code


if __name__ == "__main__":
    sys.exit(work.guarded(__file__, sys.argv[1:], run_check))
