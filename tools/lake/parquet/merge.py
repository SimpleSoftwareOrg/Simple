"""merge.py LAKE [--today DAY]: puts the part files of each system, kind and closed day into one file.
Never beside lake.sh. Exit codes: 0 done, 1 usage, 2 LAKE is no lake, 3 files overlap or counts differ."""
import datetime
import json
import os
import pathlib
import re
import sys

import duckdb

PART = re.compile(r"part-([0-9]+)-([0-9]+)\.parquet")
MADE = "merging.tmp"
JOURNAL = ".merge"


class Stop(Exception):
    pass


def literal(text):
    return "'" + str(text).replace("'", "''") + "'"


def synced(path):
    descriptor = os.open(path, os.O_RDONLY)
    try:
        os.fsync(descriptor)
    finally:
        os.close(descriptor)


def finish(lake):
    journal = lake / JOURNAL
    if not journal.exists():
        return
    plan = json.loads(journal.read_text(encoding="utf-8"))
    folder = lake / plan["folder"]
    if (folder / plan["made"]).exists():
        for name in plan["old"]:
            (folder / name).unlink(missing_ok=True)
    (folder / MADE).unlink(missing_ok=True)
    synced(folder)
    journal.unlink()
    synced(lake)


def write_journal(lake, plan):
    draft = lake / (JOURNAL + ".tmp")
    draft.write_text(json.dumps(plan), encoding="utf-8")
    synced(draft)
    os.replace(draft, lake / JOURNAL)
    synced(lake)


def made_name(folder, parts):
    spans = sorted((int(match.group(1)), int(match.group(2))) for match in (PART.fullmatch(part) for part in parts))
    if any(later[0] <= earlier[1] for earlier, later in zip(spans, spans[1:])):
        raise Stop("the files of %s overlap" % folder)
    return "part-%d-%d.parquet" % (spans[0][0], spans[-1][1])


def count(connection, paths):
    listed = ", ".join(literal(path) for path in paths)
    return connection.execute("SELECT count(*) FROM read_parquet([%s], union_by_name = true)" % listed).fetchone()[0]


def merge_folder(connection, lake, folder, parts):
    made = made_name(folder, parts)
    paths = [folder / part for part in parts]
    listed = ", ".join(literal(path) for path in paths)
    draft = folder / MADE
    connection.execute("COPY (SELECT * FROM read_parquet([%s], union_by_name = true) ORDER BY seq) TO %s (FORMAT parquet)"
                       % (listed, literal(draft)))
    if count(connection, paths) != count(connection, [draft]):
        raise Stop("the merged file of %s has another number of rows" % folder)
    synced(draft)
    write_journal(lake, {"folder": folder.relative_to(lake).as_posix(), "made": made, "old": parts})
    os.replace(draft, folder / made)
    synced(folder)
    finish(lake)


def merge(lake, today):
    if not (lake / "marks").is_file():
        raise LookupError(lake)
    finish(lake)
    connection = duckdb.connect()
    memory = os.environ.get("LAKE_MEMORY", "")
    if memory:
        connection.execute("SET memory_limit = " + literal(memory))
        connection.execute("SET temp_directory = " + literal(lake / ".merge-spill"))
    for folder in sorted(lake.glob("[0-9]*/[0-9]*/*")):
        parts = sorted(path.name for path in folder.iterdir() if PART.fullmatch(path.name))
        if folder.name != today and len(parts) > 1:
            merge_folder(connection, lake, folder, parts)


def main(arguments):
    today = datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    if len(arguments) == 3 and arguments[1] == "--today":
        today = arguments[2]
        arguments = arguments[:1]
    if len(arguments) != 1:
        print("usage: merge.py LAKE [--today DAY]", file=sys.stderr)
        return 1
    try:
        merge(pathlib.Path(arguments[0]), today)
    except LookupError:
        print("merge.py: %s is no lake" % arguments[0], file=sys.stderr)
        return 2
    except Stop as stop:
        print("merge.py: %s" % stop, file=sys.stderr)
        return 3
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
