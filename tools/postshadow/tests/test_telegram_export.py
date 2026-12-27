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
SUNDAY_BEFORE, MONDAY_AFTER = 1799621999, 1800226800
ROW = "7\ten\t-\t\tok"
GAP = f"these numbers are missing, a message may have been deleted: {telegram_export.ONLY_IF}"
OPEN_ENDS = ("begin\tskip\t-\t\tok", "end\tskip\t-\t\tok")
NOT_INCLUDED = "(File not included. Change data exporting settings to download.)"


def message(number, seconds, text, **more):
    """A message as Telegram Desktop writes it; "date" is the clock of the computer that exported, wrong on purpose."""
    return {"id": number, "type": "message", "date": "1999-01-01T00:00:00", "date_unixtime": str(seconds),
            "from": "Amber Hall", "from_id": "channel1", "text": text, "text_entities": [], **more}


def channel_with(*messages, **more):
    return {"name": "Amber Hall", "type": "public_channel", "id": 1234567890, "messages": list(messages), **more}


def framed(*messages):
    """The messages with one before and one after the days, so that nothing is asked about the file itself."""
    first, last = messages[0]["id"] - 1, messages[-1]["id"] + 1
    return channel_with(message(first, SUNDAY_BEFORE, "before"), *messages, message(last, MONDAY_AFTER, "after"))


def week(export, monday="2027-01-11"):
    return telegram_export.week_of(export, BERLIN, monday)


def lines(export, *rows):
    """The lines, with the rows given and an ok for the two ends of the file."""
    table = "".join(row + "\n" for row in (*rows, *OPEN_ENDS))
    return telegram_export.lines_of(week(export), "telegram", telegram_export.read_table(table))


def asked(export):
    return {key: question for key, question in week(export).questions().items() if question}


class TelegramExport(unittest.TestCase):
    def refused(self, words, export, *rows):
        with self.assertRaisesRegex(ValueError, words):
            lines(export, *rows)

    def test_a_text_in_pieces_is_one_text_with_its_line_breaks(self):
        text = ["Amber Beats\n\n", {"type": "bold", "text": "Friday"}, " 22:00\n\ttickets\\door: ",
                {"type": "link", "text": "https://amber.example/a"}, "\n", {"type": "mention", "text": "@amber"}]
        made, notes = lines(framed(message(7, FRIDAY, text)), f"7\ten\t{EVENT}\t\tok")
        self.assertEqual(made, [f"telegram\t{EVENT}\t2027-01-15T10:00:00Z\ten\tAmber Beats\\n\\nFriday 22:00\\n\\ttickets\\\\door: "
                                "https://amber.example/a\\n@amber\t\n"])
        self.assertEqual(notes, ["message 7: marked as bold: only the words are compared"])

    def test_an_address_behind_words_is_refused_unless_the_whole_address_is_shown(self):
        def linked(words, address, *more):
            return framed(message(7, FRIDAY, [{"type": "text_link", "text": words, "href": address}, *more]))
        self.assertEqual(len(lines(linked("https://amber.example/a", "https://amber.example/a"), ROW)[0]), 1)
        self.assertEqual(len(lines(linked("tickets", "https://amber.example/a", " (https://amber.example/a)."), ROW)[0]), 1)
        self.refused("behind words.*example/b", linked("tickets", "https://amber.example/b"), ROW)
        self.refused("behind words.*example/t$", linked("tickets", "https://amber.example/t", " https://amber.example/tables"), ROW)
        nowhere = framed(message(7, FRIDAY, [{"type": "text_link", "text": "tickets"}]))
        self.refused("does not name", nowhere, ROW)

    def test_a_person_behind_a_name_is_always_refused(self):
        person = {"type": "mention_name", "text": "Ann", "user_id": 5}
        self.refused("a person .Ann", framed(message(7, FRIDAY, [person, " 22:05, table 5"])), ROW)

    def test_the_days_are_those_of_the_venue(self):
        first, last = message(2, 1799622000, "first"), message(3, 1800226799, "last")
        self.assertEqual([one.key for one in week(framed(first, last)).messages], ["2", "3"])

    def test_only_a_whole_week_is_taken(self):
        for day in ("2027-01-12", "2027-01-17"):
            with self.subTest(day=day), self.assertRaisesRegex(ValueError, "no Monday"):
                week(framed(message(7, FRIDAY, "x")), day)

    def test_an_album_is_one_message_with_its_pictures(self):
        album = [message(7, FRIDAY, "Two pictures", photo=NOT_INCLUDED, width=10, height=10),
                 message(8, FRIDAY, "", photo=NOT_INCLUDED), message(9, FRIDAY + 60, "", photo=NOT_INCLUDED)]
        made, _ = lines(framed(*album), "7\ten\t-\tposter,square\tok", "9\ten\t-\tposter\tok")
        self.assertEqual([one.split("\t")[5] for one in made], ["poster,square\n", "poster\n"])
        self.assertEqual(asked(framed(*album)), {})
        self.refused("2 pictures", framed(*album[:2]), "7\ten\t-\tposter\tok")
        self.refused("2 pictures", framed(*album[:2]), "7\ten\t-\t?,?\tok")
        self.refused("0 pictures", framed(message(7, FRIDAY, "x")), "7\ten\t-\tposter\tok")

    def test_what_is_marked_at_a_later_picture_of_an_album_counts(self):
        first = message(7, FRIDAY, "x", photo=NOT_INCLUDED)
        covered = framed(first, message(8, FRIDAY, "", photo=NOT_INCLUDED, media_spoiler=True))
        self.refused("holds media_spoiler", covered, "7\ten\t-\ta,b\tok")
        changed = framed(first, message(8, FRIDAY, "", photo=NOT_INCLUDED, edited="x", forwarded_from="Amber Two", reply_to_message_id=3))
        self.assertEqual(asked(changed), {"7": "edited later, these are the words of today; forwarded from elsewhere; sent as a reply"})

    def test_every_message_has_a_row_and_every_row_a_message(self):
        two = framed(message(7, FRIDAY, "a"), {"id": 8, "type": "service", "date_unixtime": str(FRIDAY), "action": "pin_message"},
                     message(9, FRIDAY + 60, "b"))
        self.refused("same messages: 9", two, ROW)
        self.refused("same messages: 10", two, ROW, "9\ten\t-\t\tok", "10\ten\t-\t\tok")
        self.refused("line 2", two, ROW, ROW)
        made, notes = lines(two, ROW, "9\tskip\t-\t\tok")
        self.assertEqual((len(made), notes), (1, ["message 9: left out, as the table says"]))
        self.refused("nothing would be compared", framed(message(7, FRIDAY, "a")), "7\tskip\t-\t\tok")

    def test_what_cannot_be_compared_is_refused_and_all_of_it_named(self):
        both = framed(message(7, FRIDAY, "", file=NOT_INCLUDED, media_type="video_file"), message(8, FRIDAY + 60, "x", poll={}))
        self.refused("(?s)message 7: holds file, media_type.*message 8: holds poll", both, ROW, "8\ten\t-\t\tok")
        one = framed(message(7, FRIDAY, "x"))
        self.refused("event is 32", one, "7\ten\tabc\t\tok")
        self.refused("two small letters", one, "7\tEN\t-\t\tok")
        self.refused("form this program", framed(message(7, FRIDAY, [["x"]])), ROW)
        self.refused("half of a sign", framed(message(7, FRIDAY, "a \ud83c b")), ROW)
        self.refused("no words and no picture", framed(message(7, FRIDAY, " \n")), ROW)

    def test_a_kind_that_telegram_does_not_show_is_asked_about(self):
        between = framed(message(7, FRIDAY, "a"), {"id": 8, "type": "unsupported"}, message(9, FRIDAY + 60, "b"))
        self.assertEqual(asked(between), {"8": f"Telegram does not show this message (unsupported), look at it: {telegram_export.ONLY_IF}"})
        self.refused("same messages: 8", between, ROW, "9\ten\t-\t\tok")

    def test_missing_numbers_are_named(self):
        gap = framed(message(7, FRIDAY, "a"), message(10, FRIDAY + 60, "b"))
        self.assertEqual(asked(gap), {"gap:8-9": GAP})
        self.assertEqual(asked(channel_with(message(3, SUNDAY_BEFORE, "before"), message(7, FRIDAY, "a"), message(9, MONDAY_AFTER, "after"))),
                         {"gap:4-6": GAP, "gap:8-8": GAP})
        album = [message(at, FRIDAY, "a" if at == 7 else "", photo=NOT_INCLUDED) for at in (7, 8)]
        self.assertEqual(asked(framed(*album, message(10, FRIDAY + 60, "b"))), {"gap:9-9": GAP})

    def test_what_changed_later_an_answer_and_the_same_words_are_asked_about(self):
        for more, words in (({"edited_unixtime": "9"}, "edited later"), ({"forwarded_from": "Amber Two"}, "forwarded"), ({"reply_to_message_id": 3}, "a reply")):
            with self.subTest(words=words):
                self.assertIn(words, asked(framed(message(7, FRIDAY, "x", **more)))["7"])
        twice = framed(message(7, FRIDAY, "x"), message(8, FRIDAY + 60, "x"))
        self.assertEqual(asked(twice), {"8": "the same words as message 7"})
        self.refused("8: the same words as message 7", twice, ROW, "8\tskip\t-\t\t? the same words as message 7")
        self.assertEqual(len(lines(twice, ROW, "8\tskip\t-\t\tok the same words as message 7")[0]), 1)

    def test_only_an_answer_to_the_same_question_counts(self):
        edited = framed(message(7, FRIDAY, "x", edited_unixtime="9"))
        for check in ("ok", "? edited later, these are the words of today", "ok sent as a reply", "", "yes"):
            with self.subTest(check=check):
                self.refused("7: edited later", edited, f"7\ten\t-\t\t{check}")
        made, notes = lines(edited, "7\ten\t-\t\tok edited later, these are the words of today")
        self.assertEqual((len(made), notes), (1, ["believed: 7: ok edited later, these are the words of today"]))

    def test_a_file_that_begins_late_or_ends_early_is_asked_about(self):
        alone = asked(channel_with(message(7, FRIDAY, "x")))
        self.assertEqual(sorted(alone), ["begin", "end"])
        self.assertIn("is the file whole", alone["end"])

    def test_the_trial_channel_and_any_other_channel_are_refused(self):
        for words, more in (("trial channel", {"id": 777}), ("trial channel", {"id": -100777}), ("trial channel", {"id": None}),
                            ("'Amber Trial', not of 'Amber Hall'", {"name": "Amber Trial"})):
            with self.subTest(more=more), self.assertRaisesRegex(ValueError, words):
                telegram_export.check_channel(channel_with(**more), "Amber Hall", "-100777")
        with self.assertRaisesRegex(ValueError, "begins with -100"):
            telegram_export.check_channel(channel_with(), "Amber Hall", "777")
        telegram_export.check_channel(channel_with(), "Amber Hall", "-100777")

    def test_other_exports_are_refused(self):
        old = message(7, FRIDAY, "x")
        del old["date_unixtime"]
        nameless = message(8, FRIDAY, "x")
        del nameless["id"]
        for words, export in (("newer Telegram", channel_with(old)), ("not of a channel", channel_with(type="personal_chat")),
                              ("one channel", {"chats": {"list": []}}), ("one channel", []), ("no message", channel_with()),
                              ("entry 1", channel_with("x")), ("entry 1", channel_with(nameless)),
                              ("have to rise", channel_with(message(7, FRIDAY, "a"), message(7, FRIDAY, "b"))),
                              ("order of their time", channel_with(message(7, FRIDAY, "a"), message(8, FRIDAY - 60, "b")))):
            with self.subTest(words=words), self.assertRaisesRegex(ValueError, words):
                week(export)

    def test_the_table_completed_by_a_person_gives_the_lines(self):
        export = framed(message(7, FRIDAY, "Amber\nBeats", photo=NOT_INCLUDED, reply_to_message_id=3))
        with tempfile.TemporaryDirectory() as folder:
            history, table = pathlib.Path(folder, "result.json"), pathlib.Path(folder, "table.tsv")
            history.write_text(json.dumps(export), encoding="utf-8")
            table.write_text(self.printed("table", ("--lang", "en"), history), encoding="utf-8")
            self.assertEqual(table.read_text(encoding="utf-8"), "7\ten\t-\t?\t? sent as a reply\tFri 2027-01-15 11:00\tAmber Beats\n"
                             "begin\tskip\t-\t\tok\nend\tskip\t-\t\tok\n")
            with self.assertRaises(SystemExit):
                self.printed("lines", ("--channel", "telegram"), history, table)
            table.write_text(table.read_text(encoding="utf-8").replace("? sent", "ok sent").replace("?", "poster-week"), encoding="utf-8")
            self.assertEqual(self.printed("lines", ("--channel", "telegram"), history, table),
                             "telegram\t-\t2027-01-15T10:00:00Z\ten\tAmber\\nBeats\tposter-week\n")

    def test_a_file_that_is_no_whole_json_is_named(self):
        with tempfile.TemporaryDirectory() as folder:
            for text in ("<html>", '{"name": "Amber Hall", "messages": [{"id": 1'):
                pathlib.Path(folder, "result.json").write_text(text, encoding="utf-8")
                with self.subTest(text=text), self.assertRaisesRegex(SystemExit, "no whole JSON"):
                    self.printed("table", ("--lang", "en"), pathlib.Path(folder, "result.json"))

    def test_the_whole_program_refuses_the_trial_channel(self):
        with tempfile.TemporaryDirectory() as folder:
            history = pathlib.Path(folder, "result.json")
            history.write_text(json.dumps({**framed(message(7, FRIDAY, "x")), "id": 777}), encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "trial channel"):
                self.printed("table", ("--lang", "en"), history)

    def printed(self, what, more, *files):
        out, said = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(said):
            telegram_export.main([what, "--zone", "Europe/Berlin", "--week", "2027-01-11",
                                  "--name", "Amber Hall", "--trial", "-100777", *more, *map(str, files)])
        self.assertIn("Europe/Berlin", said.getvalue())
        self.assertIn("channel: 'Amber Hall', public_channel", said.getvalue())
        return out.getvalue()


if __name__ == "__main__":
    unittest.main()
