#!/usr/bin/env python3
"""What buildhand reads in the files of a tree: the form of package files."""

import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent))

import reading  # noqa: E402

RULES = {"c_test": {"name", "srcs", "deps"}, "c_library": {"name", "srcs"}}
LOAD = 'load("@gate//rules:c.bzl", "c_library", "c_test")\n'


def package(text):
    return reading.Package(text, "@gate//rules:c.bzl", RULES)


class PackageTest(unittest.TestCase):
    def test_the_listed_form_is_read(self):
        text = f'{LOAD}# words\nDEPS = [":a"] + ["//b:b"]\nMORE = DEPS + [":c"]\nc_library(name = "a", srcs = glob(["src/*.c"]) + ["b" + ".c"])\nc_test(name = "x", srcs = ["x.c"], deps = MORE)\nc_test()\n'
        self.assertEqual(package(text).calls, [("c_library", {"name": "a", "srcs": ["glob src/*.c", "b.c"]}), ("c_test", {"name": "x", "srcs": ["x.c"], "deps": [":a", "//b:b", ":c"]}), ("c_test", {})])
        self.assertEqual(package("").calls, [])

    def unlisted(self, text, words):
        with self.assertRaises(reading.Unknown, msg=text) as found:
            package(LOAD + text)
        self.assertIn(words, str(found.exception), text)

    def test_every_other_statement_is_unknown(self):
        for text, words in (("def rule(): pass\n", "FunctionDef"), ("if True:\n    A = 1\n", "If"), ('"words"\n', "Expr"), ("A += 1\n", "AugAssign"), ("import os\n", "Import"), ("a.b()\n", "Expr"),
                            ('other(name = "x")\n', "line 2: other"), ("glob(['a'])\n", "line 2: glob"), ("A = B = 1\n", "this meaning of a name"), ("A, B = [1, 2]\n", "this meaning of a name"), ("A = 1\nA = 2\n", "line 3: this meaning of A"),
                            ("c_test = 1\n", "this meaning of c_test"), ("load = 1\n", "this meaning of load"), ("glob = 1\n", "this meaning of glob"), ("c_test(\n", "it cannot be read")):
            self.unlisted(text, words)

    def test_every_other_value_is_unknown(self):
        for value, words in (("lambda: 1", "Lambda"), ("[a for a in []]", "ListComp"), ("1 if True else 2", "IfExp"), ("{}", "Dict"), ("None", "Constant"), ("1.5", "Constant"), ("b'a'", "Constant"), ("(1, 2)", "Tuple"), ("-1", "UnaryOp"),
                             ("OTHER", "OTHER"), ("[1] * 2", "BinOp"), ("[1] - [2]", "BinOp"), ("[1] + 'a'", "BinOp"), ("1 + 1", "BinOp"), ("'a'.b()", "Call"), ("other()", "Call"), ("other(['a'])", "Call"), ("glob('a')", "Call"), ("glob([1])", "Call"), ("glob(['a'], ['b'])", "Call"),
                             ("glob(['a'], deep = 1)", "Call"), ("[*['a']]", "Starred"), ("f'a'", "JoinedStr")):
            self.unlisted(f"A = {value}\n", f"line 2: {words}")
            self.unlisted(f"c_test(name = {value})\n", f"line 2: {words}")

    def test_a_rule_takes_its_own_words_only(self):
        for text, words in (("c_test(deep = True)\n", "deep of c_test"), ("c_library(deps = [])\n", "deps of c_library"), ("c_test('a')\n", "a value without a name in c_test"), ("c_test(**{})\n", "an open list of c_test")):
            self.unlisted(text, words)

    def test_only_the_rules_are_loaded(self):
        for words in ('"//lib:own.bzl", "c_test"', '"@gate//rules:c.bzl", "c_run"', '"@gate//rules:c.bzl", other = "c_test"', "", '"@gate//rules:c.bzl", 1', '"@gate//rules:c.bzl", ["c_test"]'):
            self.unlisted(f"load({words})\n", "what it loads")
        with self.assertRaisesRegex(reading.Unknown, "line 1: c_test"):
            package("c_test()\n")

    def test_only_plain_signs_are_read(self):
        for sign in ("\\", "\t", "\r", "\u00e4", "\x7f", "\x0c"):
            self.unlisted(f'A = "{sign}"\n', "signs that are not on the list")
        self.unlisted(f"A = {'[' * 5000}\n", "it cannot be read")
        self.unlisted(f"A = {' + '.join(['[]'] * 5000)}\n", "it cannot be read")


if __name__ == "__main__":
    unittest.main()
