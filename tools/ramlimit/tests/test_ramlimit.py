"""Tests of tools/ramlimit/ramlimit.py: fixed memory comes from writable parts in memory, with strict bounds and exit codes."""

import pathlib
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve()
TOOL_DIR = HERE.parents[1]
PROGRAM = str(TOOL_DIR / "ramlimit.py")
sys.path.insert(0, str(TOOL_DIR))
import ramlimit

CODE, DATA, FIXED = 5, 6, 0x500000
PARTS = [(CODE, 256, 256, 0x1000), (DATA, 32, 32, 0x3000), (DATA, 64, 64 + 1048576, FIXED)]
SYMBOLS = [
    ("main", 2, 0x1000, 100),
    ("fixed_text", 1, 0x1040, 128),
    ("counter", 1, FIXED, 8),
    ("alias", 1, FIXED, 8),
    ("table", 1, FIXED + 8, 48),
    ("buffer", 1, FIXED + 64, 1048576),
]


def elf_file(parts, symbols=None):
    """parts: (flags, bytes in the file, bytes in memory, address); symbols: (name, kind, address, size), None for no table."""
    body, heads, place = b"", [], 64 + 56 * len(parts)
    for flags, in_file, in_memory, address in parts:
        heads.append(struct.pack("<IIQQQQQQ", 1, flags, place + len(body), address, address, in_file, in_memory, 4096))
        body += bytes(in_file)
    sections = b""
    if symbols is not None:
        names, table = b"\0", bytes(24)
        for name, kind, address, size in symbols:
            table += struct.pack("<IBBHQQ", len(names), kind, 0, 1, address, size)
            names += name.encode() + b"\0"
        table_at, names_at = place + len(body), place + len(body) + len(table)
        body += table + names
        sections = bytes(64)
        sections += struct.pack("<IIQQQQIIQQ", 0, 2, 0, 0, table_at, len(table), 2, 0, 8, 24)
        sections += struct.pack("<IIQQQQIIQQ", 0, 3, 0, 0, names_at, len(names), 0, 0, 1, 0)
    sections_at = place + len(body) if sections else 0
    head = struct.pack(
        "<16sHHIQQQIHHHHHH",
        b"\x7fELF\x02\x01\x01",
        3,
        62,
        1,
        0,
        64,
        sections_at,
        0,
        64,
        56,
        len(parts),
        64,
        len(sections) // 64,
        0,
    )
    return head + b"".join(heads) + body + sections


class RamlimitTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.folder.name)

    def tearDown(self):
        self.folder.cleanup()

    def write(self, name, content):
        path = self.root / name
        path.write_bytes(content)
        return str(path)

    def call(self, *words):
        result = subprocess.run([sys.executable, "-I", "-B", PROGRAM, *words], capture_output=True, text=True)
        return result.returncode, result.stdout.splitlines(), result.stderr.splitlines()

    def test_one_byte_over_is_red(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        limits_red = self.write("red.tsv", b"alpha\t1052767\t4096\n")
        code, out, err = self.call(alpha, "--limits", limits_red)
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(
            out,
            [
                "alpha: red, 1048672 fixed and 4096 in reserve are 1052768 bytes, 1 over the limit of 1052767",
                "  1048576 buffer",
                "  48 table",
                "  8 alias",
            ],
        )
        limits_green = self.write("green.tsv", b"alpha\t1052768\t4096\n")
        code, out, err = self.call(alpha, "--limits", limits_green)
        self.assertEqual(code, 0)
        self.assertEqual(err, [])
        self.assertEqual(
            out,
            ["alpha: green, 1048672 fixed and 4096 in reserve are 1052768 bytes, 0 below the limit of 1052768"],
        )

    def test_only_writable_memory_counts(self):
        alpha = self.write("alpha", elf_file([PARTS[0]]))
        limits = self.write("limits.tsv", b"alpha\t1\t1\n")
        code, out, err = self.call(alpha, "--limits", limits)
        self.assertEqual(code, 0)
        self.assertEqual(err, [])
        self.assertEqual(out, ["alpha: green, 0 fixed and 1 in reserve are 1 bytes, 0 below the limit of 1"])

    def test_no_line_is_red(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        limits = self.write("limits.tsv", b"beta\t1\t0\n")
        code, out, err = self.call(alpha, "--limits", limits)
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(out, ["alpha: red, no limit is named; 1048672 bytes are fixed"])

    def test_the_largest_variable_is_named(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        limits = self.write("limits.tsv", b"alpha\t1\t0\n")
        code, out, err = self.call(alpha, "--limits", limits)
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(
            out,
            [
                "alpha: red, 1048672 fixed and 0 in reserve are 1048672 bytes, 1048671 over the limit of 1",
                "  1048576 buffer",
                "  48 table",
                "  8 alias",
            ],
        )

    def test_at_most_ten_variables_are_named(self):
        many = [(f"v{number:02d}", 1, FIXED + 64 + number * 1000, 100 + number) for number in range(12)]
        alpha = self.write("alpha", elf_file(PARTS, many))
        limits = self.write("limits.tsv", b"alpha\t1\t0\n")
        code, out, err = self.call(alpha, "--limits", limits)
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        expected = [f"  {100 + number} v{number:02d}" for number in range(11, 1, -1)]
        self.assertEqual(
            out,
            ["alpha: red, 1048672 fixed and 0 in reserve are 1048672 bytes, 1048671 over the limit of 1", *expected],
        )

    def test_without_a_symbol_table_it_still_judges(self):
        alpha = self.write("alpha", elf_file(PARTS))
        limits = self.write("limits.tsv", b"alpha\t1\t0\n")
        code, out, err = self.call(alpha, "--limits", limits)
        self.assertEqual(code, 1)
        self.assertEqual(err, [])
        self.assertEqual(
            out,
            [
                "alpha: red, 1048672 fixed and 0 in reserve are 1048672 bytes, 1048671 over the limit of 1",
                "  it has no symbol table, so no variable can be named",
            ],
        )

    def test_a_cut_file_is_an_error(self):
        data = elf_file(PARTS, SYMBOLS)
        self.assertEqual(len(data), 988)
        for length in range(len(data)):
            alpha = self.write("alpha", data[:length])
            with self.assertRaises(ramlimit.InputError):
                ramlimit.read_program(alpha)
        alpha = self.write("alpha", data[:500])
        limits = self.write("limits.tsv", b"alpha\t9999999\t0\n")
        code, out, err = self.call(alpha, "--limits", limits)
        self.assertEqual(code, 2)
        self.assertEqual(out, [])
        self.assertEqual(err, [f"ramlimit: {alpha}: it is cut off: 520 bytes are needed, it has 500"])

    def test_what_is_no_program_is_an_error(self):
        data = elf_file(PARTS, SYMBOLS)
        limits = self.write("limits.tsv", b"alpha\t9999999\t0\n")
        cases = [
            (b"\x7fELF\x01" + data[5:], "it is no program of 64 bits"),
            (data[:16] + b"\x01\x00" + data[18:], "it is no program of 64 bits"),
            (b"no", "it is cut off: 64 bytes are needed, it has 2"),
            (elf_file([(DATA, 64, 32, FIXED)]), "a part is smaller in memory than in the file"),
        ]
        for content, reason in cases:
            alpha = self.write("alpha", content)
            code, out, err = self.call(alpha, "--limits", limits)
            self.assertEqual(code, 2)
            self.assertEqual(out, [])
            self.assertEqual(err, [f"ramlimit: {alpha}: {reason}"])

    def test_a_program_that_is_not_there(self):
        missing = str(self.root / "missing")
        limits = self.write("limits.tsv", b"missing\t9999999\t0\n")
        code, out, err = self.call(missing, "--limits", limits)
        self.assertEqual(code, 2)
        self.assertEqual(out, [])
        self.assertEqual(err, [f"ramlimit: {missing}: cannot be read (FileNotFoundError)"])

    def test_the_worst_answer_wins(self):
        broken = self.write("broken", b"no")
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        limits = self.write("limits.tsv", b"broken\t9999999\t0\nalpha\t9999999\t0\n")
        code, out, err = self.call(broken, alpha, "--limits", limits)
        self.assertEqual(code, 2)
        self.assertEqual(
            out,
            ["alpha: green, 1048672 fixed and 0 in reserve are 1048672 bytes, 8951327 below the limit of 9999999"],
        )
        self.assertEqual(err, [f"ramlimit: {broken}: it is cut off: 64 bytes are needed, it has 2"])

    def test_wrong_lines_of_limits(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        bad_message = "a name, the limit and the reserve in bytes are needed, with tabs between them"
        cases = [
            (b"alpha 1 2\n", 1, bad_message),
            (b"alpha\t0\t1\n", 1, bad_message),
            (b"alpha\t-1\t1\n", 1, bad_message),
            (b"alpha\t1\n", 1, bad_message),
            (b"alpha\t5\t1\nalpha\t5\t1\n", 2, "'alpha' has a line already"),
            (b"alpha\t1000000000000000\t1\n", 1, bad_message),
            (b"alpha\t9999999\t0\x0b#hi\n", 1, bad_message),
            (b"alpha\t9999999\t0\x1cbeta\t1\t0\n", 1, bad_message),
            (b"alpha\t9999999\t0\rbeta\t1\t0\n", 1, bad_message),
            (b"alpha\t9999999\t0\r\r\n", 1, bad_message),
            ("alpha\t9999999\t0\u0085beta\t1\t0\n".encode("utf-8"), 1, bad_message),
        ]
        for content, line_number, reason in cases:
            limits = self.write("limits.tsv", content)
            code, out, err = self.call(alpha, "--limits", limits)
            self.assertEqual(code, 2)
            self.assertEqual(out, [])
            self.assertEqual(err, [f"ramlimit: {limits}:{line_number}: {reason}"])
        bad_utf8 = [
            b"alpha\t9999999\t0\n\xff\xfe\t10\t0\n",
            b"alph\xff\t9999999\t0\n",
        ]
        for content in bad_utf8:
            limits = self.write("limits.tsv", content)
            code, out, err = self.call(alpha, "--limits", limits)
            self.assertEqual(code, 2)
            self.assertEqual(out, [])
            self.assertEqual(err, [f"ramlimit: {limits}: cannot be read as UTF-8"])

    def test_comments_and_empty_lines_count_for_nothing(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        for content in (b"# made up\n\nalpha\t1052768\t4096\n", b"# made up\r\n\r\nalpha\t1052768\t4096\r\n"):
            limits = self.write("limits.tsv", content)
            code, out, err = self.call(alpha, "--limits", limits)
            self.assertEqual(code, 0)
            self.assertEqual(err, [])
            self.assertEqual(
                out,
                ["alpha: green, 1048672 fixed and 4096 in reserve are 1052768 bytes, 0 below the limit of 1052768"],
            )

    def test_what_grew_is_named(self):
        old_parts = [PARTS[0], PARTS[1], (DATA, 64, 64 + 528384, FIXED)]
        old_symbols = [("counter", 1, FIXED, 16), ("buffer", 1, FIXED + 64, 524288), ("gone", 1, FIXED + 64 + 528384 - 4096, 4096)]
        now_parts = [PARTS[0], PARTS[1], (DATA, 64, 64 + 1052672, FIXED)]
        now_symbols = [("counter", 1, FIXED, 8), ("buffer", 1, FIXED + 64, 1048576), ("cache", 1, FIXED + 64 + 1048576, 4096)]
        older = self.write("old", elf_file(old_parts, old_symbols))
        newer = self.write("now", elf_file(now_parts, now_symbols))
        limits = self.write("limits.tsv", b"now\t2000000\t0\n")
        code, out, err = self.call(newer, "--limits", limits, "--before", older)
        self.assertEqual(code, 0)
        self.assertEqual(err, [])
        self.assertEqual(
            out,
            [
                "now: green, 1052768 fixed and 0 in reserve are 1052768 bytes, 947232 below the limit of 2000000",
                "now: +524288 bytes fixed since the older program, 528480 then and 1052768 now",
                "  +524288 buffer, 524288 then",
                "  +4096 cache, 0 then",
            ],
        )

    def test_an_older_program_that_cannot_be_read(self):
        data = elf_file(PARTS, SYMBOLS)
        alpha = self.write("alpha", data)
        older = self.write("older", data[:500])
        limits = self.write("limits.tsv", b"alpha\t9999999\t0\n")
        code, out, err = self.call(alpha, "--limits", limits, "--before", older)
        self.assertEqual(code, 2)
        self.assertEqual(out, [])
        self.assertEqual(err, [f"ramlimit: {older}: it is cut off: 520 bytes are needed, it has 500"])

    def test_an_empty_path_of_the_older_program_is_an_error(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        limits = self.write("limits.tsv", b"alpha\t9999999\t0\n")
        code, out, err = self.call(alpha, "--limits", limits, "--before", "")
        self.assertEqual(code, 2)
        self.assertEqual(out, [])
        self.assertEqual(err, ["ramlimit: : cannot be read (IsADirectoryError)"])

    def test_wrong_calls(self):
        alpha = self.write("alpha", elf_file(PARTS, SYMBOLS))
        limits = self.write("limits.tsv", b"alpha\t9999999\t0\n")
        calls = [
            (alpha,),
            ("--limits", limits),
            (alpha, alpha, "--limits", limits, "--before", alpha),
            (alpha, "--limits"),
            (alpha, "--limits", limits, "--other"),
        ]
        for words in calls:
            code, out, err = self.call(*words)
            self.assertEqual(code, 2)
            self.assertEqual(out, [])
            self.assertEqual(err, [f"ramlimit: {ramlimit.USAGE}"])


if __name__ == "__main__":
    unittest.main()
