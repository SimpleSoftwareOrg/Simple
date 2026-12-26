"""Tests of tools/lake/cases/case_trail.py: each record of a case is found once, by value, and bad input prints nothing."""

import contextlib
import importlib.util
import io
import pathlib
import re
import struct
import unittest

# reads: systems/house/cases/catalog/cases_catalog.h

HERE = pathlib.Path(__file__).resolve()
ROOT = HERE.parents[4]
SPEC = importlib.util.spec_from_file_location("case_trail", HERE.parents[1] / "case_trail.py")
case_trail = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(case_trail)

CASE, OTHER, PERSON, NUMBER = 41, 77, 3, 2000001
MARKS = "lakemarks 1\ncommit 64 1 1\nsystem 6 1\n"


def row(seq, index, payload, system=6, received=0):
    fields = [system, 8192 + index, seq, 0, 1000000 * seq, received, 0, 0, payload.hex(), 0]
    return "\t".join(str(field) for field in fields) + "\n"


def case_set(case_id, number, title=b"", description=b""):
    layout = case_trail.LAYOUTS[0][1]
    fixed = struct.pack(layout, case_id, number, PERSON, 0, 20000, 1, 1, 0, bytes(16), len(title), len(description))
    return fixed + title + description


def viewed(case_id, action=3, outcome=1):
    return struct.pack(case_trail.LAYOUTS[9][1], 9, PERSON, case_id, 0, 1, action, outcome, 1)


def run(text, *arguments):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = case_trail.main(list(arguments), io.StringIO(text))
    return code, out.getvalue()


def file_row(seq, index, owner=CASE, owner_kind=1):
    """A record about the file 70 of a case (kind 1) or of an article (kind 2)."""
    values = {
        17: (5, 70, owner, PERSON, owner_kind, 3, 1, 2, bytes(32)),
        18: (9, PERSON, 70, owner, owner_kind, 4, 3),
        19: (9, 5, 70, owner, PERSON, owner_kind, 3, 1, 2),
    }[index]
    return row(seq, index, struct.pack(case_trail.LAYOUTS[index][1], *values) + (bytes(64) if index == 17 else b""))


def rights(seq, case_id):
    return row(seq, 20, struct.pack(case_trail.LAYOUTS[20][1], case_id, PERSON))


LOG = (
    row(1, 0, case_set(CASE, NUMBER, b"Fight\nat the door", b"two guests"))
    + row(2, 0, case_set(OTHER, NUMBER + 1))
    + row(3, 1, struct.pack(case_trail.LAYOUTS[1][1], OTHER, CASE, PERSON, 1))
    + row(4, 9, viewed(CASE, outcome=2))
    + row(5, 9, viewed(OTHER))
    + row(6, 10, struct.pack(case_trail.LAYOUTS[10][1], CASE, PERSON, 2, 0))
    + row(7, 10, struct.pack(case_trail.LAYOUTS[10][1], CASE, PERSON, 1, 4) + b"done")
)


FILES = """\
1970-01-01 00:00:08.000000Z seq=8 upload_opened conn=9 bytes=5 upload=70 owner=41 person=3 owner_kind=1 scope=3 kind=1 parts=2
1970-01-01 00:00:09.000000Z seq=9 media_set bytes=5 media=70 owner=41 editor=3 owner_kind=1 scope=3 type=1 parts=2 hash=0000000000000000000000000000000000000000000000000000000000000000
1970-01-01 00:00:10.000000Z seq=10 media_seen conn=9 person=3 media=70 owner=41 owner_kind=1 act=4 why=3
1970-01-01 00:00:11.000000Z seq=11 rights_changed case_id=41 person=3
8 records of case 41
"""


class CaseTrailTest(unittest.TestCase):
    def test_every_record_of_the_case_is_listed_once_in_order(self):
        code, out = run(LOG + MARKS, str(CASE))
        self.assertEqual(code, 0)
        self.assertEqual(re.findall(r"seq=([0-9]+)", out), ["1", "3", "4", "7"])
        self.assertIn("1970-01-01 00:00:04.000000Z seq=4 viewed conn=9 person=3 case_id=41", out)
        self.assertIn("(get, refused)", out)
        self.assertTrue(out.endswith("4 records of case 41\n"))

    def test_a_case_is_found_by_its_number(self):
        self.assertEqual(run(LOG + MARKS, "--number", str(NUMBER)), run(LOG + MARKS, str(CASE)))
        self.assertEqual(run(LOG + MARKS, "--number", "2000009"), (2, ""))

    def test_texts_print_only_when_asked_and_on_one_line(self):
        self.assertNotIn("Fight", run(LOG + MARKS, str(CASE))[1])
        self.assertIn("title='Fight\\nat the door' description='two guests'", run(LOG + MARKS, str(CASE), "--texts")[1])

    def test_a_received_copy_and_another_system_are_not_listed(self):
        log = LOG + row(8, 9, viewed(CASE), received=1) + row(8, 9, viewed(CASE), system=5)
        self.assertTrue(run(log + MARKS, str(CASE))[1].endswith("4 records of case 41\n"))

    def test_the_files_of_the_case_and_its_rights_are_listed(self):
        code, out = run(LOG + file_row(8, 19) + file_row(9, 17) + file_row(10, 18) + rights(11, CASE) + MARKS, str(CASE))
        self.assertEqual(code, 0)
        self.assertEqual(out.splitlines()[4:], FILES.splitlines())

    def test_files_of_another_case_or_article_and_rights_of_all_are_not_listed(self):
        others = "".join(file_row(8 + place, index, OTHER) + file_row(11 + place, index, CASE, 2) for place, index in enumerate((17, 18, 19)))
        self.assertEqual(run(LOG + others + rights(14, 0) + rights(15, OTHER) + MARKS, str(CASE)), run(LOG + MARKS, str(CASE)))

    def test_incomplete_or_damaged_input_prints_nothing(self):
        self.assertEqual(run(LOG, str(CASE)), (2, ""))
        self.assertEqual(run(LOG[LOG.index("\n") + 1 :] + MARKS, str(CASE)), (2, ""))
        self.assertEqual(run(row(1, 9, viewed(CASE)[:-1]) + MARKS, str(CASE)), (2, ""))
        self.assertEqual(run(row(1, 0, case_set(CASE, NUMBER, b"long")[:-1]) + MARKS, str(CASE)), (2, ""))
        self.assertEqual(run("6\t8201\n" + MARKS, str(CASE)), (2, ""))

    def test_a_line_of_another_length_is_refused(self):
        short = LOG.replace("\t0\n", "\n", 1)
        long = LOG.replace("\t0\n", "\t0\t0\n", 1)
        bad_version = LOG.replace("\t0\n", "\tx\n", 1)
        for text in (short, long, bad_version):
            self.assertEqual(run(text + MARKS, str(CASE)), (2, ""))

    def test_a_wrong_command_line_is_refused(self):
        for arguments in ([], ["0"], ["x"], ["1", "2"]):
            self.assertEqual(run(LOG + MARKS, *arguments), (1, ""))

    def test_the_layouts_have_the_sizes_the_catalog_asserts(self):
        header = (ROOT / "systems/house/cases/catalog/cases_catalog.h").read_text(encoding="utf-8")
        sizes = dict(re.findall(r"_Static_assert\(sizeof\(cases_([a-z_]+)\) == ([0-9]+)", header))
        for name, layout, _, _ in case_trail.LAYOUTS.values():
            self.assertEqual(struct.calcsize(layout), int(sizes[name]), name)
        self.assertEqual(set(sizes) - {layout[0] for layout in case_trail.LAYOUTS.values()}, {"person_set"})


if __name__ == "__main__":
    unittest.main()
