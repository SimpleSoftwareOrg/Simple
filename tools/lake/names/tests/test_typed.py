"""python3 -B tools/lake/names/tests/test_typed.py -v: payloads made by hand come back through the views. DuckDB comes through uv, offline."""

import os
import pathlib
import random
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.dont_write_bytecode = True

try:
    import duckdb
except ImportError:
    os.execvp(os.environ.get("LAKE_UV") or "uv", [os.environ.get("LAKE_UV") or "uv", "run", "--offline", "--no-project", "--with", "duckdb==2.0.1",
                                                  "python", "-I", "-B", str(HERE / "test_typed.py")] + sys.argv[1:])

import typed

MADE = (HERE.parents[2] / "evnames" / "tests" / "made.names").read_text(encoding="ascii")
ASK = (HERE / "demo_ask.names").read_text(encoding="ascii")
HARMLESS = (HERE.parent / "harmless.txt").read_text(encoding="ascii")
HEAD = ["head_system", "head_kind", "head_seq", "head_cause", "head_time_us", "head_received", "head_origin_system", "head_origin_seq", "head_version"]
CODES = {"u8": "B", "u16": "H", "u32": "I", "u64": "Q", "i8": "b", "i16": "h", "i32": "i", "i64": "q"}
PERSON = {"digest", "address_digest", "person", "waiting", "waiting_free", "is_owner", "address_bytes", "name_bytes", "email_bytes"}
WIDE, LISTS, NOTE, BATCH = 4096, 4097, 4098, 4099


class Lake(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.lake = pathlib.Path(folder.name) / "it's a lake"
        self.lake.mkdir()

    def put(self, system, kind, payloads, first=1, version=None, day="2026-01-02"):
        """One file as tools/lake/parquet writes it; with `version` also the column that newer files have."""
        folder = self.lake / str(system) / str(kind) / day
        folder.mkdir(parents=True, exist_ok=True)
        connection = duckdb.connect()
        connection.execute("CREATE TABLE part (system USMALLINT, kind USMALLINT, seq UBIGINT, cause UBIGINT, time_us BIGINT, received BOOLEAN, "
                           "origin_system USMALLINT, origin_seq UBIGINT, payload BLOB%s)" % ("" if version is None else ", version UINTEGER"))
        for seq, payload in enumerate(payloads, first):
            row = [system, kind, seq, 7, -5, False, 0, 0, payload] + ([] if version is None else [version])
            connection.execute("INSERT INTO part VALUES (%s)" % ", ".join("?" * len(row)), row)
        path = str(folder / ("part-%d-%d.parquet" % (first, first + len(payloads) - 1)))
        connection.execute("COPY part TO %s (FORMAT parquet)" % typed.literal(path))

    def ask(self, question, names=MADE, harmless=None):
        """(columns, rows). `harmless` is a text for --bare."""
        connection = duckdb.connect()
        connection.execute("SET threads = 1")
        connection.execute(typed.sql_of(typed.read_names(names), str(self.lake), None if harmless is None else typed.read_harmless(harmless)))
        answer = connection.execute(question)
        return [column[0] for column in answer.description], answer.fetchall()

    def test_numbers_of_every_width(self):
        self.put(1, WIDE, [struct.pack("<QqIiHhBb2x", 2**64 - 1, -2**63, 2**32 - 1, -2**31, 65535, -32768, 255, -128),
                           struct.pack("<QqIiHhBb2x", 1, -1, 2, -2, 3, -3, 4, -4),
                           struct.pack("<QqIiHhBb2x", 0x0102030405060708, 2**63 - 1, 0x01020304, 2**31 - 1, 0x0102, 32767, 1, 127)])
        columns, rows = self.ask("FROM shop.till__till_wide ORDER BY head_seq")
        self.assertEqual(columns, HEAD + ["huge", "deep", "large", "cold", "middle", "below", "tiny", "minus"])
        self.assertEqual(rows[0], (1, WIDE, 1, 7, -5, False, 0, 0, None, 2**64 - 1, -2**63, 2**32 - 1, -2**31, 65535, -32768, 255, -128))
        self.assertEqual(rows[1][9:], (1, -1, 2, -2, 3, -3, 4, -4))
        self.assertEqual(rows[2][9:], (72623859790382856, 2**63 - 1, 16909060, 2**31 - 1, 258, 32767, 1, 127))

    def test_lists_bytes_and_words(self):
        self.put(1, LISTS, [struct.pack("<3H2B2i4s8s", 1, 2, 65535, 5, 6, -1, 2**31 - 1, b"\x00\xff\x10\x20", b"till\x00\x00\x00\x00"),
                            struct.pack("<3H2B2i4s8s", 0, 0, 0, 0, 0, 0, 0, bytes(4), bytes(8))] +
                 [struct.pack("<3H2B2i4s8s", 0, 0, 0, 0, 0, 0, 0, bytes(4), word) for word in (b"Zo\xc3", b"\xff\x00p", "Zoë".encode())])
        columns, rows = self.ask("SELECT * EXCLUDE (%s) FROM shop.till__till_lists ORDER BY head_seq" % ", ".join(HEAD))
        self.assertEqual(columns, ["marks", "pair", "levels", "digest", "word"])
        self.assertEqual(rows, [([1, 2, 65535], b"\x05\x06", [-1, 2147483647], b"\x00\xff\x10\x20", "till"), ([0, 0, 0], bytes(2), [0, 0], bytes(4), "")] +
                         [([0, 0, 0], bytes(2), [0, 0], bytes(4), word) for word in ("Zo\\xC3", "\\xFF\\x00p", "Zoë")])

    def test_two_texts_in_one_tail(self):
        texts = [("Zoë".encode(), b"two\ttabs"), (b"", b"x"), (b"\xff!", b""), (b"", b"")]
        self.put(1, NOTE, [struct.pack("<qHBxI", -9, len(one), len(two), 77) + one + two for one, two in texts])
        columns, rows = self.ask("SELECT * EXCLUDE (%s) FROM shop.till__till_note ORDER BY head_seq" % ", ".join(HEAD))
        self.assertEqual(columns, ["amount", "first_bytes", "second_bytes", "who_number", "first_bytes_text", "second_bytes_text"])
        self.assertEqual(rows, [(-9, 4, 8, 77, "Zoë", "two\ttabs"), (-9, 0, 1, 77, "", "x"), (-9, 2, 0, 77, "\\xFF!", ""), (-9, 0, 0, 77, "", "")])

    def test_records_in_a_tail(self):
        records = struct.pack("<qH6x", -1, 65535) + struct.pack("<qH6x", 2**40, 2)
        self.put(1, BATCH, [bytes(8), struct.pack("<B7x", 2) + records, struct.pack("<B7x", 255) + records])
        columns, rows = self.ask("SELECT count, tail_records FROM shop.till__till_batch ORDER BY head_seq")
        two = [{"figure": -1, "code": 65535}, {"figure": 2**40, "code": 2}]
        self.assertEqual(rows, [(0, []), (2, two), (255, two + [{"figure": None, "code": None}] * 2)])

    def test_a_short_payload_has_no_values(self):
        self.put(1, WIDE, [b"", bytes(31), bytes(32)])
        self.assertEqual(self.ask("SELECT head_seq, huge, minus FROM shop.till__till_wide ORDER BY head_seq")[1], [(1, None, None), (2, None, None), (3, 0, 0)])

    def test_a_kind_without_a_file_is_empty(self):
        columns, rows = self.ask("FROM shop.foreign__hinge_opened")
        self.assertEqual((columns, rows), (HEAD + ["times"], []))
        self.assertEqual(self.ask("SELECT count(*) FROM door.rt__rt_started")[1], [(0,)])

    def test_each_system_has_its_own_rows(self):
        self.put(1, 1, [struct.pack("<Q", 3)])
        self.put(2, 1, [struct.pack("<Q", 8), struct.pack("<Q", 9)])
        self.assertEqual(self.ask("SELECT head_system, starts FROM shop.rt__rt_started UNION ALL SELECT head_system, starts FROM door.rt__rt_started "
                                  "ORDER BY ALL")[1], [(1, 3), (2, 8), (2, 9)])

    def test_an_old_file_has_no_version(self):
        self.put(1, 1, [struct.pack("<Q", 1)], first=1)
        self.assertEqual(self.ask("SELECT head_version FROM shop.rt__rt_started")[1], [(None,)])
        self.put(1, 1, [struct.pack("<Q", 2)], first=2, version=12, day="2026-01-03")
        self.put(1, 1, [struct.pack("<Q", 3)], first=3, version=0, day="2026-01-03")
        self.assertEqual(self.ask("SELECT head_seq, head_version FROM shop.rt__rt_started ORDER BY ALL")[1], [(1, None), (2, 12), (3, None)])

    def test_the_demo_ask_comes_back(self):
        self.put(1, 4096, [struct.pack("<IIiH2x", 17, 3, -250, 5) + b"table"])
        columns, rows = self.ask("SELECT * EXCLUDE (%s) FROM kiosk.desk__desk_ask" % ", ".join(HEAD), ASK)
        self.assertEqual(columns, ["request", "counter", "amount", "label_bytes", "label_bytes_text"])
        self.assertEqual(rows, [(17, 3, -250, 5, "table")])
        columns, rows = self.ask("FROM kiosk.desk__desk_ask", ASK, HARMLESS)
        self.assertEqual(columns, HEAD + ["request", "counter"])
        self.assertEqual(rows, [(1, 4096, 1, 7, -5, False, 0, 0, None, 17, 3)])

    def test_a_new_field_is_content(self):
        self.put(1, 4096, [struct.pack("<IIiH2x", 17, 3, -250, 0)])
        grown = ASK.replace("field\tcounter\t", "field\tnewcomer\t")
        self.assertEqual(self.ask("FROM kiosk.desk__desk_ask", grown, HARMLESS)[0], HEAD + ["request"])
        self.assertEqual(self.ask("FROM kiosk.desk__desk_ask", ASK, "# nothing\n")[0], HEAD)
        elsewhere = ASK.replace("\tkiosk.desk\t", "\tkiosk.shelf\t")
        self.assertEqual(self.ask("FROM kiosk.shelf__desk_ask", elsewhere, HARMLESS)[0], HEAD)

    def test_records_need_a_harmless_count(self):
        code, count = "shop.till till.batch record code\n", "shop.till till.batch field count\n"
        self.put(1, BATCH, [struct.pack("<B7x", 1) + struct.pack("<qH6x", -1, 9)])
        self.assertEqual(self.ask("FROM shop.till__till_batch", MADE, code)[0], HEAD)
        self.assertEqual(self.ask("FROM shop.till__till_batch", MADE, count)[0], HEAD + ["count"])
        columns, rows = self.ask("FROM shop.till__till_batch", MADE, code + count)
        self.assertEqual((columns, rows[0][9:]), (HEAD + ["count", "tail_records"], (1, [{"code": 9}])))

    def test_the_program_keeps_content_away(self):
        def run(*arguments):
            done = subprocess.run([sys.executable, "-I", "-B", str(HERE.parent / "typed.py"), *map(str, arguments)], capture_output=True, text=True)
            return done.returncode, done.stdout
        names = HERE / "demo_ask.names"
        columns = {}
        for mode in ("--full", "--bare"):
            code, views = run(names, self.lake, mode)
            self.assertEqual(code, 0)
            connection = duckdb.connect()
            connection.execute(views)
            columns[mode] = [column[0] for column in connection.execute("FROM kiosk.desk__desk_ask").description]
            self.assertEqual('AS "amount"' in views, mode == "--full")
        self.assertEqual(columns, {"--full": HEAD + ["request", "counter", "amount", "label_bytes", "label_bytes_text"], "--bare": HEAD + ["request", "counter"]})
        self.assertEqual([run(names, self.lake), run(names, self.lake, "--all")], [(1, "")] * 2)
        self.assertEqual([run(names, self.lake / "missing", "--bare"), run(HERE.parent / "harmless.txt", self.lake, "--bare")], [(2, "")] * 2)

    def test_random_payloads_equal_struct(self):
        draw = random.Random(1207)
        for turn in range(20):
            layout, begin = [], 0
            for index in range(draw.randrange(1, 12)):
                scalar, count = draw.choice(sorted(CODES)), draw.choice((1, 1, 1, 2, 5))
                gap = -begin % typed.SIZE[scalar]
                if gap:
                    layout.append(("gap%d" % index, "u8", begin, gap, "reserved"))
                layout.append(("name%d" % index, scalar, begin + gap, count, "plain"))
                begin += gap + count * typed.SIZE[scalar]
            names = "lakenames\t1\tdrawn\nkind\t%d\t4096\tdrawn\tdrawn.one\tone.entry\tinternal\t%d\tnone\t0\t0\tnowhere\n" % (turn + 1, begin)
            names += "".join("field\t%s\t%s\t%d\t%d\t%s\n" % row for row in layout)
            payloads = [draw.randbytes(begin) for _ in range(5)]
            self.put(turn + 1, 4096, payloads)
            wanted = []
            for payload in payloads:
                row = []
                for _, scalar, place, count, role in layout:
                    values = struct.unpack_from("<%d%s" % (count, CODES[scalar]), payload, place)
                    if role == "plain":
                        row.append(values[0] if count == 1 else bytes(values) if scalar == "u8" else list(values))
                wanted.append(tuple(row))
            self.assertEqual(self.ask("SELECT * EXCLUDE (%s) FROM drawn.one__one_entry ORDER BY head_seq" % ", ".join(HEAD), names)[1], wanted)


class Texts(unittest.TestCase):
    def test_the_same_names_give_the_same_bytes(self):
        kinds = typed.read_names(MADE)
        self.assertEqual(len(kinds), 12)
        self.assertEqual(typed.sql_of(kinds, "/nowhere", None), typed.sql_of(typed.read_names(MADE), "/nowhere", None))

    def test_a_damaged_listing_is_refused(self):
        for old, new in (("lakenames\t1", "lakenames\t2"), ("\tu64\t", "\tu63\t"), ("\t4096\t", "\t04096\t"), ("\tcount\n", "\tcounts\n"),
                         ("\nfield\ttimes", "\n\nfield\ttimes")):
            with self.assertRaises(typed.Stop, msg=new):
                typed.read_names(MADE.replace(old, new, 1))
        for text in ("", MADE[:-1], "lakenames\t1\tmade\nfield\tone\tu8\t0\t1\tplain\n"):
            with self.assertRaises(typed.Stop):
                typed.read_names(text)

    def test_a_text_is_never_harmless(self):
        for line in ("shop.till till.note field first_bytes", "shop.till till.lists field word"):
            with self.assertRaises(typed.Stop):
                typed.sql_of(typed.read_names(MADE), "/nowhere", typed.read_harmless(line))
        with self.assertRaises(typed.Stop):
            typed.read_harmless("till.wide field huge")

    def test_two_columns_with_one_name_are_refused(self):
        with self.assertRaises(typed.Stop):
            typed.sql_of(typed.read_names(MADE.replace("field\twho.number", "field\tfirst_bytes_text")), "/nowhere", None)
        twice = MADE + MADE.split("\n", 1)[1]
        with self.assertRaises(typed.Stop):
            typed.sql_of(typed.read_names(twice), "/nowhere", None)

    def test_every_line_of_the_list_is_there_once(self):
        lines = [line for line in HARMLESS.splitlines() if not line.startswith("#")]
        self.assertEqual(len(lines), len(set(lines)))
        self.assertEqual(len(typed.read_harmless(HARMLESS)), len(lines))

    def test_no_field_about_a_person_is_harmless(self):
        def about_people(text):
            return [row for row in typed.read_harmless(text) if row[1].startswith("caller.") and row[3] in PERSON]
        self.assertEqual(about_people(HARMLESS), [])
        for name in PERSON:
            self.assertEqual(len(about_people(HARMLESS + "tally.counts caller.known_sealed field %s\n" % name)), 1, name)


if __name__ == "__main__":
    unittest.main()
