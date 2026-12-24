import contextlib
import io
import itertools
import json
import os
import pathlib
import shutil
import sqlite3
import stat
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import textkit

index = textkit.load("index")
clean = index.clean
MARKER = "secretmarker"
SHOWN = """SELECT project, path, number, origin, time_ms, text FROM places JOIN sources ON sources.id = places.source
JOIN passages ON passages.rowid = places.passage ORDER BY project, path, number"""


def setUpModule():
    textkit.need_gitleaks()


def said(role, content, **more):
    row = {"type": role, "timestamp": "2026-01-02T03:04:05.678Z", "message": {"role": role, "content": content}, **more}
    return json.dumps(row) + "\n"


def spoken(role, text):
    return said(role, [{"type": "text", "text": text}])


def queued(prompt, sender, **more):
    """A message that reached the agent while it was busy."""
    note = {"type": "queued_command", "commandMode": "prompt", "prompt": prompt, "origin": sender and {"kind": sender}, **more}
    return json.dumps({"type": "attachment", "timestamp": "2026-01-02T03:04:05.678Z", "attachment": note}) + "\n"


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.place = self.home / "index"
        self.config = self.home / "text.conf"
        self.talk, self.notes = self.home / "talk", self.home / "notes"
        self.talk.mkdir()
        self.notes.mkdir()
        self.configure("transcripts amber HOME/talk", "documents birch HOME/notes")
        for owner, name in ((index, "INDEX_MOST"), (index, "commit"), (clean, "RULES"), (clean, "BATCH_MOST")):
            self.addCleanup(setattr, owner, name, getattr(owner, name))

    def configure(self, *lines):
        lines = ("# invented", "", "index HOME/index", "gitleaks " + textkit.GITLEAKS, *lines)
        self.config.write_text("".join(line.replace("HOME", str(self.home)) + "\n" for line in lines), encoding="utf-8")

    def write(self, name, *rows):
        with open(self.talk / name, "a", encoding="utf-8") as stream:
            stream.write("".join(rows))

    def note(self, name, text):
        (self.notes / name).parent.mkdir(parents=True, exist_ok=True)
        (self.notes / name).write_text(text, encoding="utf-8")

    def run_index(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = index.main([str(self.config)])
        self.out, self.err = out.getvalue(), err.getvalue()
        return code

    def good(self):
        self.assertEqual(self.run_index(), index.DONE, self.err)

    def rows(self, name="text.db"):
        with contextlib.closing(sqlite3.connect(self.place / name)) as database:
            return database.execute(SHOWN).fetchall()

    def texts(self):
        return [row[-1] for row in self.rows()]

    def hits(self, words):
        with contextlib.closing(sqlite3.connect(self.place / "text.db")) as database:
            return database.execute("SELECT count(*) FROM passages WHERE passages MATCH ?", (words,)).fetchone()[0]

    def stored(self, word):
        """Whether the bytes of a word stand in any file of the index, in capitals or not."""
        return any(word.encode("utf-8").lower() in path.read_bytes().lower() for path in self.place.iterdir())


class Cleaned(Home):
    def test_no_planted_value_is_in_the_file_and_the_words_around_are_found(self):
        for number, (name, lines) in enumerate(textkit.PLANTED.items()):
            text = "\n".join(["before%d" % number, *lines, "after%d" % number])
            self.write("one.jsonl", spoken("user", text))
            self.note("%s.md" % name, text.replace("before", "above").replace("after", "below"))
        self.good()
        self.assertEqual([secret for secret in textkit.SECRETS if self.stored(secret)], [])
        for number in range(len(textkit.PLANTED)):
            for word in ("before", "after", "above", "below"):
                self.assertEqual(self.hits("%s%d" % (word, number)), 1, (word, number))

    def test_a_mail_address_in_a_file_name_is_not_stored(self):
        self.note("letters/invented.person@mail.example.md", "some words")
        self.good()
        self.assertFalse(self.stored("invented.person"))
        self.assertEqual(self.rows()[0][1], "[removed: mail-address]")

    def test_a_refused_batch_stores_nothing_and_is_read_again(self):
        self.note("one.md", "some words")
        self.good()
        self.note("two.md", "other words")
        rules, clean.RULES = clean.RULES, self.home / "rules.toml"
        shutil.copy(rules, clean.RULES)
        real = clean.version
        clean.version = lambda program: clean.RULES.write_text("") and b"" or real(program)
        self.addCleanup(setattr, clean, "version", real)
        shutil.rmtree(self.place)
        self.assertEqual(self.run_index(), index.CLEANER)
        self.assertIn("not stored", self.err)
        self.assertEqual(self.rows(), [])
        clean.RULES, clean.version = rules, real
        self.good()
        self.assertEqual(self.texts(), ["some words", "other words"])

    def test_a_missing_gitleaks_stops_before_anything_is_made(self):
        self.config.write_text(self.config.read_text().replace(textkit.GITLEAKS, "/invented/no/gitleaks"))
        self.assertEqual(self.run_index(), index.CLEANER)
        self.assertFalse(self.place.exists())


class Taken(Home):
    def test_only_what_user_and_assistant_wrote_is_taken(self):
        tool = [{"type": "tool_result", "content": MARKER}, {"type": "tool_result", "content": [{"type": "text", "text": MARKER}]}]
        self.write("one.jsonl", spoken("user", "asked"), spoken("assistant", "answered"), said("user", "asked in one text"),
                   said("user", tool), said("assistant", [{"type": "thinking", "thinking": MARKER, "text": MARKER}]),
                   said("assistant", [{"type": "tool_use", "name": MARKER, "input": {"command": MARKER}}]),
                   said("user", MARKER, isMeta=True), said("user", MARKER, isCompactSummary=True),
                   said("user", MARKER, origin={"kind": "task-notification"}), said("user", "typed", origin={"kind": "human"}),
                   said("user", "<local-command-stdout>" + MARKER), said("user", "<bash-stdout>" + MARKER),
                   said("user", "kept <system-reminder>" + MARKER + "\n</system-reminder>words"),
                   queued(MARKER, "task-notification", commandMode="task-notification"), queued(MARKER, "peer", isMeta=True),
                   queued(MARKER, "coordinator"), queued(MARKER, None), queued(MARKER, "human", type="invented"))
        self.good()
        self.assertEqual(self.texts(), ["asked", "answered", "asked in one text", "typed", "kept words"])
        self.assertFalse(self.stored(MARKER))

    def test_what_a_human_typed_while_the_agent_was_busy_is_taken(self):
        self.write("one.jsonl", spoken("user", "asked"), queued("typed meanwhile", "human"),
                   queued([{"type": "text", "text": "typed with a picture"}, {"type": "image", "source": MARKER}], "human"))
        self.good()
        self.assertEqual([(row[3], row[4], row[5]) for row in self.rows()],
                         [("user", 1767323045678, text) for text in ("asked", "typed meanwhile", "typed with a picture")])

    def test_a_passage_knows_project_path_number_origin_and_time(self):
        self.write("one.jsonl", spoken("user", "first"), spoken("assistant", "second"))
        self.note("deep/two.md", "third")
        os.utime(self.notes / "deep/two.md", (1700000000, 1700000000))
        self.good()
        self.assertEqual(self.rows(), [("amber", "one.jsonl", 1, "user", 1767323045678, "first"),
                                       ("amber", "one.jsonl", 2, "assistant", 1767323045678, "second"),
                                       ("birch", "deep/two.md", 1, "document", 1700000000000, "third")])

    def test_links_dot_folders_and_other_files_are_left_out(self):
        (self.home / "away").mkdir()
        (self.home / "away/far.md").write_text(MARKER)
        (self.notes / "link.md").symlink_to(self.home / "away/far.md")
        (self.notes / "linked").symlink_to(self.home / "away")
        self.note(".git/one.md", MARKER)
        self.note("one.txt", MARKER)
        self.note("two.MD", "words")
        self.good()
        self.assertEqual(self.texts(), ["words"])

    def test_passages_have_at_most_two_kilobytes_and_are_cut_at_line_ends(self):
        lines = ["%04d some words of a line" % number for number in range(500)]
        self.note("lines.md", "\n".join(lines))
        self.good()
        texts = self.texts()
        self.assertEqual("\n".join(texts), "\n".join(lines))
        self.assertTrue(all(1900 < len(text.encode()) <= 2048 for text in texts[:-1]))

    def test_a_long_line_is_cut_at_spaces_and_never_inside_a_character(self):
        self.note("spaces.md", "word " * 1500)
        self.note("signs.md", "x" + "\u20ac" * 2500)
        self.good()
        texts = self.texts()
        self.assertTrue(all(len(text.encode()) <= 2048 for text in texts))
        self.assertEqual("".join(text for text in texts if "word" not in text), "x" + "\u20ac" * 2500)
        self.assertEqual(" ".join(text for text in texts if "word" in text), ("word " * 1500).strip())

    def test_bytes_that_are_no_text_become_marks_and_the_next_document_is_read(self):
        for name, before in (("one.md", b""), ("two.md", b"x"), ("three.md", b"words " * 300)):
            (self.notes / name).write_bytes(before + b"\xaf" * 3000)
        self.note("zebra.md", "good words")
        self.good()
        texts = self.texts()
        self.assertEqual(sum(text.count("\ufffd") for text in texts), 9000)
        self.assertTrue(all(len(text.encode()) <= 2048 for text in texts))
        self.assertEqual(self.hits("good"), 1)

    def test_a_cut_moves_on_also_where_no_character_begins(self):
        for text in (b"\xaf" * 5000, b"x" + b"\xaf" * 5000, b"x \xaf" * 2000):
            parts = list(itertools.islice(index.passages_of(text), 100))
            self.assertEqual(b"".join(parts), text)
            self.assertLess(len(parts), 5)
            self.assertLessEqual(max(map(len, parts)), 2048)

    def test_a_word_with_an_underscore_is_one_word(self):
        self.note("one.md", "call usage_time_read here")
        self.good()
        self.assertEqual([self.hits(word) for word in ("usage_time_read", "usage", "time")], [1, 0, 0])


class Sizes(Home):
    def test_a_message_that_does_not_fit_goes_whole_into_the_next_batch(self):
        clean.BATCH_MOST = 40000
        key = "\n".join([textkit.BEGIN, *textkit.KEY])
        for before in range(39000, 40000, 100):
            name = "%d.jsonl" % before
            filler = ("words " * 10 + "\n") * (before // 61)
            self.write(name, spoken("user", filler + "x" * (before % 61)), spoken("user", key + "\nafter the key"))
        sizes, real = [], clean.clean
        clean.clean = lambda program, texts: sizes.append(sum(map(len, texts))) or real(program, texts)
        self.addCleanup(setattr, clean, "clean", real)
        self.good()
        self.assertGreater(len(sizes), 5)
        self.assertLessEqual(max(sizes), clean.BATCH_MOST)
        self.assertEqual([line for line in textkit.KEY if self.stored(line)], [])
        self.assertEqual(sum("after the key" in text for text in self.texts()), 10)

    def test_what_is_above_four_megabytes_is_refused_and_counted(self):
        name, most = "one.jsonl", clean.BATCH_MOST
        self.write(name, spoken("user", "before"), spoken("user", MARKER + "a " * (most // 2)), spoken("user", "after"))
        self.note("two.md", MARKER + "a " * (most // 2))
        self.note("three.md", "with a \0 byte")
        self.good()
        self.assertEqual(self.texts(), ["before", "after"])
        self.assertIn("3 messages or documents refused", self.out)
        self.assertFalse(self.stored(MARKER))
        self.good()
        self.assertIn("3 messages or documents refused", self.out)

    def test_a_damaged_and_a_much_too_long_line_are_counted_and_the_next_is_read(self):
        self.write("one.jsonl", "{damaged\n", "[1]\n", said("user", MARKER, more="a" * index.LINE_MOST), spoken("user", "after"))
        self.good()
        self.assertEqual(self.texts(), ["after"])
        self.assertIn("3 messages or documents refused", self.out)

    def test_a_full_index_stops_with_code_5_and_keeps_what_it_has(self):
        self.note("one.md", "some words")
        self.good()
        index.INDEX_MOST = 200000
        self.note("two.md", "\n".join("line%d of many words" % number for number in range(20000)))
        self.assertEqual(self.run_index(), index.FULL)
        self.assertLessEqual((self.place / "text.db").stat().st_size, 200000)
        self.assertEqual(self.texts(), ["some words"])
        (self.notes / "one.md").unlink()
        self.assertEqual(self.run_index(), index.FULL)
        self.assertFalse(self.stored("some words"))


class Again(Home):
    """Many runs over harmless text: gitleaks is left out, all else is real."""

    def setUp(self):
        super().setUp()
        self.addCleanup(setattr, clean, "clean", clean.clean)
        self.addCleanup(setattr, clean, "version", clean.version)
        clean.clean = lambda program, texts: texts
        clean.version = lambda program: b"1"

    def fill(self):
        clean.BATCH_MOST = 3000
        for name in ("one", "two"):
            self.write(name + ".jsonl", *[spoken("user", "%s says %d %s" % (name, step, "word " * 100)) for step in range(12)])
        self.note("three.md", "a document " * 150)
        self.note("four.md", "another document")

    def stop_at(self, number, stored):
        """Runs in a child that dies at its commit of this number, before or after it; False when there are fewer commits."""
        child = os.fork()
        if child == 0:
            real, seen = index.commit, []

            def dying(database):
                seen.append(1)
                if len(seen) == number and not stored:
                    os._exit(9)
                real(database)
                if len(seen) == number:
                    os._exit(9)
            index.commit = dying
            self.run_index()
            os._exit(0)
        return os.waitstatus_to_exitcode(os.waitpid(child, 0)[1]) == 9

    def test_a_stop_at_each_commit_then_a_second_run_gives_the_same_passages(self):
        self.fill()
        self.good()
        whole, stops = self.rows(), 0
        self.assertGreater(len(whole), 20)
        for number in range(1, 100):
            died = []
            for stored in (False, True):
                shutil.rmtree(self.place)
                died.append(self.stop_at(number, stored))
                self.good()
                self.assertEqual(self.rows(), whole)
            if not any(died):
                break
            stops += 1
        self.assertGreater(stops, 5)

    def test_a_stop_while_a_document_is_replaced_leaves_it_whole(self):
        self.fill()
        self.good()
        self.note("three.md", "a new document " * 150)
        self.write("one.jsonl", spoken("user", "more"))
        shutil.copytree(self.place, self.home / "before", copy_function=shutil.copy2)
        self.good()
        whole = self.rows()
        for number in range(1, 4):
            for stored in (False, True):
                shutil.rmtree(self.place)
                shutil.copytree(self.home / "before", self.place)
                self.stop_at(number, stored)
                self.good()
                self.assertEqual(self.rows(), whole)

    def test_a_second_run_without_changes_adds_nothing(self):
        self.fill()
        self.good()
        before = self.rows()
        clean.clean = lambda program, texts: self.fail("there was nothing to clean")
        self.good()
        self.assertEqual(self.rows(), before)

    def test_new_lines_of_a_transcript_are_added_and_a_line_without_its_end_waits(self):
        line = spoken("user", "second")
        self.write("one.jsonl", spoken("user", "first"), line[:30])
        self.good()
        self.assertEqual(self.texts(), ["first"])
        self.write("one.jsonl", line[30:])
        self.good()
        self.assertEqual([row[2::3] for row in self.rows()], [(1, "first"), (2, "second")])

    def test_a_replaced_transcript_is_read_anew_and_one_that_is_gone_stays(self):
        self.write("one.jsonl", spoken("user", "first words"), spoken("user", "second words"))
        self.write("two.jsonl", spoken("user", "kept"))
        self.good()
        (self.talk / "one.jsonl").write_text(spoken("user", "third"))
        (self.talk / "two.jsonl").unlink()
        self.good()
        self.assertEqual(self.texts(), ["third", "kept"])

    def test_a_changed_document_replaces_its_passages(self):
        self.note("one.md", "old " * 2000)
        self.note("two.md", "other")
        self.good()
        self.note("one.md", "new " * 700)
        self.good()
        self.assertEqual((self.hits("old"), self.hits("new"), self.hits("other")), (0, 2, 1))

    def test_a_deleted_document_leaves_no_word_in_the_file(self):
        words = ["uniqueword%d" % number for number in range(3000)]
        self.note("one.md", " ".join(words))
        self.note("two.md", "other words")
        self.good()
        self.assertTrue(self.stored(words[7]))
        (self.notes / "one.md").unlink()
        self.good()
        self.assertEqual([word for word in words if self.stored(word)], [])
        self.assertFalse(self.stored("uniquewor"))
        self.assertEqual(self.texts(), ["other words"])

    def test_a_folder_that_cannot_be_read_loses_nothing_and_the_others_go_on(self):
        self.note("one.md", "some words")
        self.good()
        self.notes.rename(self.home / "elsewhere")
        self.write("one.jsonl", spoken("user", "new"))
        self.assertEqual(self.run_index(), index.SOURCE)
        self.assertEqual(self.texts(), ["new", "some words"])

    def test_a_source_the_configuration_no_longer_names_goes(self):
        self.note("one.md", "some words")
        self.write("one.jsonl", spoken("user", "talk"))
        self.good()
        self.configure("documents birch HOME/notes")
        self.good()
        self.assertEqual(self.texts(), ["some words"])
        self.assertFalse(self.stored("talk"))


class Rules(Home):
    def setUp(self):
        super().setUp()
        self.note("one.md", "about apples\nabout pears")
        self.good()
        self.rules = clean.RULES
        clean.RULES = self.home / "rules.toml"
        clean.RULES.write_text(self.rules.read_text() + "[[rules]]\nid = \"fruit\"\nregex = '''apples'''\n")

    def test_other_rules_build_a_new_index_and_the_old_one_stays_until_the_rename(self):
        seen, real = [], index.commit

        def watching(database):
            real(database)
            seen.append(self.texts())
        index.commit = watching
        self.good()
        self.assertGreaterEqual(len(seen), 2)
        self.assertEqual({tuple(texts) for texts in seen}, {("about apples\nabout pears",)})
        self.assertEqual(self.texts(), ["[removed: fruit]\nabout pears"])
        self.assertEqual(sorted(path.name for path in self.place.iterdir()), ["lock", "text.db"])

    def test_the_old_index_stays_while_a_source_cannot_be_read(self):
        self.notes.rename(self.home / "elsewhere")
        self.assertEqual(self.run_index(), index.SOURCE)
        self.assertEqual(self.texts(), ["about apples\nabout pears"])
        (self.home / "elsewhere").rename(self.notes)
        self.good()
        self.assertEqual(self.texts(), ["[removed: fruit]\nabout pears"])

    def test_a_half_built_index_with_rules_of_yesterday_is_not_used(self):
        self.notes.rename(self.home / "elsewhere")
        self.assertEqual(self.run_index(), index.SOURCE)
        self.assertTrue((self.place / "text.db.new").exists())
        clean.RULES = self.rules
        (self.home / "elsewhere").rename(self.notes)
        self.good()
        self.assertFalse((self.place / "text.db.new").exists())
        self.assertEqual(self.texts(), ["about apples\nabout pears"])


class Refused(Home):
    def test_a_wrong_configuration_names_the_line_and_makes_nothing(self):
        for line in ("other words here", "documents birch", "documents bad/name HOME/notes", "index HOME/two"):
            self.configure(line)
            self.assertEqual(self.run_index(), index.CONFIG)
            self.assertIn("line 5", self.err)
        self.configure("documents birch HOME/notes", "documents birch HOME/notes/")
        self.assertEqual(self.run_index(), index.CONFIG)
        self.assertIn("line 6", self.err)
        self.config.write_text("index somewhere\n")
        self.assertEqual(self.run_index(), index.CONFIG)
        self.config.unlink()
        self.assertEqual(self.run_index(), index.CONFIG)
        self.assertEqual(index.main([]), index.USAGE)
        self.assertFalse(self.place.exists())

    def test_the_folder_is_private(self):
        self.good()
        self.assertEqual(stat.S_IMODE(self.place.stat().st_mode), 0o700)
        self.assertEqual({stat.S_IMODE(path.stat().st_mode) for path in self.place.iterdir()}, {0o600})
        self.place.chmod(0o755)
        self.assertEqual(self.run_index(), index.STATE)

    def test_a_second_run_at_the_same_time_and_a_broken_index_stop(self):
        self.good()
        with index.open_folder(str(self.place)):
            self.assertEqual(self.run_index(), index.BUSY)
        (self.place / "text.db").write_bytes(b"no index at all, but some words " * 200)
        self.assertEqual(self.run_index(), index.STATE)


if __name__ == "__main__":
    unittest.main()
