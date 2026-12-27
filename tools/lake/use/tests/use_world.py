"""Invented raw `measure` tables, `measureparts` lists and configs for testing tools/lake/use."""

import contextlib
import io
import os
import pathlib
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE.parents[1] / "tables"))
sys.dont_write_bytecode = True


def start_with_duckdb(script):
    """Restart inside uv offline when duckdb==2.0.1 is not installed directly."""
    try:
        import duckdb  # noqa: F401
        if duckdb.__version__ == "2.0.1":
            return
    except ImportError:
        pass
    program = os.environ.get("LAKE_UV") or "uv"
    os.execvp(
        program,
        [program, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B", script] + sys.argv[1:],
    )


start_with_duckdb(str(pathlib.Path(sys.argv[0]).resolve()))

import duckdb

import lake_files
import use

RAW_SCHEMAS = {
    "visit": (
        ("hub", "USMALLINT"),
        ("file_start", "UBIGINT"),
        ("start", "UBIGINT"),
        ("writer", "BIGINT"),
        ("number", "UBIGINT"),
        ("time_us", "BIGINT"),
        ("machine", "BIGINT"),
        ("program", "VARCHAR"),
        ("version", "VARCHAR"),
        ("source", "BIGINT"),
        ("phase", "BIGINT"),
        ("role", "BIGINT"),
        ("platform", "BIGINT"),
        ("browser", "BIGINT"),
        ("visit", "UBIGINT"),
        ("mark", "UBIGINT"),
        ("length_s", "BIGINT"),
        ("browser_version", "BIGINT"),
        ("width_tens", "BIGINT"),
        ("height_tens", "BIGINT"),
        ("brand", "VARCHAR"),
    ),
    "seen": (
        ("hub", "USMALLINT"),
        ("file_start", "UBIGINT"),
        ("start", "UBIGINT"),
        ("writer", "BIGINT"),
        ("number", "UBIGINT"),
        ("time_us", "BIGINT"),
        ("machine", "BIGINT"),
        ("program", "VARCHAR"),
        ("version", "VARCHAR"),
        ("source", "BIGINT"),
        ("place", "BIGINT"),
        ("visit", "UBIGINT"),
        ("what", "BIGINT"),
        ("screen", "VARCHAR"),
        ("element", "VARCHAR"),
    ),
    "trouble": (
        ("hub", "USMALLINT"),
        ("file_start", "UBIGINT"),
        ("start", "UBIGINT"),
        ("writer", "BIGINT"),
        ("number", "UBIGINT"),
        ("time_us", "BIGINT"),
        ("machine", "BIGINT"),
        ("program", "VARCHAR"),
        ("version", "VARCHAR"),
        ("source", "BIGINT"),
        ("place", "BIGINT"),
        ("visit", "UBIGINT"),
        ("what", "BIGINT"),
        ("screen", "VARCHAR"),
        ("element", "VARCHAR"),
        ("touched", "BIGINT"),
    ),
}

EPOCH_DAY = 20500
DAY_S = 86400
SECOND = 1000000


def day_text(offset):
    import datetime
    return (datetime.date(1970, 1, 1) + datetime.timedelta(days=EPOCH_DAY + offset)).isoformat()


def at_us(offset, hour=10, minute=0, second=0):
    return ((EPOCH_DAY + offset) * DAY_S + hour * 3600 + minute * 60 + second) * SECOND


def now_s(offset=0, hour=12):
    return (EPOCH_DAY + offset) * DAY_S + hour * 3600


def fnv1a_hex(name):
    value = 2166136261
    for byte in name.encode("ascii"):
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return "%08x" % value


def write_parts_file(path, pairs):
    """Write a `measureparts` file (`names 1` header + 7 tab-separated columns)."""
    lines = ["names 1"]
    for item in sorted(pairs):
        screen, element = item[0], item[1]
        kind = item[2] if len(item) > 2 else "Button"
        pressed = item[3] if len(item) > 3 else "yes"
        folder = item[4] if len(item) > 4 else "systems/demo"
        lines.append("\t".join((screen, fnv1a_hex(screen), element, fnv1a_hex(element), kind, pressed, folder)))
    pathlib.Path(path).write_text("\n".join(lines) + "\n", encoding="ascii")


def make_visit(number, time_us, visit, mark, **fields):
    row = {
        "hub": 1,
        "file_start": 1,
        "start": 1,
        "writer": 1,
        "number": number,
        "time_us": time_us,
        "machine": 1,
        "program": "demo",
        "version": "v1",
        "source": 1,
        "phase": 1,
        "role": 1,
        "platform": 1,
        "browser": 1,
        "visit": visit,
        "mark": mark,
        "length_s": 0,
        "browser_version": 100,
        "width_tens": 192,
        "height_tens": 108,
        "brand": "acme",
    }
    row.update(fields)
    return row


def make_seen(number, time_us, visit, place, what, screen, element="", **fields):
    row = {
        "hub": 1,
        "file_start": 1,
        "start": 1,
        "writer": 1,
        "number": number,
        "time_us": time_us,
        "machine": 1,
        "program": "demo",
        "version": "v1",
        "source": 1,
        "place": place,
        "visit": visit,
        "what": what,
        "screen": screen,
        "element": element,
    }
    row.update(fields)
    return row


def make_trouble(number, time_us, visit, place, what, screen, element="", touched=0, **fields):
    row = {
        "hub": 1,
        "file_start": 1,
        "start": 1,
        "writer": 1,
        "number": number,
        "time_us": time_us,
        "machine": 1,
        "program": "demo",
        "version": "v1",
        "source": 1,
        "place": place,
        "visit": visit,
        "what": what,
        "screen": screen,
        "element": element,
        "touched": touched,
    }
    row.update(fields)
    return row


def _sql_value(value, col_type):
    if value is None:
        return "CAST(NULL AS %s)" % col_type
    if col_type == "VARCHAR":
        return lake_files.literal(str(value))
    return "CAST(%d AS %s)" % (int(value), col_type)


class UseWorld(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "home"
        self.lake = self.home / "lake"
        self.home.mkdir(parents=True)
        self.lake.mkdir(mode=0o700)
        self.conn = lake_files.connect()
        self.addCleanup(self.conn.close)
        self.configure()
        self._raw = {}
        self._seq = 0

    def next_num(self):
        self._seq += 1
        return self._seq

    def configure(self, *lines, free_gb=1, program="demo"):
        (self.home / "lake.conf").write_text("lake %s\nfree %d\n" % (self.lake, free_gb), encoding="utf-8")
        conf = ("lake %s/lake.conf" % self.home,)
        if program is not None:
            conf += ("program %s" % program,)
        conf += lines
        (self.home / "use.conf").write_text("\n".join(conf) + "\n", encoding="utf-8")

    def add_rows(self, kind, day_str, rows):
        self._raw.setdefault((kind, day_str), []).extend(rows)

    def add_visit(self, day_str, visit, mark, **fields):
        offset = 0
        self.add_rows("visit", day_str, [make_visit(self.next_num(), fields.pop("time_us", at_us(offset)), visit, mark, **fields)])

    def add_seen(self, day_str, visit, place, what, screen, element="", **fields):
        offset = 0
        self.add_rows("seen", day_str, [make_seen(self.next_num(), fields.pop("time_us", at_us(offset)), visit, place, what, screen, element, **fields)])

    def add_trouble(self, day_str, visit, place, what, screen, element="", touched=0, **fields):
        offset = 0
        self.add_rows(
            "trouble",
            day_str,
            [make_trouble(self.next_num(), fields.pop("time_us", at_us(offset)), visit, place, what, screen, element, touched, **fields)],
        )

    def flush_raw(self, part_name="day.parquet"):
        for (kind, day_str), rows in sorted(self._raw.items()):
            schema = RAW_SCHEMAS[kind]
            selects = []
            for row in rows:
                exprs = ["%s AS %s" % (_sql_value(row[col], col_type), col) for col, col_type in schema]
                selects.append("SELECT " + ", ".join(exprs))
            query = " UNION ALL ".join(selects)
            out_path = self.lake / "measure" / kind / day_str / part_name
            out_path.parent.mkdir(parents=True, exist_ok=True)
            lake_files.write_parquet(self.conn, query, str(out_path))
        self._raw.clear()

    def run_use(self, words, now=None):
        out, err = io.StringIO(), io.StringIO()
        ts = now_s(1) if now is None else now
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = use.main([str(self.home / "use.conf"), *words], ts)
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def read_table(self, kind, day_str=None, columns="*", program="demo"):
        if day_str is not None:
            path = self.lake / "use" / program / kind / ("%s.parquet" % day_str)
            if not path.exists():
                return []
            paths = [str(path)]
        else:
            paths = sorted(str(p) for p in (self.lake / "use" / program / kind).glob("*.parquet"))
            if not paths:
                return []
        res = self.conn.execute("SELECT %s FROM read_parquet(%s) ORDER BY ALL" % (columns, paths))
        names = [desc[0] for desc in res.description]
        return [dict(zip(names, row)) for row in res.fetchall()]

    def use_files(self):
        base = self.lake / "use"
        if not base.exists():
            return []
        return sorted(str(p.relative_to(self.lake)) for p in base.rglob("*") if p.is_file())
