import pathlib
import re
import shutil
import sys
import tempfile
import tomllib
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import indexkit
import textkit
from indexkit import clean, index, spoken, thing_line

FALSE_FRIENDS = """the share 0.0512345678 of version 1.2.3
at 2026-01-02 03:04:05 or 2026-01-02T03:04:05Z on 127.0.0.1:80
commit dd8730134abcdd8730134abcdd8730134abcdd87 and SHA1 of it
01.02.2026 12:30, 01.02.26 12:30, 01-02-2026 10:20:30, 2026-01-02 03-04-05 and backup-2026-01-02-03-04-05
2026-01-02 1234 5678, 2026/01/02 123 4567, mode 0644 0755 and 0.05 123 4567
step (01) 1200 rows, mode (0755) 1234 files, range (0-10) 12345, (100) 123456 and (2026-01-02) 1234567 rows
12,345,678 rows, 1234567890 bytes, port 18050, #1234, +12 lines
tools/lake/text/clean.py and @someone and a@b

one
words
alone"""
SHORT = """#!/bin/sh
[ "$1" != version ] || exec "%s" version
head -n %d | "%s" "$@"
"""


def setUpModule():
    textkit.need_gitleaks()


class Clean(unittest.TestCase):
    def one(self, *lines):
        return clean.clean(textkit.GITLEAKS, ["\n".join(lines).encode("utf-8")])[0].decode("utf-8")

    def program(self, text):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        path = pathlib.Path(folder.name) / "gitleaks"
        path.write_text(text, encoding="ascii")
        path.chmod(0o700)
        return str(path)

    def rules(self, text):
        path = self.program(text)
        self.addCleanup(setattr, clean, "RULES", clean.RULES)
        clean.RULES = path

    def refuses(self, program):
        with self.assertRaises(clean.Unclean):
            clean.clean(program, [b"some words", b"other words"])

    def test_every_planted_value_goes_and_the_words_around_it_stay(self):
        names = list(textkit.PLANTED)
        texts = ["\n".join(["words before", *textkit.PLANTED[name], "words after"]).encode("utf-8") for name in names]
        for name, text in zip(names, clean.clean(textkit.GITLEAKS, texts)):
            with self.subTest(name):
                lines = text.decode("utf-8").split("\n")
                self.assertEqual((lines[0], lines[-1]), ("words before", "words after"))
                self.assertGreaterEqual(len(lines), 3)
                self.assertTrue(all(line.startswith("[removed: ") for line in lines[1:-1]), lines[1:-1])

    def test_a_line_that_asks_to_be_allowed_is_cleaned(self):
        text = self.one("before", "x " + textkit.SERVICE + " gitleaks" + ":allow", "after")
        self.assertEqual(text, "before\n[removed: github-pat]\nafter")

    def test_a_batch_without_the_made_up_tokens_in_the_report_is_refused(self):
        self.refuses("/invented/no/gitleaks")
        self.refuses(self.program("#!/bin/sh\nexit 7\n"))
        self.refuses(self.program("#!/bin/sh\necho '[]'\nexit 7\n"))
        self.refuses(self.program(SHORT % (textkit.GITLEAKS, 3, textkit.GITLEAKS)))
        self.assertEqual(clean.clean(self.program(SHORT % (textkit.GITLEAKS, 99, textkit.GITLEAKS)), [b"words"]), [b"words"])

    def test_empty_rules_are_refused(self):
        self.rules('title = "none"\n')
        self.refuses(textkit.GITLEAKS)

    def test_a_report_with_another_exit_code_is_refused(self):
        self.refuses(self.program('#!/bin/sh\n"%s" "$@"\nexit 1\n' % textkit.GITLEAKS))

    def test_the_rules_of_gitleaks_are_those_of_the_program_without_its_allowlists(self):
        own = re.search(rb'title = "gitleaks config"[\t\n\r -~]*', pathlib.Path(textkit.GITLEAKS).read_bytes())[0]
        rules = {rule.pop("id"): rule for rule in tomllib.loads(own.decode("ascii"))["rules"]}
        ours = tomllib.loads(clean.RULES.read_text(encoding="utf-8"))
        self.assertEqual(sorted(ours), ["rules", "title"])
        self.assertFalse([rule["id"] for rule in ours["rules"] if any("allow" in word for word in rule)])
        taken = {rule.pop("id"): rule for rule in ours["rules"]}
        for name, rule in rules.items():
            if name not in ("generic-api-key", "private-key") and "path" not in rule:
                self.assertEqual(taken.get(name), {word: rule[word] for word in rule if word not in ("description", "allowlists")}, name)

    def test_ordinary_technical_text_stays_byte_for_byte(self):
        self.assertEqual(self.one(FALSE_FRIENDS), FALSE_FRIENDS)

    def test_no_token_is_missed_where_gitleaks_cuts_a_long_text_without_empty_lines(self):
        lines = ["%s %s %s" % ("a" * 50, textkit.google_token(str(step)), "b" * (step % 7)) for step in range(6000)]
        self.assertEqual(self.one(*lines), "[removed: google-access-token]")

    def test_a_key_is_whole_wherever_the_text_is_cut_into_pieces(self):
        key = textkit.key_lines("edge")
        texts = []
        for step in range(130):
            before = ["%0100d words" % line for line in range(140 + step % 100)]
            texts.append("\n".join(["x" * (step * 7 % 100), *before, *key, "words after", *before]).encode("ascii"))
        for text in clean.clean(textkit.GITLEAKS, texts):
            self.assertFalse([line for line in key if line.encode("ascii") in text])
            self.assertEqual(text.count(b"[removed: "), 1)
            self.assertIn(b"words after", text)

    def test_a_find_never_reaches_into_the_next_text(self):
        words = "\n" + "words of one " * 20
        texts = [("say " + textkit.BEGIN + words).encode("ascii"), ("words of two\n" + textkit.END).encode("ascii")]
        first, second = clean.clean(textkit.GITLEAKS, texts)
        self.assertEqual(first, ("[removed: private-key]" + words).encode("ascii"))
        self.assertEqual(second, texts[1])

    def test_a_key_and_its_headers_are_one_find_also_where_an_empty_line_stands(self):
        texts = [("x" * 97 + "\n").encode("ascii") * count for count in range(1010, 1030)]
        key = "\n".join(textkit.PLANTED["short key behind headers"]).encode("ascii")
        for text in clean.clean(textkit.GITLEAKS, [text + key for text in texts]):
            self.assertFalse([line for line in textkit.key_lines("headers", 2) if line.encode("ascii") in text])

    def test_a_line_that_is_too_long_to_be_looked_at_whole_goes(self):
        most = clean.LINE_MOST
        self.assertEqual(self.one("before", "a " * (most // 2), "after").count("a "), most // 2)
        self.assertEqual(self.one("before", "a " * (most // 2) + "b", "after"), "before\n[removed: long-line]\nafter")


class Talk(indexkit.Talk):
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


class Rules(indexkit.Talk):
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


class Things(indexkit.Things):
    def test_no_secret_in_title_link_or_text_is_in_the_database(self):
        key = textkit.service_key("thing-key")
        mail = "invented.person@mail.example"
        bank = "BG11 ABCD 1234 5678 9012 34"
        secrets = [
            ("service-key", key, "secretkey"),
            ("mail", mail, "invented.person"),
            ("bank", bank, "BG11 ABCD"),
        ]
        lines = []
        for idx, (label, secret, needle) in enumerate(secrets):
            lines.append(thing_line(
                "amber-t-%d" % idx, title="titlebefore%d %s" % (idx, secret),
                text="titlebody%d" % idx, link="https://example.invalid/item/%d" % idx))
            lines.append(thing_line(
                "amber-l-%d" % idx, title="linktitle%d" % idx,
                text="linkbody%d" % idx, link="https://example.invalid/" + secret.replace(" ", "-")))
            lines.append(thing_line(
                "amber-p-%d" % idx, title="pathtitle%d" % idx,
                text="pathbody%d" % idx, link="/invented/my notes/%s/one.md:7" % secret))
            lines.append(thing_line(
                "amber-b-%d" % idx, title="bodytitle%d" % idx,
                text="bodybefore%d\n%s\nbodyafter%d" % (idx, secret, idx),
                link="https://example.invalid/body/%d" % idx))
        lines.append(thing_line(
            "amber-pem", title="pemtitle",
            text="pembefore\n" + "\n".join([textkit.BEGIN, *textkit.KEY, textkit.END]) + "\npemafter"))
        lines.append(thing_line(
            "amber-link-mail", title="mailinktitle", text="mailinkbody",
            link="https://example.invalid/" + mail))
        self.put("one.things.jsonl", "".join(lines))
        self.good()
        for value in (key, mail, "invented.person", bank, "BG11 ABCD", "BG11ABCD", "BG11-ABCD", *textkit.KEY):
            self.assertFalse(self.stored(value), value)
        for idx in range(len(secrets)):
            self.assertEqual(self.hits("titlebody%d" % idx), 1)
            self.assertEqual(self.hits("linkbody%d" % idx), 1)
            self.assertEqual(self.hits("bodybefore%d" % idx), 1)
            self.assertEqual(self.hits("bodyafter%d" % idx), 1)
        self.assertEqual(self.hits("pembefore"), 1)
        self.assertEqual(self.hits("pemafter"), 1)
        with self.db() as database:
            row = database.execute("SELECT title, link FROM things WHERE id = 'amber-link-mail'").fetchone()
            for idx in range(len(secrets)):
                link_val = database.execute("SELECT link FROM things WHERE id = ?", ("amber-l-%d" % idx,)).fetchone()[0]
                self.assertTrue(link_val.startswith("[removed: "), (idx, link_val))
                path_val = database.execute("SELECT link FROM things WHERE id = ?", ("amber-p-%d" % idx,)).fetchone()[0]
                self.assertTrue(path_val.startswith("[removed: "), (idx, path_val))
        self.assertEqual(row, ("mailinktitle", "[removed: mail-address]"))

    def test_two_adjacent_fields_with_the_same_rule_do_not_shift(self):
        self.put("one.things.jsonl", thing_line(
            "amber-1", title="ask invented.person@mail.example",
            link="https://example.invalid/other.person@mail.example",
            text="uniquebodyword stays whole"))
        self.good()
        self.assertFalse(self.stored("invented.person"))
        self.assertFalse(self.stored("other.person"))
        with self.db() as database:
            title, link = database.execute("SELECT title, link FROM things WHERE id = 'amber-1'").fetchone()
        self.assertEqual((title, link), ("[removed: mail-address]", "[removed: mail-address]"))
        self.assertEqual(self.hits("uniquebodyword"), 1)

    def test_private_key_without_end_does_not_span_between_things(self):
        first, second = clean.clean(textkit.GITLEAKS, [textkit.BEGIN.encode("ascii"), b"supercalifragilistic"])
        self.assertEqual((first, second), (b"[removed: private-key]", b"supercalifragilistic"))
        self.put("one.things.jsonl",
                 thing_line("t0", title="note " + textkit.BEGIN, text="mention " + textkit.BEGIN) +
                 thing_line("t1", title="supercalifragilistic", text="supercalifragilistic"))
        self.good()
        with self.db() as database:
            rows = database.execute("SELECT id, title FROM things ORDER BY id").fetchall()
            passages = database.execute("SELECT text FROM passages ORDER BY rowid").fetchall()
        self.assertEqual(rows, [("t0", "[removed: private-key]"), ("t1", "supercalifragilistic")])
        self.assertEqual(passages, [("[removed: private-key]\n[removed: private-key]",), ("supercalifragilistic\nsupercalifragilistic",)])

    def test_literal_wall_char_does_not_hide_private_key_body(self):
        short_key = textkit.key_lines("wallleak", 2)
        with_end = "\n".join([textkit.BEGIN, "some note", "\ue000", *short_key, textkit.END])
        no_end = "\n".join([textkit.BEGIN, "Proc-Type: 4,ENCRYPTED", "\ue000", *short_key])
        inline_wall = "before " + textkit.BEGIN + " a\ue000b " + textkit.END + " after"
        plain = "keep\ue000literal"
        cleaned = [part.decode("utf-8") for part in clean.clean(
            textkit.GITLEAKS, [item.encode("utf-8") for item in (with_end, no_end, inline_wall, plain)])]
        for line in short_key:
            self.assertNotIn(line, cleaned[0])
            self.assertNotIn(line, cleaned[1])
        self.assertEqual(cleaned[0], "[removed: private-key]")
        self.assertEqual(cleaned[1], "[removed: private-key]")
        self.assertEqual(cleaned[2], "[removed: private-key]")
        self.assertEqual(cleaned[3], plain)
        self.put("wall.things.jsonl", thing_line("amber-wall", title="wall title", text="beforewall\n" + with_end + "\nafterwall"))
        self.good()
        for line in short_key:
            self.assertFalse(self.stored(line), line)
        self.assertEqual(self.hits("beforewall"), 1)
        self.assertEqual(self.hits("afterwall"), 1)

    def test_about_json_path_is_cleaned_before_storage(self):
        mail = "invented.person@mail.example"
        bank = "BG11ABCD12345678901234"
        key = textkit.service_key("feedpath")
        self.about("feed-mail", 1000, folder=self.things / mail)
        self.about("feed-bank", 2000, folder=self.things / bank)
        self.about("feed-key", 3000, folder=self.things / key)
        self.good()
        for value in (mail, "invented.person", bank, key):
            self.assertFalse(self.stored(value), value)
        with self.db() as database:
            rows = database.execute("SELECT name, path FROM feeds ORDER BY name").fetchall()
        self.assertEqual(len(rows), 3)
        for name, path in rows:
            self.assertTrue(path.startswith("[removed: "), (name, path))


if __name__ == "__main__":
    unittest.main()
