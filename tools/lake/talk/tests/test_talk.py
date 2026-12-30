"""Tests of tools/lake/talk/talk.py with invented records, a made-up gitleaks, and watched writes."""

import contextlib
import fcntl
import io
import json
import pathlib
import shutil
import sqlite3
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import talkkit

talk = talkkit.talk
EXPECTED_ANTIGRAVITY = (
    b'{"id":"antigravity-s-one-1","kind":"message","project":"amber","title":"Move the lamp. Keep the old one.",'
    b'"time_ms":1767323045000,"author":"agent","text":"Move the lamp.\\nKeep the old one."}\n'
    b'{"id":"antigravity-s-one-4","kind":"message","project":"amber","title":"Move the lamp. Keep the old one.",'
    b'"time_ms":1767323045000,"author":"agent","text":"The lamp stands left."}\n'
)
KEY_ORDER = "a" * 110 + " " + talkkit.KEY + "\nother words"
EMPTY_ORDER = "<USER_REQUEST></USER_REQUEST>\n<ADDITIONAL_METADATA>\nPut in by the program.\n</ADDITIONAL_METADATA>"


def many(good, odd):
    return [talkkit.step("GENERIC", "Output.") for _ in range(good)] + [talkkit.step("NEW_KIND", "Odd.") for _ in range(odd)]


class Talk(talkkit.Home):
    def test_the_expected_things_of_antigravity(self):
        self.session("s-one", *talkkit.LAMP, '{"type":"USER_IN', end="")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("antigravity amber: 1 sessions, 2 messages, 1 files written, 0 refused, 0 of 5 lines unknown", self.printed)
        self.assertEqual(self.files(), {"antigravity-amber/s-one.things.jsonl": EXPECTED_ANTIGRAVITY})

    def test_the_expected_things_of_opencode(self):
        self.messages("ses_one", *talkkit.DOOR)
        self.configure("opencode amber DATABASE")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("opencode amber: 1 sessions, 2 messages, 1 files written, 0 refused, 0 of 5 lines unknown", self.printed)
        rows = self.rows()
        self.assertEqual([row["id"] for row in rows], ["opencode-ses_one-1", "opencode-ses_one-2"])
        self.assertEqual([row["title"] for row in rows], ["Paint the door.", "Paint the door."])
        self.assertEqual([row["text"] for row in rows], ["Paint the door.", "First.\nSecond."])
        self.assertEqual([row["time_ms"] for row in rows], [talkkit.MOMENT_MS, talkkit.MOMENT_MS])
        self.assertEqual([row["author"] for row in rows], ["agent", "agent"])

    def test_a_key_in_a_message_never_reaches_the_disk(self):
        self.session("s-one", talkkit.step("USER_INPUT", talkkit.ordered(KEY_ORDER)))
        kept, paths = self.watch()
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertFalse([piece for piece in kept if talkkit.KEY.encode("ascii") in piece])
        self.assertEqual([pathlib.Path(path).name for path in paths], ["lock", "s-one.things.jsonl.new", "about.json.new"])
        row = self.rows()[0]
        self.assertEqual(row["title"], "[removed: made-up] other words")
        self.assertEqual(row["text"], "[removed: made-up]\nother words")

    def test_a_key_at_the_end_of_the_title_leaves_no_half(self):
        self.session("s-one", talkkit.step("USER_INPUT", talkkit.ordered(KEY_ORDER)))
        kept, _ = self.watch()
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertFalse([piece for piece in kept if b"made-up-k" in piece])
        self.assertEqual(self.rows()[0]["title"], "[removed: made-up] other words")

    def test_the_tables_with_sign_ins_are_never_read(self):
        self.messages("ses_one", *talkkit.DOOR)
        self.configure("opencode amber DATABASE")
        tables = set()
        original = talk.allow

        def spy(action, table, *rest):
            if action == sqlite3.SQLITE_READ:
                tables.add(table)
            return original(action, table, *rest)

        talk.allow = spy
        self.addCleanup(setattr, talk, "allow", original)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(tables, {"session_message"})
        self.assertFalse([content for content in self.files().values() if b"planted" in content])
        with contextlib.closing(talk.open_database(str(self.database))) as database:
            with self.assertRaisesRegex(sqlite3.DatabaseError, "prohibited"):
                database.execute("SELECT * FROM account")

    def test_a_database_in_use_keeps_its_bytes(self):
        self.messages("ses_one", *talkkit.DOOR)
        self.configure("opencode amber DATABASE")
        write = self.writer()
        self.assertEqual(write(), "written")
        before = self.bytes_of_database()
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("2 sessions, 3 messages, 2 files written", self.printed)
        self.assertEqual(self.bytes_of_database(), before)

    def test_a_symlinked_database_in_use_keeps_its_bytes(self):
        self.messages("ses_one", *talkkit.DOOR)
        link = self.home / "link.db"
        link.symlink_to(self.database)
        self.configure("opencode amber %s" % link)
        write = self.writer()
        self.assertEqual(write(), "written")
        before = self.bytes_of_database()
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("2 sessions, 3 messages, 2 files written", self.printed)
        self.assertEqual(self.bytes_of_database(), before)
        self.assertFalse(pathlib.Path(str(link) + "-shm").exists())

    def test_its_program_writes_while_it_is_read(self):
        self.messages("ses_one", *talkkit.DOOR)
        self.configure("opencode amber DATABASE")
        write = self.writer()
        self.assertEqual(write(), "written")
        answers = []
        original = talk.words_of_message

        def interleaved(kind, data):
            if not answers:
                answers.append(write())
            return original(kind, data)

        talk.words_of_message = interleaved
        self.addCleanup(setattr, talk, "words_of_message", original)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(answers, ["written"])
        self.assertIn("4 messages", self.printed)

    def test_a_database_that_would_be_locked_is_refused(self):
        self.messages("ses_one", *talkkit.DOOR, mode="DELETE")
        self.configure("opencode amber DATABASE")
        self.assertEqual(self.run_it(), 4)
        self.assertIn("WAL", self.err)
        self.assertFalse((self.out / "opencode-amber").exists())

    def test_one_unknown_line_in_ten_is_counted_by_name(self):
        self.session("s-one", *many(9, 1))
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("1 of 10 lines unknown (NEW_KIND 1)", self.printed)

    def test_more_than_one_in_ten_ends_with_4_and_keeps_the_files(self):
        self.session("s-one", *talkkit.LAMP)
        self.assertEqual(self.run_it(), 0, self.err)
        before_files = self.files()
        about_path = self.out / "antigravity-amber" / "about.json"
        before_about = about_path.read_bytes()
        self.session("s-one", *many(8, 1))
        self.assertEqual(self.run_it(), 4)
        self.assertIn("1 of 9 lines unknown (NEW_KIND 1); its program has changed the form", self.err)
        self.assertEqual(self.files(), before_files)
        self.assertEqual(about_path.read_bytes(), before_about)

    def test_each_kind_of_unknown_has_its_name(self):
        self.session("s-one", *many(26, 0), talkkit.step("NEW_KIND"), "broken {", talkkit.step("USER_INPUT"))
        self.assertEqual(self.run_it(), 4)
        self.assertIn("3 of 29 lines unknown (NEW_KIND 1, USER_INPUT 1, damaged 1)", self.err)

    def test_an_unknown_part_makes_the_answer_unknown(self):
        rows = [("user", {"text": "Go."}), *[("system", {})] * 27,
                ("assistant", talkkit.said(("text", "Ok."), ("prose", "Odd."))), ("assistant", {"content": []})]
        self.messages("ses_one", *rows)
        self.configure("opencode amber DATABASE")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("2 of 30 lines unknown (assistant 2)", self.printed)
        self.assertEqual([row["text"] for row in self.rows()], ["Go."])

    def test_each_unknown_row_of_the_database_has_its_name(self):
        rows = [("user", {"text": "Go."}), *[("system", {})] * 27, ("newkind", {"text": "Odd."}), ("user", {"parts": []})]
        self.messages("ses_one", *rows)
        self.configure("opencode amber DATABASE")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("1 messages, 1 files written, 0 refused, 2 of 30 lines unknown (newkind 1, user 1)", self.printed)
        self.assertEqual([row["text"] for row in self.rows()], ["Go."])

    def test_a_session_that_is_gone_keeps_its_file(self):
        self.session("s-one", *talkkit.LAMP)
        self.assertEqual(self.run_it(), 0, self.err)
        first = self.files()["antigravity-amber/s-one.things.jsonl"]
        shutil.rmtree(self.steps / "brain" / "s-one")
        self.session("s-two", talkkit.step("PLANNER_RESPONSE", "Alone."))
        self.assertEqual(self.run_it(), 0, self.err)
        files = self.files()
        self.assertEqual(sorted(files), ["antigravity-amber/s-one.things.jsonl", "antigravity-amber/s-two.things.jsonl"])
        self.assertEqual(files["antigravity-amber/s-one.things.jsonl"], first)
        self.assertEqual(json.loads(files["antigravity-amber/s-two.things.jsonl"])["title"], "(no order)")

    def test_a_second_run_writes_no_thing(self):
        self.session("s-one", *talkkit.LAMP)
        self.messages("ses_one", *talkkit.DOOR)
        self.configure("antigravity amber STEPS", "opencode birch DATABASE")
        self.assertEqual(self.run_it(), 0, self.err)
        paths = sorted(self.out.rglob("*.things.jsonl"))
        before = [(path.stat().st_ino, path.stat().st_mtime_ns) for path in paths]
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.printed.count("0 files written"), 2)
        self.assertEqual([(path.stat().st_ino, path.stat().st_mtime_ns) for path in paths], before)

    def test_a_cut_text_is_taken_from_the_second_file(self):
        cut = "<USER_REQUEST>\nBegin <truncated 9 bytes> end\n</USER_REQUEST>\n"
        whole = [{"step_index": 0, **talkkit.step("USER_INPUT", talkkit.ordered("Begin and all of it to the end"))}]
        self.session("s-one", talkkit.step("USER_INPUT", cut, truncated_fields=["content"]), whole=whole)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.rows()[0]["text"], "Begin and all of it to the end")
        shutil.rmtree(self.steps / "brain" / "s-one")
        self.session("s-one", talkkit.step("USER_INPUT", cut, truncated_fields=["content"]))
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual(self.rows()[0]["text"], "Begin <truncated 9 bytes> end")

    def test_the_borders_of_a_message(self):
        order = "a" + "Ж" * 61
        steps = [
            talkkit.step("USER_INPUT", talkkit.ordered(order)),
            talkkit.step("PLANNER_RESPONSE", "a" * 1048576),
            talkkit.step("PLANNER_RESPONSE", "a" * 1048577),
            talkkit.step("PLANNER_RESPONSE", "a\0b"),
            talkkit.step("PLANNER_RESPONSE", " \n "),
            talkkit.step("PLANNER_RESPONSE", "No time.", created_at="soon"),
        ]
        self.session("s-one", *steps)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("3 messages", self.printed)
        self.assertIn("2 refused", self.printed)
        rows = self.rows()
        self.assertEqual([row["id"] for row in rows], ["antigravity-s-one-1", "antigravity-s-one-2", "antigravity-s-one-6"])
        self.assertEqual(len(rows[0]["title"].encode("utf-8")), 119)
        self.assertEqual(rows[1]["text"], "[removed: long-line]")
        self.assertNotIn("time_ms", rows[2])

    def test_an_empty_order_takes_nothing(self):
        steps = [
            talkkit.step("USER_INPUT", EMPTY_ORDER),
            talkkit.step("USER_INPUT", "<USER_REQUEST>No end."),
            talkkit.step("PLANNER_RESPONSE", "Alone."),
        ]
        self.session("s-one", *steps)
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertIn("2 messages", self.printed)
        self.assertIn("0 of 3 lines unknown", self.printed)
        rows = self.rows()
        self.assertEqual([row["id"] for row in rows], ["antigravity-s-one-2", "antigravity-s-one-3"])
        self.assertEqual([row["text"] for row in rows], ["No end.", "Alone."])
        self.assertEqual([row["title"] for row in rows], ["No end.", "No end."])

    def test_an_empty_source_is_a_fault(self):
        self.assertEqual(self.run_it(), 4)
        self.assertIn("holds no line", self.err)

    def test_a_missing_source_does_not_stop_the_other(self):
        self.session("s-one", *talkkit.LAMP)
        self.configure("opencode amber DATABASE", "antigravity b STEPS")
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err.count("\n"), 1)
        self.assertIn("2 messages", self.printed)

    def test_without_a_whole_answer_of_gitleaks_nothing_is_stored(self):
        self.session("s-one", *talkkit.LAMP)
        (self.home / "gitleaks").write_text("#!/bin/sh\nexit 0\n", encoding="ascii")
        (self.home / "gitleaks").chmod(0o700)
        self.assertEqual(self.run_it(), 6)
        self.assertEqual([path.name for path in self.out.iterdir()], ["lock"])

    def test_every_batch_is_cleaned_before_anything_is_stored(self):
        long = [talkkit.step("PLANNER_RESPONSE", "a" * 1048576) for _ in range(5)]
        self.session("s-one", *long, talkkit.step("PLANNER_RESPONSE", "The last batch."))
        program = self.home / "gitleaks"
        whole = program.read_text(encoding="ascii")
        program.write_text(whole.replace("rules = {", "if b\"last batch\" in b\"\".join(lines): sys.exit(0)\nrules = {"), encoding="ascii")
        self.assertEqual(self.run_it(), 6)
        self.assertEqual([path.name for path in self.out.iterdir()], ["lock"])
        program.write_text(whole, encoding="ascii")
        self.assertEqual(self.run_it(), 0, self.err)
        self.assertEqual([row["id"] for row in self.rows()], ["antigravity-s-one-%d" % number for number in range(1, 7)])
        self.assertEqual(self.rows()[-1]["text"], "The last batch.")

    def test_wrong_configurations(self):
        cases = (
            (("antigravity amber",), 5),
            (("antigravity .a X",), 5),
            (("antigravity a X", "antigravity a Y"), 6),
            (("out X",), 5),
            (("cursor a X",), 5),
            ((), None),
        )
        for lines, line_number in cases:
            with self.subTest(lines=lines):
                self.configure(*lines)
                self.assertEqual(self.run_it(), 2)
                if line_number is not None:
                    self.assertIn("line %d" % line_number, self.err)
                self.assertFalse(self.out.exists())
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(talk.main([]), 1)

    def test_the_folder_is_private_and_only_one_run_works(self):
        self.session("s-one", *talkkit.LAMP)
        self.out.mkdir()
        self.out.chmod(0o755)
        self.assertEqual(self.run_it(), 3)
        self.out.chmod(0o700)
        with open(self.out / "lock", "ab") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.run_it(), 7)


if __name__ == "__main__":
    unittest.main()
