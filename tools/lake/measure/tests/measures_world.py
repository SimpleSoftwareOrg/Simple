"""An invented hub, an invented lake, and a power cut at a chosen step. Every name, number and time here is made up."""

import contextlib
import io
import os
import pathlib
import shutil
import sys
import tempfile
import unittest
import unittest.mock

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True


def start_with_duckdb(script):
    """The tests start themselves again inside `uv`, offline, when DuckDB is not there."""
    try:
        import duckdb  # noqa: F401
    except ImportError:
        program = os.environ.get("LAKE_UV") or "uv"
        os.execvp(program, [program, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B", script] + sys.argv[1:])


start_with_duckdb(str(pathlib.Path(sys.argv[0]).resolve()))

import duckdb

import measures
import lake_files
import measures_batch
import measures_columns
import measures_names
import measures_rows

TODAY = 20500
DAY_S = 86400
MIDNIGHT = TODAY * DAY_S
NOON = MIDNIGHT + DAY_S // 2
SECOND = 1000000
USUAL = {"start": 5, "machine": 3, "program": "hub", "version": "", "source": 1, "span_ms": 1000, "seen": 1, "fold": 1, "steps": 1, "way": 1,
         "result": 1, "press_number": 0, "reacted_us": -1, "sent_us": -1, "answered_us": -1, "drawn_us": -1, "screen": "counts", "element": "plus",
         "name": "asked", "brand": "", "what": 1, "phase": 1}
REAL_PRINT = measures_rows.print_rows
NOT_KNOWN = dict.fromkeys(measures_columns.FIGURES, "")


def at(day, hour=0, minute=0, second=0):
    """Microseconds. `day` counts from TODAY, so -1 is yesterday."""
    return ((TODAY + day) * DAY_S + hour * 3600 + minute * 60 + second) * SECOND


def row(kind, number, time_us, writer=1, **fields):
    """One line as `measureprint` prints it. A figure of `machine` that is not named is not known."""
    values = {**(NOT_KNOWN if kind == "machine" else {}), **USUAL, "number": number, "time_us": time_us, "writer": writer, **fields}
    return kind, [str(values.get(name, 0)) for name in measures_columns.columns_of(kind)]


def raw_name(day, hour, start=7):
    return "m-%sT%02d0000-%d.raw" % (measures_names.day_text(TODAY + day).replace("-", ""), hour, start)


def print_made_up(_, kind, path, after, into):
    """Stands for `measureprint`: the rows after the number of writer 1 (2 for `closed`); a `lost` of writer 2 always."""
    lines = pathlib.Path(path).read_text(encoding="ascii").splitlines()[1:]
    if "damaged" in lines:
        raise measures_rows.Odd("measureprint ended with code 3")
    counted = "2" if kind == "closed" else "1"
    rows = [line.split("\t") for line in lines]
    rows = [words[1:] for words in rows if words[0] == kind and (words[2] != counted or int(words[3]) > after)]
    text = "".join("\t".join(words) + "\n" for words in [measures_columns.columns_of(kind)] + rows)
    pathlib.Path(into).write_text(text, encoding="ascii")


class Killed(BaseException):
    pass


class PowerCut:
    """Before step number `left` + 1 the power goes. Of a file that was not synced only a half stays."""

    def __init__(self, left):
        self.left, self.unsafe = left, set()

    def step(self, real, after=lambda *_: None):
        def stand_in(*words, **more):
            if self.left == 0:
                self.cut()
            self.left -= 1
            result = real(*words, **more)
            after(*[str(word) for word in words])
            return result
        return stand_in

    def cut(self):
        for path in self.unsafe:
            if os.path.exists(path):
                os.truncate(path, os.path.getsize(path) // 2)
        raise Killed

    def moved(self, old, new):
        if old in self.unsafe:
            self.unsafe.remove(old)
            self.unsafe.add(new)

    @contextlib.contextmanager
    def at_work(self):
        steps = ((os, "replace", self.moved), (os, "unlink", self.unsafe.discard), (os, "rmdir", lambda *_: None),
                 (lake_files, "sync", self.unsafe.discard), (measures_batch, "write_text", lambda path, _: self.unsafe.add(path)),
                 (lake_files, "write_parquet", lambda _, __, path: self.unsafe.add(path)))
        with contextlib.ExitStack() as stack:
            for place, name, after in steps:
                stack.enter_context(unittest.mock.patch.object(place, name, self.step(getattr(place, name), after)))
            yield


class World(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "a home"
        self.lake = self.home / "lake"
        (self.home / "hub1").mkdir(parents=True)
        (self.home / "hub2").mkdir()
        self.configure()
        stand_in = unittest.mock.patch.object(measures_rows, "print_rows", print_made_up)
        stand_in.start()
        self.addCleanup(stand_in.stop)

    def configure(self, *lines, lake=("free 1",)):
        (self.home / "lake.conf").write_text("\n".join(("lake %s" % self.lake,) + lake) + "\n", encoding="utf-8")
        base = ("lake %s/lake.conf" % self.home, "measureprint %s/measureprint" % self.home, "files 1 %s/hub1" % self.home,
                "files 2 %s/hub2" % self.home)
        (self.home / "measures.conf").write_text("\n".join(base + lines) + "\n", encoding="utf-8")

    def tell(self, name, *rows, hub=1):
        """Adds rows to a file of the hub, which begins with 64 bytes."""
        path = self.home / ("hub%d" % hub) / name
        with open(path, "a", encoding="ascii") as stream:
            if stream.tell() == 0:
                stream.write("#" * 63 + "\n")
            stream.writelines(kind + "\t" + "\t".join(words) + "\n" for kind, words in rows)
        return path

    def run_it(self, now=NOON, words=("import",)):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = measures.main([str(self.home / "measures.conf"), *words], now)
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def settle(self, now=NOON):
        """The first run reads, the second one puts the days in order."""
        self.assertEqual((self.run_it(now), self.run_it(now)), (0, 0), self.err)

    def cut_at(self, left, now=NOON):
        """True when the power went before the run was through."""
        try:
            with PowerCut(left).at_work():
                self.run_it(now)
        except Killed:
            return True
        return False

    def files(self, below="measure"):
        """The files of the lake without the notes."""
        return sorted(str(path.relative_to(self.lake)) for path in (self.lake / below).rglob("*") if path.is_file() and "marks" not in path.parts)

    def stored(self, kind, wanted="number"):
        paths = sorted(str(path) for path in (self.lake / "measure" / kind).glob("*/*.parquet"))
        return duckdb.sql("SELECT %s FROM read_parquet(%s) ORDER BY ALL" % (wanted, paths)).fetchall() if paths else []

    def numbers(self, kind):
        return [number for number, in self.stored(kind)]

    def minutes(self, wanted="*"):
        paths = sorted(str(path) for path in (self.lake / "minute" / "machine").glob("*.parquet"))
        return duckdb.sql("SELECT %s FROM read_parquet(%s) ORDER BY ALL" % (wanted, paths)).fetchall() if paths else []

    def tables(self):
        return {kind: self.stored(kind, "*") for kind in measures_names.KINDS} | {"minutes": self.minutes()}

    def cut_everywhere(self, now=NOON, meanwhile=lambda: None):
        """The same run with a power cut before each of its steps, and once more to its end. Gives the number of steps."""
        saved = self.home / "saved"
        shutil.copytree(self.lake, saved)
        self.assertEqual(self.run_it(now), 0, self.err)
        whole, left = (self.files(), self.tables()), 0
        while True:
            shutil.rmtree(self.lake)
            shutil.copytree(saved, self.lake)
            if not self.cut_at(left, now):
                return left
            for kind in measures_names.KINDS:
                self.assertEqual(len(self.stored(kind)), len(set(self.stored(kind, "hub, file_start, writer, number"))), left)
            meanwhile()
            self.assertEqual(self.run_it(now), 0, self.err)
            self.assertEqual((self.files(), self.tables()), whole, left)
            left += 1
