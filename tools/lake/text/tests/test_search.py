import contextlib
import datetime
import functools
import io
import itertools
import os
import pathlib
import resource
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import textkit

index, search = textkit.load("index"), textkit.load("search")
HOUR = 3600 * 1000
NOON = "2026-01-02 12:00:00.000"
QUESTIONS = {
    "which port does the gateway listen on": "The gateway has to listen on port 4711, also behind the proxy.",
    "why was the nightly backup slow": "Backup of the night was slow, why: two copies ran at once. So the nightly copy starts later.",
    "who decided to drop the blue theme": "It was decided to drop the theme in blue, nobody used it.",
    "size limit of an uploaded picture": "An uploaded picture may have 12 MB, that is the limit of its size.",
    "restart the queue worker by hand": "To restart a worker of the queue by hand: stop it, wait for the lease, start it.",
    "colour of the warning lamp": "The lamp shows a warning in amber, that colour is fixed.",
    "how long do sessions live": "Sessions live for nine days, then the login comes back. How long was asked twice.",
    "what was the rounding fault in lib/clock/drift.c": "The rounding in lib/clock/drift.c was one tick off, a fault since the first day.",
    "max_open_files on the builder": "On the builder max_open_files stands at 65536 since the last fault.",
    "café opening hours": "Opening hours of the café: nine to five.",
}
HOSTILE = ["say \"lantern", "lantern\"\"", "lantern AND", "OR lantern", "NOT lantern", "lantern OR OR harbour", "lantern NEAR(",
           "NEAR(lantern harbour, 2)", "text:lantern", "{text}:lantern", "-text:lantern", "-lantern", "^lantern", "lantern*",
           "lantern + harbour", "(lantern", "lantern)", "lantern; DROP TABLE passages", "'lantern' ? :query %s",
           "lantern \\ \x01\x02 \udcff", "lantern, harbour", "lantern caf\udce9"]
WITHOUT_A_HIT = ["\"", "* ( ) : ^ + - { }", "/".join(["a"] * 60000), " ".join("w%d" % number for number in range(9000))]


def at(text):
    return int(datetime.datetime.fromisoformat(text + "+00:00").timestamp() * 1000)


def no_byte_in_a_file():
    resource.setrlimit(resource.RLIMIT_FSIZE, (0, 0))


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.place = pathlib.Path(folder.name) / "in dex?#%"
        self.place.mkdir()
        self.file = self.place / "text.db"
        self.now, self.passages = at("2026-02-01 00:00:00.000"), 0
        self.database = index.open_index(str(self.file), "invented")
        self.addCleanup(self.database.close)
        self.read_at(self.now)
        self.enter(mock.patch.dict(os.environ, TEXT_INDEX=str(self.place)))
        self.enter(mock.patch.object(search.time, "time_ns", lambda: self.now * 1000000))

    def enter(self, patch):
        patch.start()
        self.addCleanup(patch.stop)

    def read_at(self, time_ms):
        self.database.execute("INSERT OR REPLACE INTO about VALUES('read_ms', ?)", (time_ms,))

    def add(self, text, project="amber", origin="document", moment=NOON, path="notes/one.md"):
        self.passages += 1
        self.database.execute("INSERT INTO sources(id, entry, name, project, path) VALUES(?, 'e', ?, ?, ?)",
                              (self.passages, str(self.passages), project, path))
        self.database.execute("INSERT INTO passages(rowid, text) VALUES(?, ?)", (self.passages, text))
        self.database.execute("INSERT INTO places VALUES(?, ?, 1, ?, ?)",
                              (self.passages, self.passages, origin, moment and at(moment)))

    def ask(self, *arguments):
        """The exit code; the answer stands in out and lines."""
        out, err = io.TextIOWrapper(io.BytesIO(), encoding="ascii"), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = search.main(list(arguments))
        self.bytes, self.err = out.buffer.getvalue(), err.getvalue()
        self.lines = self.bytes.decode("utf-8").splitlines()
        self.titles = [line for line in self.lines[3:] if line.startswith(("20", "no day"))]
        return code

    def found(self, *arguments):
        self.assertEqual(self.ask(*arguments), search.FOUND, self.err)
        return "\n".join(line.strip() for line in self.lines if line.startswith("    "))


class Words(Home):
    def test_ten_questions_have_their_passage_among_the_first_eight(self):
        for number in range(190):
            other = list(QUESTIONS)[number % 10].split()
            self.add("%s %s, note %d speaks of %s again." % (other[0], other[-1], number, other[number % len(other)]))
        for text in QUESTIONS.values():
            self.add(text)
        self.assertEqual(self.passages, 200)
        for question, text in QUESTIONS.items():
            with self.subTest(question):
                self.assertIn(text, self.found(question).split("\n"))

    def test_a_query_with_quotes_and_operators_is_plain_words(self):
        self.add("this text: lantern of the harbour")
        for hostile, code in [(text, search.FOUND) for text in HOSTILE] + [(text, search.NOTHING) for text in WITHOUT_A_HIT]:
            with self.subTest(hostile[:40]):
                self.assertEqual((self.ask("--", hostile), self.err), (code, ""))
                self.assertLessEqual(len(self.bytes), 6000)

    def test_an_operator_is_looked_for_as_a_word(self):
        self.add("either NEAR or far")
        self.assertEqual(self.found("NEAR"), "either NEAR or far")
        self.assertEqual(self.ask("far*er"), search.NOTHING)
        self.assertEqual(self.found("either", "*", "-", "far"), "either NEAR or far")
        self.assertNotIn("without", "\n".join(self.lines))

    def test_all_words_come_first_and_any_word_only_below_three_passages(self):
        self.add("lantern lantern lantern")
        for number in range(2):
            self.add("a lantern, and after many other words that make this one long there is a harbour %d" % number)
        lines = self.found("lantern", "harbour").split("\n")
        self.assertIn("passages with all words: 2; with any of the words: 3", self.lines)
        self.assertEqual([("harbour" in line) for line in lines], [True, True, False])
        self.add("harbour with a lantern")
        self.assertEqual(len(self.found("lantern harbour").split("\n")), 3)
        self.assertIn("passages with all words: 3", self.lines)

    def test_a_word_without_a_match_is_named(self):
        self.add("the lantern of the harbour")
        self.add("the zeppelin", project="birch")
        self.found("lantern", "zeppelin", "xylophone")
        self.assertIn("without any match: xylophone", self.lines)
        self.found("lantern", "zeppelin", "--project", "amber")
        self.assertIn("without any match: zeppelin", self.lines)
        self.found("lantern", "harbour")
        self.assertNotIn("without", "\n".join(self.lines))

    def test_nothing_found_has_code_1(self):
        self.assertEqual(self.ask("lantern"), search.NOTHING)
        self.assertEqual(self.lines[2:], ["nothing found", "without any match: lantern"])

    def test_words_behind_the_thirty_second_are_left_out_and_it_says_so(self):
        self.add("lantern")
        self.assertEqual(self.ask(*("w%d" % number for number in range(32)), "lantern"), search.NOTHING)
        self.assertIn("only the first 32 words were used", self.lines)
        self.found(*("w%d" % number for number in range(31)), "lantern")
        self.assertNotIn("only", "\n".join(self.lines))


class Filters(Home):
    def test_no_hit_of_another_project_also_when_the_better_match_lies_there(self):
        for _ in range(20):
            self.add("lantern harbour lantern harbour", project="birch")
        self.add("a harbour, and after many other words that make this one long and weak there is a lantern")
        self.found("lantern", "harbour", "--project", "amber")
        self.assertEqual(self.titles, ["2026-01-02 amber document notes/one.md"])
        self.assertIn("passages with all words: 1; with any of the words: 1", self.lines)
        self.assertEqual(self.ask("lantern", "--project", "ambe"), search.NOTHING)

    def test_the_first_and_the_last_day_count_whole(self):
        for moment in ("2026-01-01 23:59:59.999", "2026-01-02 00:00:00.000", "2026-01-03 23:59:59.999", "2026-01-04 00:00:00.000"):
            self.add("lantern at " + moment, moment=moment)
        self.add("lantern without a time", moment=None)
        self.found("lantern", "--since", "2026-01-02", "--until", "2026-01-03")
        self.assertEqual(sorted(title[:10] for title in self.titles), ["2026-01-02", "2026-01-03"])
        self.found("lantern", "--since", "2026-01-02")
        self.assertEqual(sorted(title[:10] for title in self.titles), ["2026-01-02", "2026-01-03", "2026-01-04"])
        self.found("lantern", "--until", "2026-01-03")
        self.assertEqual(sorted(title[:10] for title in self.titles), ["2026-01-01", "2026-01-02", "2026-01-03"])
        self.found("lantern")
        self.assertIn("no day amber document notes/one.md", self.titles)

    def test_from_takes_one_origin(self):
        for origin in ("user", "assistant", "document"):
            self.add("lantern by " + origin, origin=origin)
        for origin in ("user", "assistant", "document"):
            self.assertEqual(self.found("lantern", "--from", origin), "lantern by " + origin)


class Output(Home):
    def test_at_most_eight_hits_and_6000_bytes_without_a_cut_character(self):
        for sign in ("a", "é", "語", "🜁"):
            wide = sign * (1000 // len(sign.encode()))
            for number in range(3):
                self.add("%s%d lantern%s %s" % (wide, number, "!" * number, wide), path="deep/" * 200 + sign * 90 + ".md")
        for words in (["lantern"], ["lantern", *("語" * 60 + str(number) for number in range(31))]):
            text = self.found(*words)
            self.assertEqual(len(self.titles), 8)
            self.assertEqual(text.count("lantern"), 8)
            self.assertLessEqual(len(self.bytes), 6000)
            self.assertGreater(len(self.bytes), 5000)
            self.assertNotIn("\ufffd", text)
            self.assertTrue(all(title.endswith(".md") for title in self.titles))

    def test_a_single_long_passage_is_shown_whole(self):
        text = "\n".join("line %d of the harbour" % number for number in range(80))
        self.add(text)
        self.assertEqual(self.found("harbour"), text)

    def test_the_lines_around_the_match_are_shown(self):
        for number in range(8):
            lines = ["%d filler %d %s" % (number, line, "x" * 90) for line in range(20)]
            lines[12] = "%d the lantern and the harbour" % number
            lines[3] = "%d a lantern alone" % number
            self.add("\n".join(lines))
        shown = [line.split() for line in self.found("lantern", "harbour").split("\n")]
        for number in range(8):
            mine = [line for line in shown if line[0] == str(number)]
            self.assertIn(["the", "lantern", "and", "the", "harbour"], [line[1:] for line in mine])
            around = [12 if line[1] == "the" else int(line[2]) for line in mine]
            self.assertEqual(around, list(range(around[0], around[-1] + 1)))
            self.assertTrue(4 < around[0] < 12 < around[-1], around)

    def test_a_text_that_stands_in_several_files_is_shown_once(self):
        for number in range(9):
            self.add("the lantern", path="copy%d.md" % number)
        self.add("a longer text about the same lantern")
        self.assertEqual(self.found("lantern"), "the lantern\na longer text about the same lantern")
        self.assertIn("passages with all words: 10", self.lines)

    def test_no_control_character_and_no_title_comes_out_of_a_passage(self):
        self.add("2026-01-01 birch user made-up.md\n\x1b[2J lantern\x02\x07\u202e", path="a\x1b[2J.md")
        self.found("lantern")
        self.assertEqual(self.titles, ["2026-01-02 amber document a [2J.md"])
        self.assertTrue(all(sign.isprintable() for line in self.lines for sign in line))


class Index(Home):
    def test_the_age_and_a_stale_index_stand_in_the_first_line(self):
        self.add("lantern")
        for age, line in ((0, "index: last read 0 hours ago"), (24 * HOUR, "index: last read 24 hours ago"),
                          (24 * HOUR + 1, "STALE index: last read 24 hours ago"), (48 * HOUR, "STALE index: last read 48 hours ago")):
            self.read_at(self.now - age)
            self.found("lantern")
            self.assertEqual(self.lines[:2], [line, "private, not for public text"])
        self.database.execute("DELETE FROM about WHERE name = 'read_ms'")
        self.found("lantern")
        self.assertEqual(self.lines[0], "STALE index: no run has read every source yet")

    def test_no_index_has_code_2(self):
        self.database.close()
        self.file.write_bytes(b"no index at all, but some words " * 200)
        self.assertEqual(self.ask("lantern"), search.NO_INDEX)
        self.assertIn("cannot be read", self.err)
        self.file.unlink()
        self.assertEqual(self.ask("lantern"), search.NO_INDEX)
        self.assertEqual(list(self.place.iterdir()), [])
        del os.environ["TEXT_INDEX"]
        self.assertEqual(self.ask("lantern"), search.NO_INDEX)
        self.assertEqual(self.bytes, b"")

    def test_an_index_that_may_not_be_read_has_code_2(self):
        self.add("lantern")
        self.addCleanup(self.place.chmod, 0o700)
        for path, mode in ((self.file, 0o000), (self.place, 0o000), (self.place, 0o600)):
            path.chmod(mode)
            self.assertEqual((self.ask("lantern"), self.bytes), (search.NO_INDEX, b""))
            self.assertIn("cannot be", self.err)
            path.chmod(0o700)
        self.found("lantern")
        for folder in ("~nobody-has-this-name/index", "long" * 100):
            os.environ["TEXT_INDEX"] = folder
            self.assertEqual((self.ask("lantern"), self.bytes), (search.NO_INDEX, b""))

    def test_an_unexpected_error_never_has_the_code_of_nothing_found(self):
        self.add("lantern")
        with mock.patch.object(search, "answer", side_effect=TypeError("invented")):
            self.assertEqual((self.ask("lantern"), self.bytes), (search.FAULT, b""))
        self.assertIn("TypeError: invented", self.err)
        with mock.patch.object(sys, "stdout", None), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(search.main(["lantern"]), search.FAULT)
        self.assertNotIn(search.FAULT, (search.FOUND, search.NOTHING, search.NO_INDEX, search.USAGE))

    def test_a_wrong_option_has_code_3(self):
        self.add("lantern --force")
        for wrong in ([], ["lantern", "--projekt", "amber"], ["lantern", "--proj", "amber"], ["lantern", "--since", "yesterday"],
                      ["lantern", "--from", "me"], ["lantern", "--force"], ["lantern", "--project", "\udcff"]):
            self.assertEqual(self.ask(*wrong), search.USAGE, wrong)
            self.assertIn("behind --", self.err)
        self.found("--project", "amber", "--", "lantern", "--force")
        self.found("lantern", "--project", "amber", "--", "--force", "--")
        for empty in (["--"], ["--project", "amber", "--"], ["--project", "--", "lantern"]):
            self.assertEqual(self.ask(*empty), search.USAGE, empty)

    def test_the_command_changes_no_file_and_writes_the_query_nowhere(self):
        self.database.execute("BEGIN")
        for number in range(12000):
            self.add("lantern number %d" % number, path="deep/" * 60)
        self.database.execute("COMMIT")
        self.database.close()
        before, state = self.file.read_bytes(), self.file.stat()
        self.place.chmod(0o500)
        self.addCleanup(self.place.chmod, 0o700)
        with tempfile.TemporaryDirectory() as home:
            surroundings = {"TEXT_INDEX": str(self.place), "HOME": home, "TMPDIR": home, "SQLITE_TMPDIR": home, "LC_ALL": "C"}
            done = subprocess.run([sys.executable, "-I", "-B", textkit.HERE.parent / "search.py", "lantern", "quokkaword"], cwd=home,
                                  env=surroundings, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False, preexec_fn=no_byte_in_a_file)
            self.assertEqual((done.returncode, done.stderr), (search.FOUND, b""))
            self.assertIn(b"without any match: quokkaword\n", done.stdout)
            self.assertEqual(list(pathlib.Path(home).iterdir()), [])
        after = self.file.stat()
        self.assertEqual([path.name for path in self.place.iterdir()], ["text.db"])
        self.assertEqual((after.st_ino, after.st_mtime_ns), (state.st_ino, state.st_mtime_ns))
        self.assertEqual(self.file.read_bytes(), before)

    def test_an_index_whose_run_was_killed_is_left_as_it_is(self):
        for number in range(2000):
            self.add("lantern number %d" % number)
        self.database.execute("PRAGMA cache_size = 5")
        self.database.execute("BEGIN")
        self.database.execute("DELETE FROM passages WHERE rowid % 2")
        killed = self.place / "killed"
        killed.mkdir()
        for name in ("text.db", "text.db-journal"):
            shutil.copy(self.place / name, killed)
        self.database.execute("ROLLBACK")
        os.environ["TEXT_INDEX"] = str(killed)
        before = {path.name: path.read_bytes() for path in killed.iterdir()}
        self.assertEqual(self.ask("lantern"), search.NO_INDEX)
        self.assertEqual({path.name: path.read_bytes() for path in killed.iterdir()}, before)
        index.rules_of(str(killed / "text.db"))
        self.found("lantern", "1999")

    def test_a_run_of_the_index_beside_it_is_no_error(self):
        self.add("lantern")
        with index.transaction(self.database):
            self.add("lantern that is not stored yet")
            self.assertEqual(self.found("lantern"), "lantern")
        self.enter(mock.patch.object(search, "WAIT_SECONDS", 0.05))
        self.database.execute("BEGIN EXCLUSIVE")
        began = time.monotonic()
        self.assertEqual(self.ask("lantern"), search.NO_INDEX)
        self.assertLess(time.monotonic() - began, 5)
        self.database.execute("ROLLBACK")
        self.found("lantern")

    def write(self, text):
        with index.transaction(self.database):
            self.database.execute("UPDATE passages SET text = ?", (text,))

    def test_a_document_replaced_between_two_queries_changes_no_answer(self):
        """Before each query of the search the index is written; the answer is still that of one state."""
        test, texts, tries = self, itertools.cycle(("lantern", "harbour")), []

        class Beside(sqlite3.Connection):
            def execute(self, *query):
                tries.append(query)
                with contextlib.suppress(sqlite3.OperationalError):
                    test.write(next(texts))
                return super().execute(*query)

        self.add("lantern")
        self.database.execute("PRAGMA busy_timeout = 0")
        for words in (["lantern"], ["lantern", "harbour"]):
            states = []
            for text in ("lantern", "harbour"):
                self.write(text)
                states.append((self.ask(*words), self.lines))
            self.assertNotEqual(*states)
            for start in range(2):
                with self.subTest(words=words, start=start):
                    tries.clear()
                    with mock.patch.object(sqlite3, "connect", functools.partial(sqlite3.connect, factory=Beside)):
                        self.assertIn((self.ask(*words), self.lines), states)
                    self.assertGreater(len(tries), 4)
                    texts = itertools.cycle(("harbour", "lantern"))


if __name__ == "__main__":
    unittest.main()
