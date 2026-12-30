"""The rows: from the print into parts, parts of a day into one file, minute values, and the few that stay longer. All with DuckDB."""

import os
import subprocess

import lake_files
import measures_columns as columns
import measures_names as names
from lake_files import PROGRAM, Stop, literal

PROGRAM_SECONDS = 300
MEMORY = "2GB"
MINUTE_US = 60000000
LARGEST = 9223372036854775807
PASSED_OVER = (2, 3, 4, 5)
ORDER = "hub, file_start, writer, number, time_us"
SLOW_REACTION_US, SLOW_ANSWER_US, SLOW_STEP_US = 100000, 1000000, 100000
SAME_MINUTE = "month_rows.machine = fresh_minutes.machine AND month_rows.minute_us = fresh_minutes.minute_us"
PRESS = "press_session::HUGEINT + press_number"
KEPT_TAPS = "(result IN (2, 3) OR reacted_us > %d OR answered_us > %d OR drawn_us > %d)" % (SLOW_REACTION_US, SLOW_ANSWER_US, SLOW_ANSWER_US)
KEPT = {
    "step": "(refused > 0 OR longest_us > %d OR (steps = 1 AND wait_us > %d) OR (CASE WHEN seq > 0 THEN seq ELSE number END) %% 100 = 0)"
            % (SLOW_STEP_US, SLOW_STEP_US),
    "tap": "(%s OR (%s) %% 100 = 0)" % (KEPT_TAPS, PRESS),
    "wire": "(CASE WHEN press_number = 0 THEN (connection::HUGEINT + line) %% 100 = 0 ELSE (%s) %% 100 = 0 OR EXISTS (SELECT 1 FROM slow_taps "
            "WHERE slow_taps.press_session = one_row.press_session AND slow_taps.press_number = one_row.press_number) END)" % PRESS,
}


class Odd(Exception):
    """This one file of the hub is passed over; the others go on."""


def print_rows(program, kind, path, after, into):
    """`measureprint KIND FILE AFTER` into a file. After any code but 0 the output is only a part and is not used."""
    try:
        with open(into, "wb") as stream:
            code = subprocess.run([program, kind, path, str(after)], stdin=subprocess.DEVNULL, stdout=stream, stderr=subprocess.DEVNULL,
                                  timeout=PROGRAM_SECONDS, check=False).returncode
    except (OSError, subprocess.TimeoutExpired):
        raise Stop(PROGRAM, "measureprint did not run to its end") from None
    if code in PASSED_OVER:
        raise Odd("measureprint ended with code %d" % code)
    if code != 0:
        raise Stop(PROGRAM, "measureprint ended with code %d" % code)


def check_columns(kind, path):
    with open(path, encoding="ascii") as stream:
        head = stream.readline()
    if head != "\t".join(columns.columns_of(kind)) + "\n":
        raise Stop(PROGRAM, "measureprint prints other columns for `%s` than this program knows" % kind)


def files_of(lake, files):
    return "read_parquet([%s])" % ", ".join(literal(os.path.join(lake, name)) for name in files)


def day_column(file_day):
    """A row without a time, or with one two days or more after the day of its file, belongs to the day of the file. An earlier time keeps its own
    day; one before 1970 is over for sure."""
    late_us = (file_day + 2) * names.DAY_US
    return ("CASE WHEN time_us IS NULL OR time_us >= %d THEN %d WHEN time_us < 0 THEN -1 ELSE time_us // %d END"
            % (late_us, file_day, names.DAY_US))


def minute_columns():
    """The mean counts each line by the time it covers and is rounded down, as in hwfold; `lost` and `bent` are added up. What no line knows stays NULL."""
    for name in columns.FIGURES:
        known = "FILTER (WHERE %s >= 0)" % name
        if name in columns.COUNTS:
            counted = "(sum(%s) %s)" % (name, known)
            total = "(CASE WHEN %s > %d THEN %d ELSE %s END)::BIGINT" % (counted, LARGEST, LARGEST, counted)
            yield from ("%s AS %s_%s" % (total, name, word) for word in ("mean", "least", "most"))
        else:
            yield "((sum(%s::HUGEINT * span_ms) %s) // (sum(span_ms) %s))::BIGINT AS %s_mean" % (name, known, known, name)
            yield "min(%s) %s AS %s_least" % (name, known, name)
            yield "max(%s) %s AS %s_most" % (name, known, name)


def minute_query(source, day):
    minute = "(time_us // %d) * %d" % (MINUTE_US, MINUTE_US)
    return ("SELECT machine, %s AS minute_us, count(DISTINCT time_us // 1000000)::BIGINT AS seconds, %s FROM %s "
            "WHERE fold = 1 AND span_ms > 0 AND time_us // %d = %d GROUP BY 1, 2"
            % (minute, ", ".join(minute_columns()), source, names.DAY_US, day))


class Store:
    def __init__(self, lake, connection):
        self.lake, self.connection = lake, connection
        self.run("SET memory_limit = '%s'" % MEMORY)

    def run(self, query):
        return self.connection.execute(query)

    def one(self, query):
        return self.run(query).fetchone()

    def proof(self, query):
        return self.one("SELECT count(*), sum(hash(row_of)::HUGEINT) FROM (%s) AS row_of" % query)

    def write(self, batch, name, query):
        """The file is read back before anything goes away because of it; `finish` syncs it."""
        path = batch.new(name)
        lake_files.write_parquet(self.connection, query, path)
        if self.proof(query) != self.proof("SELECT * FROM read_parquet(%s)" % literal(path)):
            raise Stop(PROGRAM, "a file of the lake reads back otherwise than it was written")

    def load(self, raw, kind, path):
        """The print as the table `fresh`. Gives {writer: its highest number}."""
        types = ", ".join("%s: %s" % (literal(name), literal(columns.type_of(name))) for name in columns.columns_of(kind))
        texts = ", ".join("coalesce(%s, '') AS %s" % (name, name) for name in columns.columns_of(kind)
                          if name in columns.TEXTS and name != "version")
        self.run("CREATE OR REPLACE TEMP TABLE fresh AS SELECT DISTINCT %d::USMALLINT AS hub, %d::UBIGINT AS file_start, * REPLACE (%s), %s AS day "
                 "FROM read_csv(%s, delim = '\\t', header = true, quote = '', escape = '', auto_detect = false, nullstr = '', columns = {%s})"
                 % (raw.hub, raw.start, texts, day_column(raw.day), literal(path), types))
        return dict(self.run("SELECT writer, max(number) FROM fresh GROUP BY writer").fetchall())

    def leave_out(self, kind, last, first_day):
        """Rows that the lake has already, then rows whose time to go has passed. Gives the number of the second ones."""
        self.run("DELETE FROM fresh WHERE (writer = 1 AND number <= %d) OR (writer = 2 AND number <= %d)" % (last[0], last[1]))
        over = self.one("SELECT count(*) FROM fresh WHERE day < %d" % first_day)[0]
        self.run("DELETE FROM fresh WHERE day < %d" % first_day)
        if kind == "source":
            self.leave_out_told_again()
        return over

    def leave_out_told_again(self):
        """Each new file of the hub begins with the sources that were told before, with their old numbers and times."""
        for (day,) in self.run("SELECT DISTINCT day FROM fresh").fetchall():
            found = names.look(self.lake, "source", day)
            if found.parts or found.whole:
                same = " AND ".join("old.%s IS NOT DISTINCT FROM fresh.%s" % (name, name) for name in ORDER.split(", "))
                self.run("DELETE FROM fresh WHERE EXISTS (SELECT 1 FROM %s AS old WHERE %s)" % (files_of(self.lake, found.parts + found.whole), same))

    def write_parts(self, batch, raw, kind):
        """One file for each day and writer. Gives the number of rows."""
        parts = self.run("SELECT day, writer, min(number), max(number), count(*) FROM fresh GROUP BY day, writer ORDER BY day, writer").fetchall()
        for day, writer, first, last, _ in parts:
            name = "part-%d-%s-%d-%d-%d-%d.parquet" % (raw.hub, raw.stamp, raw.start, writer, first, last)
            self.write(batch, names.day_folder(kind, day) + "/" + name,
                       "SELECT * EXCLUDE (day) FROM fresh WHERE day = %d AND writer = %d ORDER BY %s" % (day, writer, ORDER))
        return sum(part[4] for part in parts)

    def join(self, batch, found):
        files = found.parts + found.whole
        self.write(batch, names.day_folder(found.kind, found.day) + "/" + names.WHOLE,
                   "SELECT * FROM %s ORDER BY %s" % (files_of(self.lake, files), ORDER))
        batch.gone += files

    def shorten(self, batch, found):
        """Of the rows that are new to it only the slow, the failed and 1 of 100 stay. What stayed before is not asked again."""
        fresh, old = found.parts + found.whole, "UNION ALL SELECT * FROM " + files_of(self.lake, found.few) if found.few else ""
        if found.kind == "wire":
            self.find_slow_taps(found.day)
        self.write(batch, names.day_folder(found.kind, found.day) + "/" + names.FEW,
                   "SELECT * FROM (SELECT * FROM %s AS one_row WHERE %s %s) ORDER BY %s"
                   % (files_of(self.lake, fresh), KEPT[found.kind], old, ORDER))
        batch.gone += fresh

    def find_slow_taps(self, day):
        """A line of a press may lie on the other side of midnight."""
        near = [names.look(self.lake, "tap", other) for other in (day - 1, day, day + 1) if other >= 0]
        files = [name for found in near for name in found.parts + found.whole + found.few]
        self.run("CREATE OR REPLACE TEMP TABLE slow_taps (press_session UBIGINT, press_number BIGINT)")
        if files:
            self.run("INSERT INTO slow_taps SELECT press_session, press_number FROM %s WHERE %s" % (files_of(self.lake, files), KEPT_TAPS))

    def month_table(self, found):
        """`fresh_minutes` from the rows of the day, and `month_rows` as it is stored."""
        path = os.path.join(self.lake, names.month_file(found.day))
        self.run("CREATE OR REPLACE TEMP TABLE fresh_minutes AS " + minute_query(files_of(self.lake, found.parts + found.whole), found.day))
        stored = "SELECT * FROM read_parquet(%s)" % literal(path) if os.path.exists(path) else "SELECT * FROM fresh_minutes WHERE false"
        self.run("CREATE OR REPLACE TEMP TABLE month_rows AS " + stored)

    def missing_minutes(self, found):
        """How many minutes of the day the month does not hold; they stay in `fresh_minutes`."""
        self.month_table(found)
        self.run("DELETE FROM fresh_minutes WHERE EXISTS (SELECT 1 FROM month_rows WHERE %s)" % SAME_MINUTE)
        return self.one("SELECT count(*) FROM fresh_minutes")[0]

    def make_minutes(self, batch, found):
        """The rows that are there make their minutes anew. Rows may be gone, so a stored minute stays when they do not make it, or when it
        holds more seconds than they do."""
        self.month_table(found)
        self.run("DELETE FROM fresh_minutes WHERE EXISTS (SELECT 1 FROM month_rows "
                 "WHERE %s AND month_rows.seconds > fresh_minutes.seconds)" % SAME_MINUTE)
        self.run("DELETE FROM month_rows WHERE EXISTS (SELECT 1 FROM fresh_minutes WHERE %s)" % SAME_MINUTE)
        self.write_month(batch, found.day)

    def write_month(self, batch, day):
        self.run("INSERT INTO month_rows BY NAME SELECT * FROM fresh_minutes")
        if self.one("SELECT count(*) FROM month_rows")[0]:
            self.write(batch, names.month_file(day), "SELECT * FROM month_rows ORDER BY machine, minute_us")
