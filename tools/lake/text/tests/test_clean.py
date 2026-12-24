import pathlib
import re
import sys
import tempfile
import tomllib
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import textkit

clean = textkit.load("clean")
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


if __name__ == "__main__":
    unittest.main()
