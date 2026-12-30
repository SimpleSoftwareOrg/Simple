#!/usr/bin/env python3
"""figures.py add FIGURES LAKE | ask FILE.sql LAKE [EVENTS [VIEWS.sql]]

Puts the minute lines of tools/hwmeter from several machines into one Parquet file a day, and answers a question over them and the
events of a lake of tools/lake/parquet. Exit codes: 0 done, 1 usage, 2 a folder, file or question cannot be used.
"""

import csv
import datetime
import fcntl
import os
import pathlib
import re
import sys

DUCKDB_PIN = "duckdb==2.0.1"
DONE, USAGE, INPUT = range(3)
FILE_DAY = re.compile(r"hw1m-(\d{8})T\d{9}\.csv")
TEXT_COLUMNS = {"fold": "VARCHAR", "machine": "VARCHAR"}
HEADS = ("at_ms", "span_ms", "fold", "seen", "machine")


class Stop(Exception):
    """The run ends here with a message."""


def literal(text):
    return "'" + str(text).replace("'", "''") + "'"


def files_of(figures):
    """The day a file was begun, and the file. It holds lines of this UTC day; a line of midnight may belong to the day before."""
    found = {}
    for path in sorted(figures.glob("*/hw1m-*.csv")):
        match = FILE_DAY.fullmatch(path.name)
        if match and path.stat().st_size:
            found.setdefault(match[1], []).append(path)
    return found


def columns_of(path):
    """The columns come from the first line, so a newer hwmeter with more of them needs no change here."""
    with open(path, encoding="ascii", errors="replace", newline="") as file:
        names = next(csv.reader(file), [])
    if tuple(names[:len(HEADS)]) != HEADS or names[-1] != "whole" or not all(re.fullmatch("[a-z0-9_]+", name) for name in names):
        raise Stop(f"{path.name} has another first line")
    return {name: TEXT_COLUMNS.get(name, "BIGINT") for name in names}


def reading(path):
    columns = ", ".join(f"{literal(name)}: {literal(kind)}" for name, kind in columns_of(path).items())
    return f"SELECT * FROM read_csv({literal(path)}, header = true, delim = ',', auto_detect = false, ignore_errors = true, columns = {{{columns}}}) WHERE whole = 1"


def sign_of(sources):
    """Changes when a file comes, grows or goes, whatever its time says: files of other machines keep their old times."""
    return "".join(f"{path.parent.name}/{path.name} {path.stat().st_size}\n" for path in sources)


def write_day(connection, folder, day, sources):
    """The lines of the files and those of the day's Parquet file, each once, so a line stays when its file has gone."""
    target, beside = folder / f"{day}.parquet", folder / f".{day}.next"
    parts = [reading(source) for source in sources]
    if target.exists():
        parts.append(f"SELECT * FROM read_parquet({literal(target)})")
    union = " UNION ALL BY NAME ".join(f"({part})" for part in parts)
    connection.execute(f"COPY (SELECT DISTINCT ON (machine, at_ms, fold) * FROM ({union}) ORDER BY machine, at_ms, fold) TO {literal(beside)} (FORMAT parquet)")
    os.replace(beside, target)


def add(connection, figures, lake):
    """Writes each day again whose files are not as they were. A day that cannot be read does not stop the others."""
    folder = lake / "minutes"
    folder.mkdir(mode=0o700, parents=True, exist_ok=True)
    wrong = []
    with open(folder / ".lock", "a", encoding="ascii") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        for day, sources in files_of(figures).items():
            sign, kept = sign_of(sources), folder / f".{day}.from"
            if (folder / f"{day}.parquet").exists() and kept.exists() and kept.read_text(encoding="utf-8") == sign:
                continue
            try:
                write_day(connection, folder, day, sources)
            except (Stop, duckdb_error()) as error:
                wrong.append(f"{day}: {error}")
                continue
            kept.write_text(sign, encoding="utf-8")
    if wrong:
        raise Stop("; ".join(wrong))


def duckdb_error():
    import duckdb  # noqa: PLC0415 - only there when main has started it
    return duckdb.Error


def show(value):
    if isinstance(value, datetime.datetime):
        return value.strftime("%Y-%m-%d %H:%M:%S")
    text = "" if value is None else str(value)
    return "".join(letter if letter.isprintable() else " " for letter in text)


def ask(connection, question, lake, events=None, views=None):
    """Runs the question with the view `minutes`, and with `events` and the typed views when there are events."""
    connection.execute(f"CREATE VIEW minutes AS SELECT *, make_timestamp(at_ms * 1000) AS time FROM read_parquet({literal(lake / 'minutes' / '*.parquet')}, union_by_name = true)")
    if events:
        connection.execute(f"CREATE VIEW events AS SELECT * FROM read_parquet({literal(events / '*' / '*' / '*' / '*.parquet')}, union_by_name = true)")
    if views:
        connection.execute(views.read_text(encoding="utf-8"))
    answer = connection.execute(question.read_text(encoding="utf-8"))
    if answer is None or not answer.description:
        raise Stop("the file holds no question")
    print("\t".join(column[0] for column in answer.description))
    for row in answer.fetchall():
        print("\t".join(show(value) for value in row))


def main(words):
    if (words[:1], len(words)) != (["add"], 3) and not (words[:1] == ["ask"] and 3 <= len(words) <= 5):
        print(__doc__, file=sys.stderr)
        return USAGE
    try:
        import duckdb  # noqa: PLC0415 - the program starts itself again when it is missing
    except ImportError:
        uv = os.environ.get("LAKE_UV") or "uv"
        os.execvp(uv, [uv, "run", "--offline", "--no-project", "--with", DUCKDB_PIN, "python", "-I", "-B", os.path.abspath(__file__), *words])
    os.umask(0o077)
    try:
        paths = [pathlib.Path(word) for word in words[1:]]
        missing = [path for path in (paths[:1] if words[0] == "add" else paths) if not path.exists()]
        if missing:
            raise Stop(f"{missing[0]} is not there")
        {"add": add, "ask": ask}[words[0]](duckdb.connect(), *paths)
    except (Stop, OSError, ValueError, duckdb.Error) as error:
        print(f"figures: {error}", file=sys.stderr)
        return INPUT
    return DONE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
