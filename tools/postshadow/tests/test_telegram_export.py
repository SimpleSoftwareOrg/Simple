#!/usr/bin/env python3
# reads: tools/postshadow/telegram_export.py tools/postshadow/weekly_line.py
import contextlib
import io
import json
import pathlib
import sys
import tempfile
import unittest
from zoneinfo import ZoneInfo

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import telegram_export  # noqa: E402

BERLIN = ZoneInfo("Europe/Berlin")
EVENT = "0123456789abcdef0123456789abcdef"
FRIDAY = 1800007200  # 2027-01-15 10:00 UTC, 11:00 in Berlin
NOT_INCLUDED = "(File not included. Change data exporting settings to download.)"


def message(number, seconds, text, **more):
    """A message as Telegram Desktop writes it; "date" is the clock of the computer that exported, wrong on purpose."""
    return {"id": number, "type": "message", "date": "1999-01-01T00:00:00", "date_unixtime": str(seconds),
            "from": "Amber Hall", "from_id": "channel1", "text": text, "text_entities": [], **more}


def channel_with(*messages, kind="public_channel"):
    return {"name": "Amber Hall", "type": kind, "id": 1, "messages": list(messages)}


def days(export, first="2027-01-11", last="2027-01-17"):
    return telegram_export.span_of(export, BERLIN, first, last)


def lines(export, table):
    return telegram_export.lines_of(days(export), "telegram", telegram_export.read_table(table))


class TelegramExport(unittest.TestCase):
    def refused(self, words, export, table):
        with self.assertRaisesRegex(ValueError, words):
            lines(export, table)

    def test_a_text_in_pieces_is_one_text_with_its_line_breaks(self):
        text = ["Amber Beats\n\n", {"type": "bold", "text": "Friday"}, " 22:00\n\ttickets\\door: ",
                {"type": "link", "text": "https://amber.example/a"}, "\n", {"type": "mention", "text": "@amber"}]
        made, notes = lines(channel_with(message(7, FRIDAY, text)), f"7\ten\t{EVENT}\t\n")
        self.assertEqual(made, [f"telegram\t{EVENT}\t2027-01-15T10:00:00Z\ten\tAmber Beats\\n\\nFriday 22:00\\n\\ttickets\\\\door: "
                                "https://amber.example/a\\n@amber\t\n"])
        self.assertEqual(notes, ["message 7: marked as bold: only the words are compared"])

    def test_an_address_behind_words_is_refused_unless_the_words_show_it(self):
        shown = {"type": "text_link", "text": "https://amber.example/a", "href": "https://amber.example/a"}
        hidden = {"type": "text_link", "text": "tickets", "href": "https://amber.example/b"}
        self.assertEqual(len(lines(channel_with(message(7, FRIDAY, [shown])), "7\ten\t-\t\n")[0]), 1)
        self.refused("behind words.*example/b", channel_with(message(7, FRIDAY, ["Get ", hidden])), "7\ten\t-\t\n")
        person = {"type": "mention_name", "text": "Ann", "user_id": 5}
        self.refused("behind words", channel_with(message(7, FRIDAY, [person])), "7\ten\t-\t\n")

    def test_the_days_are_those_of_the_venue(self):
        before, first = message(1, 1799621999, "before"), message(2, 1799622000, "first")
        last, after = message(3, 1800226799, "last"), message(4, 1800226800, "after")
        self.assertEqual([one.number for one in days(channel_with(before, first, last, after))], [2, 3])

    def test_an_album_is_one_message_with_its_pictures(self):
        album = [message(7, FRIDAY, "Two pictures", photo=NOT_INCLUDED, width=10, height=10),
                 message(8, FRIDAY, "", photo=NOT_INCLUDED), message(9, FRIDAY + 60, "", photo=NOT_INCLUDED)]
        made, _ = lines(channel_with(*album), "7\ten\t-\tposter,square\n9\ten\t-\tposter\n")
        self.assertEqual([one.split("\t")[5] for one in made], ["poster,square\n", "poster\n"])
        self.refused("2 pictures", channel_with(*album[:2]), "7\ten\t-\tposter\n")
        self.refused("2 pictures", channel_with(*album[:2]), "7\ten\t-\t?,?\n")
        self.refused("0 pictures", channel_with(message(7, FRIDAY, "x")), "7\ten\t-\tposter\n")

    def test_every_message_has_a_row_and_every_row_a_message(self):
        two = channel_with(message(7, FRIDAY, "a"), {"id": 8, "type": "service", "action": "pin_message"}, message(9, FRIDAY + 60, "b"))
        self.refused("same messages: 9", two, "7\ten\t-\t\n")
        self.refused("same messages: 10", two, "7\ten\t-\t\n9\ten\t-\t\n10\ten\t-\t\n")
        self.refused("line 2", two, "7\ten\t-\t\n7\ten\t-\t\n")
        made, notes = lines(two, "7\ten\t-\t\n9\tskip\t-\t\n")
        self.assertEqual((len(made), notes), (1, ["message 9: left out, as the table says"]))

    def test_what_cannot_be_compared_is_refused_and_all_of_it_named(self):
        both = channel_with(message(7, FRIDAY, "", file=NOT_INCLUDED, media_type="video_file"), message(8, FRIDAY + 60, "x", poll={}))
        self.refused("(?s)message 7: holds file, media_type.*message 8: holds poll", both, "7\ten\t-\t\n8\ten\t-\t\n")
        self.refused("event is 32", channel_with(message(7, FRIDAY, "x")), "7\ten\tabc\t\n")
        self.refused("two small letters", channel_with(message(7, FRIDAY, "x")), "7\tEN\t-\t\n")
        self.refused("form this program", channel_with(message(7, FRIDAY, [["x"]])), "7\ten\t-\t\n")

    def test_other_exports_are_refused(self):
        old = message(7, FRIDAY, "x")
        del old["date_unixtime"]
        for words, export in (("newer Telegram", channel_with(old)), ("not of a channel", channel_with(kind="personal_chat")),
                              ("one channel", {"chats": {"list": []}}), ("one channel", []), ("no message", channel_with())):
            with self.subTest(words=words), self.assertRaisesRegex(ValueError, words):
                days(export)

    def test_what_changed_later_is_said(self):
        later = message(7, FRIDAY, "x", edited="1999-01-01T00:00:00", edited_unixtime=str(FRIDAY + 9), forwarded_from="Amber Two")
        self.assertEqual(len(lines(channel_with(later), "7\ten\t-\t\n")[1]), 2)

    def test_the_table_completed_by_a_person_gives_the_lines(self):
        export = channel_with(message(7, FRIDAY, "Amber\nBeats", photo=NOT_INCLUDED))
        with tempfile.TemporaryDirectory() as folder:
            history, table = pathlib.Path(folder, "result.json"), pathlib.Path(folder, "table.tsv")
            history.write_text(json.dumps(export), encoding="utf-8")
            table.write_text(self.printed("table", "en", history), encoding="utf-8")
            self.assertEqual(table.read_text(encoding="utf-8"), "7\ten\t-\t?\tFri 2027-01-15 11:00\tAmber Beats\n")
            with self.assertRaises(SystemExit):
                self.printed("lines", "telegram", history, table)
            table.write_text(table.read_text(encoding="utf-8").replace("?", "poster-week"), encoding="utf-8")
            self.assertEqual(self.printed("lines", "telegram", history, table),
                             "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber\\nBeats\tposter-week\n")

    def printed(self, what, name, *files):
        out, said = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(said):
            telegram_export.main([what, "Europe/Berlin", "2027-01-11", "2027-01-17", name, *map(str, files)])
        self.assertIn("Europe/Berlin", said.getvalue())
        return out.getvalue()


if __name__ == "__main__":
    unittest.main()
