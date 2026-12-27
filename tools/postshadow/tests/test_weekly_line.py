#!/usr/bin/env python3
# reads: tools/postshadow/weekly_line.py tools/postshadow/tests/postshadow_weekly_test.c
import pathlib
import sys
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from weekly_line import export_line  # noqa: E402

BERLIN = ("Europe/Berlin", "2027-01-15T11:00")
TEXT = "Amber Beats\n\tround\\up \u2764\r\n"


class WeeklyLine(unittest.TestCase):
    def test_line_is_the_one_the_tool_reads_in_its_own_test(self):
        line = export_line("telegram", BERLIN, "en", TEXT, ["poster-week"])
        self.assertEqual(line, "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber Beats\\n\\tround\\\\up \u2764\\r\\n\tposter-week\n")
        literal = line.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")
        self.assertIn(literal, (HERE / "postshadow_weekly_test.c").read_text(encoding="utf-8"))

    def test_summer_time(self):
        self.assertIn("\t2027-07-15T09:00:00Z\t", export_line("viber", ("Europe/Berlin", "2027-07-15T11:00"), "de", "x"))

    def test_refusals(self):
        for channel, moment, lang, text, images in (
                ("fax", BERLIN, "en", "x", ()), ("channel_17", BERLIN, "en", "x", ()), ("telegram", BERLIN, "EN", "x", ()),
                ("telegram", BERLIN, "en", "x\x01", ()), ("telegram", BERLIN, "en", "\u20ac" * 2731, ()),
                ("telegram", BERLIN, "en", "x", ["Bad"]), ("telegram", BERLIN, "en", "x", ["a"] * 5),
                ("telegram", ("Nowhere/Town", BERLIN[1]), "en", "x", ()), ("telegram", (BERLIN[0], "15.01.2027"), "en", "x", ()),
                ("telegram", (BERLIN[0], "2027-03-28T02:30"), "en", "x", ()),
                ("telegram", (BERLIN[0], "2027-10-31T02:30"), "en", "x", ())):
            with self.subTest(channel=channel, moment=moment, lang=lang), self.assertRaises(ValueError):
                export_line(channel, moment, lang, text, images)


if __name__ == "__main__":
    unittest.main()
