"""python3 -I -B tools/lake/bare/tests/test_bare.py -v: bare copy of the event lake. DuckDB comes through uv, offline."""

import contextlib
import io
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
LAKE_TOOLS = HERE.parent.parent
sys.path[:0] = [str(HERE.parent), str(LAKE_TOOLS / "names"), str(LAKE_TOOLS / "tables"), str(LAKE_TOOLS / "tables" / "tests")]
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    uv = os.environ.get("LAKE_UV") or "uv"
    os.execvp(uv, [uv, "run", "--offline", "--no-project", "--with", "duckdb==2.0.1", "python", "-I", "-B", str(HERE / "test_bare.py")] + sys.argv[1:])

import bare
import lake_files
import typed

MADE = (LAKE_TOOLS.parent / "evnames" / "tests" / "made.names").read_text(encoding="ascii")
HEAD = ["head_system", "head_kind", "head_seq", "head_cause", "head_time_us", "head_received", "head_origin_system", "head_origin_seq", "head_version"]
MARKS = ("rt rt.started field starts\n"
         "shop.till till.wide field tiny\n"
         "shop.till till.wide field middle\n"
         "shop.till till.batch field count\n"
         "shop.till till.batch record code\n")
BASE_TIME = 1767312000000000
MARKER = b"marker"


def wide_payload(tiny, huge=1, deep=-1, large=2, cold=-2, middle=3, below=-3, minus=-4):
    return struct.pack("<QqIiHhBb2x", huge, deep, large, cold, middle, below, tiny, minus)


def note_payload(first, second, amount=-9, who_number=77):
    return struct.pack("<qHBxI", amount, len(first), len(second), who_number) + first + second


def batch_payload(count, first_figure=-1, first_code=65535, second_figure=5, second_code=2):
    return struct.pack("<B7x", count) + struct.pack("<qH6x", first_figure, first_code) + struct.pack("<qH6x", second_figure, second_code)


def run_killed(left, conf_path, marks_path):
    import lakekit

    bare.HARMLESS = marks_path
    killer = lakekit.Killer(left)
    write_parquet = lake_files.write_parquet
    for module in (bare, lake_files):
        module.os = killer
        module.open = lambda path, mode="r", **more: (killer.writes(path, open, path, mode, **more) if "w" in mode else open(path, mode, **more))
    lake_files.write_parquet = lambda connection, query, path: killer.writes(path, write_parquet, connection, query, path)
    return bare.run([conf_path])


class BareBase(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name) / "home"
        self.home.mkdir(mode=0o700)
        self.lake = self.home / "lake"
        self.lake.mkdir(mode=0o700)
        self.bare = self.lake / "bare"
        (self.lake / "marks").write_text("", encoding="ascii")
        self.names = self.home / "made.names"
        self.names.write_text(MADE, encoding="ascii")
        self.marks = self.home / "harmless.txt"
        self.marks.write_text(MARKS, encoding="ascii")
        self.conf = self.home / "bare.conf"
        self.write_conf()
        self.addCleanup(setattr, bare, "HARMLESS", bare.HARMLESS)
        bare.HARMLESS = str(self.marks)
        self.connection = duckdb.connect()
        self.connection.execute("SET threads = 1")

    def write_conf(self, text=None):
        if text is None:
            text = "lake %s\nnames %s\n" % (self.lake, self.names)
        self.conf.write_text(text, encoding="utf-8")

    def put(self, system, kind, payloads, first=1, version=None, day="2026-01-02"):
        folder = self.lake / str(system) / str(kind) / day
        folder.mkdir(parents=True, exist_ok=True)
        connection = duckdb.connect()
        connection.execute("CREATE TABLE part (system USMALLINT, kind USMALLINT, seq UBIGINT, cause UBIGINT, time_us BIGINT, received BOOLEAN, "
                           "origin_system USMALLINT, origin_seq UBIGINT, payload BLOB%s)" % ("" if version is None else ", version UINTEGER"))
        for seq, payload in enumerate(payloads, first):
            row = [system, kind, seq, 0, BASE_TIME + seq, False, 0, 0, payload] + ([] if version is None else [version])
            connection.execute("INSERT INTO part VALUES (%s)" % ", ".join("?" * len(row)), row)
        path = str(folder / ("part-%d-%d.parquet" % (first, first + len(payloads) - 1)))
        connection.execute("COPY part TO %s (FORMAT parquet)" % typed.literal(path))
        return pathlib.Path(path)

    def fill(self):
        self.put(1, 1, [struct.pack("<Q", 3)], first=1)
        self.put(1, 4096, [wide_payload(4), wide_payload(5)], first=2)
        self.put(1, 4096, [wide_payload(6)], first=7, version=12, day="2026-01-03")
        self.put(1, 4097, [struct.pack("<3H2B2i4s8s", 1, 2, 3, 5, 6, -1, 7, b"mark", b"marker\0\0")], first=4)
        self.put(1, 4098, [note_payload(b"markerword", b"marker")], first=5)
        self.put(1, 4099, [batch_payload(2)], first=6)
        self.put(1, 61440, [struct.pack("<Q", 9)], first=8, day="unknown")
        self.put(2, 77, [b"markerword"], first=1)

    def run_bare(self, *words, conf=None):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = bare.main([str(conf or self.conf)] + list(words))
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def read_file(self, path):
        answer = self.connection.execute("FROM read_parquet(%s, hive_partitioning = false)" % typed.literal(str(path)))
        return [column[0] for column in answer.description], answer.fetchall()

    def full_files(self):
        found = {}
        for path in sorted(self.lake.rglob("*.parquet")):
            rel = path.relative_to(self.lake)
            if rel.parts[0] != "bare":
                found[str(rel)] = path
        return found

    def bare_files(self):
        if not self.bare.exists():
            return {}
        found = {}
        for path in sorted(self.bare.rglob("*.parquet")):
            rel = path.relative_to(self.bare)
            if rel.parts[0] != "work":
                found[str(rel)] = path
        return found

    def bare_bytes(self):
        return {rel: path.read_bytes() for rel, path in self.bare_files().items()}

    def stats(self, include_made=False):
        found = {rel: (path.stat().st_ino, path.stat().st_mtime_ns) for rel, path in self.bare_files().items()}
        if include_made:
            made = self.bare / "made"
            found["made"] = (made.stat().st_ino, made.stat().st_mtime_ns)
        return found

    def unpack_bytes(self, source, name):
        out = self.home / "unpacked"
        out.mkdir(exist_ok=True)
        target = out / name
        self.connection.execute("COPY (FROM read_parquet(%s, hive_partitioning = false)) TO %s (FORMAT parquet, COMPRESSION uncompressed)" % (
            typed.literal(str(source)), typed.literal(str(target))))
        return target.read_bytes()


class CopyTests(BareBase):
    def test_the_copy_is_as_written_down(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 8 files made, 0 made again, 0 removed")
        self.assertIn("1 kinds are not in the names", self.err)
        full, copied = self.full_files(), self.bare_files()
        self.assertEqual(sorted(copied), sorted(full))
        expected = {
            "1/1/2026-01-02/part-1-1.parquet": (["starts"], [(1, None, 3)]),
            "1/4096/2026-01-02/part-2-3.parquet": (["middle", "tiny"], [(2, None, 3, 4), (3, None, 3, 5)]),
            "1/4096/2026-01-03/part-7-7.parquet": (["middle", "tiny"], [(7, 12, 3, 6)]),
            "1/4097/2026-01-02/part-4-4.parquet": ([], [(4, None)]),
            "1/4098/2026-01-02/part-5-5.parquet": ([], [(5, None)]),
            "1/4099/2026-01-02/part-6-6.parquet": (["count", "tail_records"], [(6, None, 2, [{"code": 65535}, {"code": 2}])]),
            "1/61440/unknown/part-8-8.parquet": ([], [(8, None)]),
            "2/77/2026-01-02/part-1-1.parquet": ([], [(1, None)]),
        }
        for rel, (extra, rows) in expected.items():
            columns, actual = self.read_file(copied[rel])
            self.assertEqual(columns, HEAD + extra, rel)
            self.assertNotIn("payload", columns, rel)
            self.assertEqual([row[2:3] + row[8:] for row in actual], rows, rel)

    def test_r11_marker_words_are_in_no_bare_file(self):
        rare = {
            "huge": struct.pack("<Q", 0x6D61726B65727321),
            "deep": struct.pack("<q", -0x2152414B45524321),
            "large": struct.pack("<I", 0x6D61726B),
            "cold": struct.pack("<i", -0x3252414D),
            "level_one": struct.pack("<i", -0x4352414D),
            "level_two": struct.pack("<i", 0x5452414D),
            "amount": struct.pack("<q", -0x123456789ABCDEF0),
            "who_number": struct.pack("<I", 0x77686F39),
            "times": struct.pack("<Q", 0x54494D4553313233),
            "figure": struct.pack("<q", -0x4649475552453031),
        }
        self.put(1, 1, [struct.pack("<Q", 3)], first=1)
        self.put(1, 4096, [wide_payload(4, huge=0x6D61726B65727321, deep=-0x2152414B45524321,
                                        large=0x6D61726B, cold=-0x3252414D, middle=3, below=-3, minus=-4)], first=2)
        self.put(1, 4097, [struct.pack("<3H2B2i4s8s", 1, 2, 3, 5, 6, -0x4352414D, 0x5452414D, b"mark", b"marker\0\0")], first=4)
        self.put(1, 4098, [note_payload(b"markerword", b"marker", amount=-0x123456789ABCDEF0, who_number=0x77686F39)], first=5)
        self.put(1, 4099, [batch_payload(2, first_figure=-0x4649475552453031, second_figure=5)], first=6)
        self.put(1, 61440, [struct.pack("<Q", 0x54494D4553313233)], first=8, day="unknown")
        self.put(2, 77, [b"markerword"], first=1)
        self.assertEqual(self.run_bare(), 0, self.err)
        allowed = {
            "1/1/2026-01-02/part-1-1.parquet": HEAD + ["starts"],
            "1/4096/2026-01-02/part-2-2.parquet": HEAD + ["middle", "tiny"],
            "1/4097/2026-01-02/part-4-4.parquet": HEAD,
            "1/4098/2026-01-02/part-5-5.parquet": HEAD,
            "1/4099/2026-01-02/part-6-6.parquet": HEAD + ["count", "tail_records"],
            "1/61440/unknown/part-8-8.parquet": HEAD,
            "2/77/2026-01-02/part-1-1.parquet": HEAD,
        }
        blobs = [self.out.encode(), self.err.encode()]
        for path in sorted(self.bare.rglob("*")):
            if path.is_file():
                blobs.append(path.read_bytes())
        for index, (rel, path) in enumerate(sorted(self.bare_files().items())):
            columns, _ = self.read_file(path)
            self.assertEqual(columns, allowed[rel], rel)
            blobs.append(self.unpack_bytes(path, "bare-%d.parquet" % index))
        needles = {"marker": MARKER} | rare
        for blob in blobs:
            for name, needle in needles.items():
                self.assertNotIn(needle, blob, name)
        full_unpacked = self.unpack_bytes(self.full_files()["1/4098/2026-01-02/part-5-5.parquet"], "full-note.parquet")
        self.assertIn(MARKER, full_unpacked)

    def test_a_field_that_becomes_content_leaves_the_old_days(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.stats()
        self.marks.write_text(MARKS.replace("shop.till till.wide field tiny\n", ""), encoding="ascii")
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 2 made again, 0 removed")
        after = self.stats()
        for rel, path in self.bare_files().items():
            columns, _ = self.read_file(path)
            self.assertNotIn("tiny", columns, rel)
            if "/4096/" in rel:
                self.assertIn("middle", columns, rel)
            else:
                self.assertEqual(after[rel], before[rel], rel)
        before_third = self.stats(include_made=True)
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 0 made again, 0 removed")
        self.assertEqual(self.stats(include_made=True), before_third)

    def test_old_days_are_made_again_first(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        self.marks.write_text(MARKS.replace("shop.till till.wide field tiny\n", ""), encoding="ascii")
        self.put(1, 4096, [wide_payload(9)], first=9, day="2026-01-04")
        order = []
        real_os = os
        bare_dir = str(self.bare)

        class Recorder:
            def __getattr__(self, name):
                return getattr(real_os, name)

            def replace(self, source, target):
                order.append(os.path.relpath(target, bare_dir))
                return real_os.replace(source, target)

        recorder = Recorder()
        old_bare_os, old_files_os = bare.os, lake_files.os
        bare.os = recorder
        lake_files.os = recorder
        try:
            self.assertEqual(self.run_bare(), 0, self.err)
        finally:
            bare.os = old_bare_os
            lake_files.os = old_files_os
        self.assertEqual(order, [
            "made",
            "1/4096/2026-01-02/part-2-3.parquet",
            "1/4096/2026-01-03/part-7-7.parquet",
            "made",
            "1/4096/2026-01-04/part-9-9.parquet",
        ])

    def test_a_mark_taken_back_after_a_broken_run(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        before, before_made = self.bare_bytes(), (self.bare / "made").read_bytes()
        first, second = "1/4096/2026-01-02/part-2-3.parquet", "1/4096/2026-01-03/part-7-7.parquet"
        whole = (self.lake / second).read_bytes()
        (self.lake / second).write_bytes(whole[:20])
        self.marks.write_text(MARKS + "shop.till till.wide field large\n", encoding="ascii")
        self.assertEqual(self.run_bare(), 6, self.err)
        self.assertIn("large", self.read_file(self.bare / first)[0])
        (self.lake / second).write_bytes(whole)
        self.marks.write_text(MARKS, encoding="ascii")
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 2 made again, 0 removed")
        for rel, path in self.bare_files().items():
            self.assertNotIn("large", self.read_file(path)[0], rel)
        self.assertEqual(self.bare_bytes(), before)
        self.assertEqual((self.bare / "made").read_bytes(), before_made)

    def test_a_field_that_becomes_harmless_comes(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        self.marks.write_text(MARKS + "shop.till till.wide field large\n", encoding="ascii")
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 2 made again, 0 removed")
        for rel in ("1/4096/2026-01-02/part-2-3.parquet", "1/4096/2026-01-03/part-7-7.parquet"):
            columns, rows = self.read_file(self.bare / rel)
            self.assertIn("large", columns)
            large_index = columns.index("large")
            self.assertEqual([row[large_index] for row in rows], [2] * len(rows))

    def test_counts_are_equal(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.run_bare("check"), 0, self.err)
        self.assertEqual(self.out.strip(), "9 rows, 9 in the copy, 0 days differ")
        counts = bare.counts_of(self.connection, str(self.bare))
        for key in ((1, 4097, "2026-01-02"), (1, 61440, "unknown"), (2, 77, "2026-01-02")):
            self.assertEqual(counts[key], 1, key)

    def test_check_names_a_day_that_differs(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        copied_day = self.bare / "1" / "4096" / "2026-01-03" / "part-7-7.parquet"
        full_day = self.lake / "1" / "4096" / "2026-01-03" / "part-7-7.parquet"
        copied_day.unlink()
        self.assertEqual(self.run_bare("check"), 8, self.err)
        self.assertIn("system 1 kind 4096 day 2026-01-03: 1 rows, 0 in the copy", self.out)
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 1 files made, 0 made again, 0 removed")
        full_day.unlink()
        self.assertEqual(self.run_bare("check"), 8, self.err)
        self.assertIn("system 1 kind 4096 day 2026-01-03: 0 rows, 1 in the copy", self.out)
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 0 made again, 1 removed")
        self.assertFalse(copied_day.exists())
        self.assertEqual(self.run_bare("check"), 0, self.err)
        self.assertEqual(self.out.strip(), "8 rows, 8 in the copy, 0 days differ")

    def test_the_copy_equals_the_bare_views(self):
        self.fill()
        self.put(1, 1, [struct.pack("<Q", 11)], first=10, version=0, day="2026-01-04")
        self.assertEqual(self.run_bare(), 0, self.err)
        kinds = typed.read_names(MADE)
        harmless = typed.read_harmless(MARKS)
        connection = duckdb.connect()
        connection.execute("SET threads = 1")
        connection.execute(typed.sql_of(kinds, str(self.lake), harmless))
        for kind in kinds:
            view = connection.execute("SELECT * FROM %s ORDER BY head_seq" % typed.view_name(kind))
            view_columns = [column[0] for column in view.description]
            view_rows = view.fetchall()
            pattern = self.bare / str(kind.system) / str(kind.number) / "*" / "*.parquet"
            files = sorted(self.bare.glob("%d/%d/*/*.parquet" % (kind.system, kind.number)))
            if not files:
                self.assertEqual(view_rows, [], typed.view_name(kind))
                continue
            copied = connection.execute("SELECT * FROM read_parquet(%s, hive_partitioning = false) ORDER BY head_seq" % typed.literal(str(pattern)))
            copied_columns = [column[0] for column in copied.description]
            copied_rows = copied.fetchall()
            self.assertEqual(copied_columns, view_columns, typed.view_name(kind))
            self.assertEqual(copied_rows, view_rows, typed.view_name(kind))

    def test_a_short_payload_keeps_its_row(self):
        self.put(1, 1, [b"", bytes(7), struct.pack("<Q", 5)], first=1)
        self.assertEqual(self.run_bare(), 0, self.err)
        columns, rows = self.read_file(self.bare / "1" / "1" / "2026-01-02" / "part-1-3.parquet")
        self.assertEqual(columns, HEAD + ["starts"])
        self.assertEqual([(row[2], row[9]) for row in rows], [(1, None), (2, None), (3, 5)])

        cut = batch_payload(2, second_code=0x1234)
        self.put(1, 4099, [b"", b"\x02\0\0", batch_payload(2), batch_payload(3), cut[:8 + 16 + 10], cut[:8 + 16 + 9], cut[:8 + 16 + 8]], first=4)
        self.assertEqual(self.run_bare(), 0, self.err)
        columns, rows = self.read_file(self.bare / "1" / "4099" / "2026-01-02" / "part-4-10.parquet")
        self.assertEqual(columns, HEAD + ["count", "tail_records"])
        nothing = {"code": None}
        self.assertEqual([row[2:3] + row[9:] for row in rows], [
            (4, None, [nothing] * 4),
            (5, None, [nothing] * 4),
            (6, 2, [{"code": 65535}, {"code": 2}]),
            (7, 3, [{"code": 65535}, {"code": 2}, nothing]),
            (8, 2, [{"code": 65535}, {"code": 0x1234}]),
            (9, 2, [{"code": 65535}, {"code": 0x34}]),
            (10, 2, [{"code": 65535}, nothing]),
        ])

    def test_bytes_and_texts_are_refused(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.bare_bytes()
        before_made = (self.bare / "made").read_bytes()
        cases = (
            ("shop.till till.lists field digest\n", "till.lists digest holds bytes: it cannot be harmless"),
            ("shop.till till.lists field pair\n", "till.lists pair holds bytes: it cannot be harmless"),
            ("shop.till till.lists field word\n", "word"),
            ("shop.till till.note field first_bytes\n", "first_bytes"),
        )
        for line, expected in cases:
            self.marks.write_text(MARKS + line, encoding="ascii")
            self.assertEqual(self.run_bare(), 2, line)
            self.assertIn(expected, self.err)
            self.assertEqual(self.bare_bytes(), before, line)
            self.assertEqual((self.bare / "made").read_bytes(), before_made, line)

    def test_duplicate_kinds_are_refused(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.bare_bytes()
        before_made = (self.bare / "made").read_bytes()
        extra = ("kind\t1\t4096\tshop\tshop.till\ttill.shadow\tinternal\t8\tnone\t0\t0\tsystems/shop/till/catalog\n"
                 "field\tsecret\tchar\t0\t8\tplain\n")
        self.names.write_text(MADE + extra, encoding="ascii")
        self.marks.write_text(MARKS + "shop.till till.shadow field secret\n", encoding="ascii")
        self.assertEqual(self.run_bare(), 2, self.err)
        self.assertIn("two kinds have system 1 kind 4096", self.err)
        self.assertEqual(self.bare_bytes(), before)
        self.assertEqual((self.bare / "made").read_bytes(), before_made)

    def test_duplicate_columns_are_refused(self):
        self.put(1, 1, [struct.pack("<Q", 3)], first=1)
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.bare_bytes()
        before_made = (self.bare / "made").read_bytes()
        self.put(1, 4096, [wide_payload(4)], first=2)
        names_text = ("lakenames\t1\tmade\n"
                      "kind\t1\t1\tshop\trt\trt.started\texternal\t8\tnone\t0\t0\tlib/rt/evdecl\n"
                      "field\tstarts\tu64\t0\t1\tplain\n"
                      "kind\t1\t4096\tshop\tshop.till\ttill.collide\tinternal\t32\tnone\t0\t0\tsystems/shop/till/catalog\n"
                      "field\thead.seq\tu64\t0\t1\tplain\n"
                      "field\thead_seq\tu64\t8\t1\tplain\n"
                      "field\talpha.beta\tu64\t16\t1\tplain\n"
                      "field\talpha_beta\tu64\t24\t1\tplain\n")
        self.names.write_text(names_text, encoding="ascii")
        cases = (
            "shop.till till.collide field head.seq\nshop.till till.collide field head_seq\n",
            "shop.till till.collide field head.seq\n",
            "shop.till till.collide field alpha.beta\nshop.till till.collide field alpha_beta\n",
        )
        for extra in cases:
            self.marks.write_text("rt rt.started field starts\n" + extra, encoding="ascii")
            self.assertEqual(self.run_bare(), 2, extra)
            self.assertIn("two columns of till.collide have one name", self.err)
            self.assertEqual(self.bare_bytes(), before, extra)
            self.assertEqual((self.bare / "made").read_bytes(), before_made, extra)

    def test_bad_mark_on_absent_kind_is_refused(self):
        self.put(1, 1, [struct.pack("<Q", 3)], first=1)
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.bare_bytes()
        before_made = (self.bare / "made").read_bytes()
        cases = (
            ("shop.till till.lists field digest\n", "till.lists digest holds bytes: it cannot be harmless"),
            ("shop.till till.lists field word\n", "word"),
            ("shop.till till.note field first_bytes\n", "first_bytes"),
        )
        for line, expected in cases:
            self.marks.write_text("rt rt.started field starts\n" + line, encoding="ascii")
            self.assertEqual(self.run_bare(), 2, line)
            self.assertIn(expected, self.err)
            self.assertEqual(self.bare_bytes(), before, line)
            self.assertEqual((self.bare / "made").read_bytes(), before_made, line)

    def test_a_run_without_news_writes_nothing(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.stats(include_made=True)
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 0 made again, 0 removed")
        self.assertEqual(self.stats(include_made=True), before)

    def test_a_damaged_list_makes_all_again(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        made_path = self.bare / "made"
        good_made = made_path.read_bytes()
        made_path.write_bytes(good_made[:len(good_made) // 2])
        self.assertEqual(self.run_bare(), 0, self.err)
        self.assertEqual(self.out.strip(), "bare: 0 files made, 8 made again, 0 removed")
        self.assertEqual(made_path.read_bytes(), good_made)

    def run_story(self, old_dir, expected_files, expected_made, old_bytes, new_digest=None, killed_marks=None):
        def check_no_tiny_with_new_digest():
            made_path = self.bare / "made"
            if new_digest is None or not made_path.exists():
                return
            made = bare.read_made(str(self.bare))
            if made.get((1, 4096)) == new_digest:
                for rel, path in self.bare_files().items():
                    if rel.startswith("1/4096/"):
                        columns, _ = self.read_file(path)
                        self.assertNotIn("tiny", columns, rel)

        left = 0
        while left < 400:
            if self.bare.exists():
                shutil.rmtree(self.bare)
            if old_dir is not None:
                shutil.copytree(old_dir, self.bare)
            done = subprocess.run([sys.executable, "-I", "-B", str(HERE / "test_bare.py"), "--killed", str(left), str(self.conf), str(killed_marks or self.marks)],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
            for rel, data in self.bare_bytes().items():
                self.assertIn(data, (old_bytes.get(rel), expected_files.get(rel)), (left, rel))
            check_no_tiny_with_new_digest()
            if done.returncode == 0:
                break
            self.assertEqual(done.returncode, -9, left)
            self.assertEqual(self.run_bare(), 0, (left, self.err))
            self.assertEqual(self.bare_bytes(), expected_files, left)
            self.assertEqual((self.bare / "made").read_bytes(), expected_made, left)
            self.assertEqual(os.listdir(self.bare / "work"), [], left)
            left += 1
        self.assertLess(left, 400)
        return left

    def test_a_stop_at_every_step(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        story_a_files = self.bare_bytes()
        story_a_made = (self.bare / "made").read_bytes()
        old_copy = self.home / "old_copy"
        shutil.copytree(self.bare, old_copy)
        left_a = self.run_story(None, story_a_files, story_a_made, {})
        self.assertGreater(left_a, 80)

        self.marks.write_text(MARKS.replace("shop.till till.wide field tiny\n", ""), encoding="ascii")
        self.put(1, 4096, [wide_payload(9)], first=9, day="2026-01-04")
        (self.lake / "1" / "4096" / "2026-01-03" / "part-7-7.parquet").unlink()
        if self.bare.exists():
            shutil.rmtree(self.bare)
        shutil.copytree(old_copy, self.bare)
        self.assertEqual(self.run_bare(), 0, self.err)
        story_b_files = self.bare_bytes()
        story_b_made = (self.bare / "made").read_bytes()
        new_digest = bare.read_made(str(self.bare))[(1, 4096)]
        left_b = self.run_story(old_copy, story_b_files, story_b_made, story_a_files, new_digest=new_digest)
        self.assertGreater(left_b, 20)

    def test_a_mark_taken_back_after_a_stop_at_every_step(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        plain_files, plain_made = self.bare_bytes(), (self.bare / "made").read_bytes()
        old_copy = self.home / "old_copy"
        shutil.copytree(self.bare, old_copy)
        more_marks = self.home / "more_marks.txt"
        more_marks.write_text(MARKS + "shop.till till.wide field large\n", encoding="ascii")
        bare.HARMLESS = str(more_marks)
        self.assertEqual(self.run_bare(), 0, self.err)
        more_files = self.bare_bytes()
        self.assertNotEqual(more_files, plain_files)
        bare.HARMLESS = str(self.marks)
        self.assertGreater(self.run_story(old_copy, plain_files, plain_made, more_files, killed_marks=more_marks), 20)

    def test_what_is_no_lake(self):
        no_marks = self.home / "no_marks"
        no_marks.mkdir()
        empty = self.home / "empty"
        empty.mkdir()
        cases = (
            ("lake %s\nnames %s\n" % (no_marks, self.names), [], 3, no_marks / "bare"),
            ("lake %s\nnames %s\n" % (empty, self.names), [], 3, empty / "bare"),
            ("lake %s\n" % self.lake, [], 2, self.bare),
            ("lake %s\nlake %s\nnames %s\n" % (self.lake, self.lake, self.names), [], 2, self.bare),
            ("lake %s\nnames %s\nother value\n" % (self.lake, self.names), [], 2, self.bare),
            ("lake %s\nnames %s/*\n" % (self.lake, self.home), [], 2, self.bare),
            ("lake %s\nnames %s\0\n" % (self.lake, self.names), [], 2, self.bare),
            ("lake relative/lake\nnames %s\n" % self.names, [], 2, self.bare),
            ("lake %s\nnames %s\n" % (self.lake, self.names), [], 1, self.bare),
        )
        for text, extra, expected_code, bare_folder in cases:
            self.write_conf(text)
            args = ["copy"] if expected_code == 1 else extra
            self.assertEqual(self.run_bare(*args), expected_code, (text, args))
            if bare_folder.exists():
                self.assertEqual(list(bare_folder.rglob("*.parquet")), [])
                self.assertFalse((bare_folder / "made").exists())

        self.fill()
        self.write_conf("lake %s\nnames %s\n" % (self.lake, self.home / "privateword.txt"))
        self.assertEqual(self.run_bare(), 2, self.err)
        self.assertEqual(self.err, "bare: the file of `names` cannot be read\n")
        self.assertEqual(self.bare_files(), {})
        self.assertFalse((self.bare / "made").exists())

        bad_names = self.home / "cut.names"
        bad_names.write_text(MADE[:-10], encoding="ascii")
        self.write_conf("lake %s\nnames %s\n" % (self.lake, bad_names))
        self.assertEqual(self.run_bare(), 2, self.err)
        self.assertEqual(self.bare_files(), {})
        self.assertFalse((self.bare / "made").exists())

        self.write_conf()
        self.marks.write_text(MARKS + "not valid\n", encoding="ascii")
        self.assertEqual(self.run_bare(), 2, self.err)
        self.assertEqual(self.bare_files(), {})
        self.assertFalse((self.bare / "made").exists())

        self.marks.write_text(MARKS, encoding="ascii")
        with lake_files.open_lake(str(self.bare)):
            self.assertEqual(self.run_bare(), 7, self.err)

        self.bare.chmod(0o755)
        self.assertEqual(self.run_bare(), 3, self.err)
        self.assertEqual(self.bare_files(), {})
        self.assertFalse((self.bare / "made").exists())

    def test_a_damaged_full_file(self):
        self.fill()
        self.assertEqual(self.run_bare(), 0, self.err)
        before = self.bare_bytes()
        bad = self.lake / "1" / "1" / "2026-01-05" / "part-99-99.parquet"
        bad.parent.mkdir(parents=True, exist_ok=True)
        bad.write_bytes(b"secretmarkerval12345")
        self.assertEqual(self.run_bare(), 6, self.err)
        self.assertNotIn(str(self.lake), self.err)
        self.assertNotIn(str(self.home), self.err)
        self.assertNotIn("part-99-99", self.err)
        self.assertNotIn("secretmarker", self.err)
        self.assertEqual(self.bare_bytes(), before)


if __name__ == "__main__":
    if len(sys.argv) >= 2 and sys.argv[1] == "--killed":
        sys.exit(run_killed(int(sys.argv[2]), sys.argv[3], sys.argv[4]))
    unittest.main()
