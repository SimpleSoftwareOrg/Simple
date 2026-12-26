"""milestone.py FILE: says of each milestone when it was used first and when it was done, or that it is not.

FILE has the lake, the state file and the questions, see README.md. Every question must first have said "no" on rows without
the event and "yes" on planted rows. Exit codes: 0 every answer is yes or no, 1 usage, 2 FILE, the state or the lake cannot
be used, 3 at least one answer does not count, 6 DuckDB does not run or the state cannot be written.
"""

import collections
import datetime
import hashlib
import json
import os
import re
import subprocess
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "tables"))

import lake
import lake_files
from lake_files import Stop

DONE, USAGE, INPUT, ODD, PROGRAM = 0, 1, 2, 3, 6
NO, YES, GONE, PLANTED = "no", "yes", "gone", "planted"
NEVER_NO, NEVER_YES, FAILED = "never-no", "never-yes", "failed"
MARK = "planted"
HIDDEN = "parquet_"
PARTS = ("first", "done")
NAME = re.compile(r"[a-z0-9][a-z0-9-]{0,39}")
VALUES = (str, int, float, bool, datetime.datetime, datetime.date)
START_SECONDS = 60

Question = collections.namedtuple("Question", "name part says asks without planted")


class Failed(Exception):
    """The question has no answer: neither yes nor no."""


def is_rows(rows):
    """At least one row, each with its table and its time. The mark is set by this program alone."""
    return isinstance(rows, list) and rows != [] and all(
        isinstance(row, dict) and "table" in row and "time" in row and "machine" not in row and
        all(isinstance(value, VALUES) for value in row.values()) for row in rows)


def question_of(name, part, table):
    texts = isinstance(table, dict) and set(table) == {"says", "asks", "without", "planted"} and all(
        isinstance(table[key], str) and table[key].strip() for key in ("says", "asks"))
    if not texts or re.search(r"[\x00-\x1f\x7f]", table["says"]):
        raise Stop(INPUT, "%s %s needs says (one line), asks, without and planted" % (name, part))
    if "parquet" in table["asks"].lower():
        raise Stop(INPUT, "%s %s: a question uses the tables, never files" % (name, part))
    if not is_rows(table["without"]) or not is_rows(table["planted"]):
        raise Stop(INPUT, "%s %s: without and planted need rows with table and time, and never machine" % (name, part))
    return Question(name, part, table["says"], table["asks"], table["without"], table["planted"])


def read_questions(path):
    """(configuration of the lake, state file, questions)."""
    try:
        with open(path, "rb") as stream:
            data = tomllib.load(stream)
    except (OSError, UnicodeDecodeError, tomllib.TOMLDecodeError) as error:
        raise Stop(INPUT, "the milestones cannot be read: %s" % error) from None
    if set(data) != {"lake", "state", "milestone"} or not all(isinstance(data[key], str) for key in ("lake", "state")):
        raise Stop(INPUT, "the milestones need lake, state and [[milestone]], and nothing else")
    places = [os.path.expanduser(data[key]) for key in ("lake", "state")]
    if not all(os.path.isabs(place) for place in places):
        raise Stop(INPUT, "lake and state need whole paths, or paths that begin with ~")
    questions, names = [], set()
    for milestone in data["milestone"] if isinstance(data["milestone"], list) else [None]:
        name = milestone.get("name") if isinstance(milestone, dict) else None
        if not isinstance(name, str) or not NAME.fullmatch(name) or name in names or set(milestone) != {"name", *PARTS}:
            raise Stop(INPUT, "each milestone needs a name of its own, first and done")
        names.add(name)
        questions += [question_of(name, part, milestone[part]) for part in PARTS]
    return (*places, questions)


def digest_of(question):
    """The sentence is not in it: only what decides between yes and no."""
    text = json.dumps([question.asks, question.without, question.planted], sort_keys=True, default=str)
    return hashlib.sha256(text.encode()).hexdigest()


def is_answer(answer):
    """Exactly what `ask` gives: the day, and the row with its time in front."""
    return (isinstance(answer, dict) and set(answer) == {"day", "row"} and isinstance(answer["day"], str) and
            isinstance(answer["row"], list) and answer["row"] != [] and isinstance(answer["row"][0], str))


def is_state(state):
    """A milestone without an answer is good: so a person takes an answer back by hand."""
    if not isinstance(state, dict) or set(state) != {"proofs", "answers"} or not all(isinstance(part, dict) for part in state.values()):
        return False
    proofs, answers = state["proofs"].values(), state["answers"].values()
    return all(isinstance(proof, dict) and set(proof) == {"question", "at", "no", "yes"} for proof in proofs) and all(
        isinstance(parts, dict) and set(parts) <= set(PARTS) and all(is_answer(answer) for answer in parts.values()) for parts in answers)


def read_state(path):
    """A damaged state is never taken for an empty one: then a "done" would be taken back in silence."""
    try:
        with open(path, encoding="utf-8") as stream:
            state = json.load(stream)
    except FileNotFoundError:
        return {"proofs": {}, "answers": {}}
    except (OSError, ValueError):
        raise Stop(INPUT, "the state cannot be read; nothing is changed") from None
    if not is_state(state):
        raise Stop(INPUT, "the state is damaged; nothing is changed")
    return state


def write_state(path, state):
    fresh = path + ".new"
    with open(os.open(fresh, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w", encoding="utf-8") as stream:
        json.dump(state, stream, indent=1, sort_keys=True, default=str)
    lake_files.put(fresh, os.path.abspath(path))


def tables_of(connection):
    """{table: {column: type}} of the lake. A table without `machine` cannot carry the mark, so it is not offered."""
    tables = {}
    for table, column, kind in connection.execute(
            "SELECT table_name, column_name, data_type FROM information_schema.columns ORDER BY table_name, ordinal_position").fetchall():
        tables.setdefault(table, {})[column] = kind
    return {table: columns for table, columns in tables.items() if "machine" in columns}


def hide_planted(connection, tables):
    """From here on a table name means its rows without the planted ones."""
    for (name,) in connection.execute("SELECT table_name FROM information_schema.tables ORDER BY table_name").fetchall():
        connection.execute('ALTER VIEW "%s" RENAME TO "%s%s"' % (name, HIDDEN, name))
        if name in tables:
            connection.execute('CREATE VIEW "%s" AS FROM "%s%s" WHERE machine IS DISTINCT FROM %s' % (name, HIDDEN, name, lake_files.literal(MARK)))


def connect():
    """A time with a zone, also one in FILE, becomes UTC and never the time of this machine."""
    connection = lake_files.connect()
    connection.execute("SET TimeZone = 'UTC'")
    return connection


def open_lake(config, hidden):
    connection = connect()
    lake.make_views(connection, config)
    if hidden:
        hide_planted(connection, tables_of(connection))
    lake.lock_connection(connection, config)
    return connection


def open_lakes(config):
    """(tables, clean, whole). A damaged file of the lake ends the program: it is not a "no"."""
    import duckdb

    try:
        whole = open_lake(config, False)
        return tables_of(whole), open_lake(config, True), whole
    except duckdb.Error as error:
        raise Stop(INPUT, "the lake cannot be read: %s" % str(error).partition("\n")[0]) from None


def ask(connection, question):
    """None for no, else the day and the row that proves it."""
    import duckdb

    try:
        statements = connection.extract_statements(question.asks)
        if len(statements) != 1 or statements[0].type != duckdb.StatementType.SELECT:
            raise Failed("a question is one SELECT")
        row = connection.execute(statements[0]).fetchone()
    except duckdb.Error as error:
        raise Failed(" ".join(str(error).partition("\n")[0].split())) from None
    if row is None:
        return None
    if not isinstance(row[0], datetime.date) or getattr(row[0], "tzinfo", None) is not None:
        raise Failed("the first column is not the time of the event, in UTC and without a zone")
    return {"day": row[0].strftime("%Y-%m-%d"), "row": [None if value is None else str(value) for value in row]}


def make_trial(tables):
    connection = connect()
    connection.execute("SET enable_external_access = false")
    for table, columns in tables.items():
        connection.execute('CREATE TABLE "%s" (%s)' % (table, ", ".join('"%s" %s' % column for column in columns.items())))
    return connection


def plant(connection, tables, rows):
    import duckdb

    for row in rows:
        values = {name: value for name, value in row.items() if name != "table"} | {"machine": MARK}
        if row["table"] not in tables or not set(values) <= set(tables[row["table"]]):
            raise Failed("the lake has no table %s with these columns" % row["table"])
        try:
            connection.execute('INSERT INTO "%s" (%s) VALUES (%s)' % (
                row["table"], ", ".join('"%s"' % name for name in values), ", ".join("?" * len(values))), list(values.values()))
        except duckdb.Error as error:
            raise Failed("a planted row does not fit: " + str(error).partition("\n")[0]) from None


def prove(question, tables, proofs, today):
    """The reason why a question does not count; empty when both proofs are there."""
    key = digest_of(question)
    if key in proofs:
        return ""
    trial = make_trial(tables)
    plant(trial, tables, question.without)
    if ask(trial, question) is not None:
        return NEVER_NO
    plant(trial, tables, question.planted)
    proof = ask(trial, question)
    if proof is None:
        return NEVER_YES
    proofs[key] = {"question": question.name + " " + question.part, "at": today, "no": question.without, "yes": proof}
    return ""


def judge(question, lakes, state, today):
    """(word, day, what proves it or why it does not count). A stored yes is never taken back here.

    The times are compared as text, "2026-01-06 08:00:00": the order of the text is the order in time.
    """
    tables, clean, whole = lakes
    old = state["answers"].get(question.name, {}).get(question.part)
    try:
        reason = prove(question, tables, state["proofs"], today)
        if reason:
            return reason, None, "this question does not count"
        now = ask(clean, question)
        if old and (now is None or now["row"][0] > old["row"][0]):
            return GONE, old["day"], old["row"]
        if now is None:
            return (NO, None, None) if ask(whole, question) is None else (PLANTED, None, "only planted rows say yes")
    except Failed as error:
        return FAILED, None, str(error)
    state["answers"].setdefault(question.name, {})[question.part] = now
    return YES, now["day"], now["row"]


def run_file(path, now):
    config_path, state_path, questions = read_questions(path)
    config, state = lake.read_config(config_path), read_state(state_path)
    if not os.path.isdir(config["lake"][0]):
        raise Stop(INPUT, "there is no lake yet")
    lakes, code = open_lakes(config), DONE
    for question in questions:
        word, day, proof = judge(question, lakes, state, now.strftime("%Y-%m-%d"))
        print("\t".join((question.name, question.part, word, day or "-", question.says, "-" if proof is None else json.dumps(proof))))
        if word not in (NO, YES):
            code = ODD
    write_state(state_path, state)
    return code


def start_with_duckdb(arguments):
    """DuckDB comes through uv, offline. Only when it starts there, this program goes on inside."""
    command = [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", lake.DUCKDB_PIN, "python", "-I", "-B"]
    try:
        probe = subprocess.run(command + ["-c", "import duckdb"], stdin=subprocess.DEVNULL, capture_output=True, timeout=START_SECONDS, check=False)
        if probe.returncode == 0:
            os.execvp(command[0], command + [os.path.abspath(__file__)] + arguments)
    except (OSError, subprocess.TimeoutExpired):
        pass
    raise Stop(PROGRAM, "DuckDB does not start through uv, offline; nothing is changed")


def main(arguments, now):
    if len(arguments) != 1:
        print("usage: milestone.py FILE", file=sys.stderr)
        return USAGE
    try:
        if not lake.has_duckdb():
            start_with_duckdb(arguments)
        return run_file(arguments[0], now)
    except Stop as stop:
        print("milestone: %s" % stop, file=sys.stderr)
        return stop.code
    except OSError as error:
        print("milestone: the state cannot be written: %s" % (error.strerror or error), file=sys.stderr)
        return PROGRAM


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], datetime.datetime.now(datetime.timezone.utc)))
