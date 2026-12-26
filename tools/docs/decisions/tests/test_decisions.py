"""Tests of tools/docs/decisions/decisions.py. Invented tables only; no network."""

import contextlib
import fcntl
import importlib.util
import io
import json
import os
import pathlib
import re
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("decisions", HERE.parent / "decisions.py")
decisions = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(decisions)

TWENTY = HERE / "twenty.md"
JAN_05 = 1767571200000
JAN_24 = 1769212800000
JAN_03 = 1767398400000
MAR_01 = 1772323200000
TWENTY_UNCERTAIN = [
    "  not certain, line 24: replaces nothing",
    "  not certain, line 45: Changes 4",
    "  not certain, line 46: Reverses the order in 7",
    "  not certain, line 47: Replaces 7 lamps of the street",
    "  not certain, line 48: Replaces 8, 9 and 10",
    "  not certain, line 49: replaces 11",
    "  not certain, line 50: Replaces 77",
]
TWENTY_TITLES = {
    "1": "The pond stays",
    "2": "Paint the shed green",
    "2a": "Use linseed oil | no varnish",
    "3": "Paint the shed blue",
    "4": "Two benches",
    "5": "Water at night",
    "6": "Mow once a week",
    "7": "No lamps",
    "8": "A gate of wood",
    "9": "Paths of gravel",
    "10": "Four apple trees",
    "11": "One cherry tree",
    "12": "Mow twice a week",
    "13": "Three benches",
    "14": "Lamps at the gate",
    "15": "Lamps everywhere",
    "16": "A gate of iron",
    "17": "No trees",
    "18": "A wall",
    "19": "A pump",
}
TWENTY_LINES = {
    "1": 15, "2": 16, "2a": 17, "3": 18, "4": 19, "5": 20, "6": 21, "7": 22, "8": 23, "9": 24, "10": 25, "11": 26,
    "12": 44, "13": 45, "14": 46, "15": 47, "16": 48, "17": 49, "18": 50, "19": 51,
}


def table(*effects):
    head = "| # | Decision | Effect |\n|---|---|---|\n"
    rows = ["| %d | Words %d | %s |\n" % (number, number, effect) for number, effect in enumerate(effects, 1)]
    return head + "".join(rows)


class Home(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.out = self.home / "out"
        self.config = self.home / "decisions.conf"
        self.source = self.home / "notes.md"
        self.use_file(TWENTY)

    def configure(self, text):
        self.config.write_text(text.replace("OUT", str(self.out)).replace("SOURCE", str(self.source)), encoding="utf-8")

    def use_file(self, path, project="garden"):
        self.configure("out OUT\ntable %s %s\n" % (project, path))

    def write_source(self, content):
        if isinstance(content, bytes):
            self.source.write_bytes(content)
        else:
            self.source.write_text(content, encoding="utf-8")
        self.use_file(self.source)

    def run_it(self, *more):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = decisions.main([str(self.config), *more])
        self.printed, self.err = out.getvalue(), err.getvalue()
        return code

    def good(self, *more):
        self.assertEqual(self.run_it(*more), 0, self.err)

    def things(self, project="garden"):
        path = self.out / project / "decisions.things.jsonl"
        return [json.loads(line) for line in path.read_text(encoding="utf-8").split("\n") if line]

    def by_number(self, project="garden"):
        prefix = project + "-D"
        return {thing["id"].removeprefix(prefix): thing for thing in self.things(project)}

    def about(self, project="garden"):
        return json.loads((self.out / project / "about.json").read_text(encoding="utf-8"))

    def uncertain(self):
        return [line for line in self.printed.splitlines() if line.startswith("  not certain,")]


class DecisionsTest(Home):
    def test_the_twenty_decisions(self):
        self.good()
        self.assertEqual(self.printed, "garden: 20 decisions, 3 replaced, 7 not certain, 1 files written\n")
        self.assertEqual(self.err, "")
        self.assertEqual(self.about()["source"], "decisions-garden")
        self.assertIs(type(self.about()["read_ms"]), int)
        found = self.by_number()
        self.assertEqual(list(found), list(TWENTY_LINES))
        owners = {"2", "2a", "3", "8", "12", "13", "14", "16"}
        replaced = {"1": "garden-D2", "2": "garden-D3", "5": "garden-D19"}
        path = os.path.abspath(str(TWENTY))
        for number, thing in found.items():
            with self.subTest(number=number):
                self.assertEqual(thing["id"], "garden-D" + number)
                self.assertEqual(thing["kind"], "decision")
                self.assertEqual(thing["project"], "garden")
                self.assertEqual(thing["title"], TWENTY_TITLES[number])
                self.assertEqual(thing["author"], "owner" if number in owners else "agent")
                self.assertEqual(thing["time_ms"], JAN_05 if TWENTY_LINES[number] < 40 else JAN_24)
                self.assertEqual(thing["link"], "%s:%d" % (path, TWENTY_LINES[number]))
                self.assertEqual(thing["state"], "replaced" if number in replaced else "current")
                self.assertEqual(thing.get("replaced_by"), replaced.get(number))
        self.assertEqual(
            found["2a"]["text"],
            "#: 2a\nDecision: Use `linseed` oil | no varnish\nBy: Owner, 5 January\nWhy: See [the note](notes/oil.md)",
        )
        self.assertEqual(found["6"]["text"], "#: 6\nDecision: Mow once a week\nBy: Lead\nWhy: \nchanged by garden-D12")

    def test_a_chain_names_each_next_one(self):
        self.write_source(table("", "Replaces 1.", "Replaces 2."))
        self.good()
        found = self.by_number()
        self.assertEqual([(found[n]["state"], found[n].get("replaced_by")) for n in ("1", "2", "3")],
                         [("replaced", "garden-D2"), ("replaced", "garden-D3"), ("current", None)])

    def test_r2_a_circle_of_replacements_is_refused(self):
        cases = [
            (table("Replaces 2.", "Replaces 1."), "line 4: decision 2 cannot replace 1, it would come after itself"),
            (table("Replaces 3", "Replaces 1", "Replaces 2"), "line 5: decision 3 cannot replace 2, it would come after itself"),
            (table("Replaces 1"), "line 3: decision 1 cannot replace 1, it would come after itself"),
            (table("Replaces 3", "Replaces 1", "Replaces 1"), "line 5: decision 3 cannot replace 1, it would come after itself"),
        ]
        for text, message in cases:
            with self.subTest(message=message):
                self.write_source(text)
                self.assertEqual(self.run_it(), 4)
                self.assertFalse((self.out / "garden").exists())
                self.assertEqual(self.err, "decisions: garden: %s\n" % message)

    def test_an_uncertain_word_changes_nothing(self):
        self.write_source(table(
            "",
            "Reverses the order in 1",
            "Replaces 1 of the two lamps",
            "It replaces 1",
            "Changes 1",
            "Replaces 1, 2",
            "Replaces 99",
            "Replaces 1, but only in winter",
            "Replaces 1: only the lamps",
            "Rejected: replaces 1",
            "Not so, replaces 1",
        ))
        self.good()
        self.assertEqual(self.printed, "garden: 11 decisions, 0 replaced, 10 not certain, 1 files written\n")
        for thing in self.things():
            self.assertEqual((thing["state"], thing.get("replaced_by")), ("current", None))
        self.good("--dry")
        self.assertTrue(self.printed.startswith("garden: 11 decisions, 0 replaced, 10 not certain, 0 files written\n"))
        self.assertEqual(self.uncertain(), [
            "  not certain, line 4: Reverses the order in 1",
            "  not certain, line 5: Replaces 1 of the two lamps",
            "  not certain, line 6: replaces 1",
            "  not certain, line 7: Changes 1",
            "  not certain, line 8: Replaces 1, 2",
            "  not certain, line 9: Replaces 99",
            "  not certain, line 10: Replaces 1, but only in winter",
            "  not certain, line 11: Replaces 1: only the lamps",
            "  not certain, line 12: replaces 1",
            "  not certain, line 13: replaces 1",
        ])

    def test_the_words_that_count(self):
        words = "**Reverses 1**; replaces 2. REPLACES 3. It is new (replaces 4) and Lead: replaces 5"
        self.write_source(table("", "", "", "", "", words, "x"))
        self.good()
        found = self.by_number()
        self.assertEqual([found[n].get("replaced_by") for n in ("1", "2", "3", "4", "5", "6", "7")],
                         ["garden-D6", "garden-D6", "garden-D6", "garden-D6", None, None, None])
        self.assertEqual(self.printed, "garden: 7 decisions, 4 replaced, 1 not certain, 1 files written\n")
        self.good("--dry")
        self.assertEqual(self.uncertain(), ["  not certain, line 8: replaces 5"])

    def test_the_later_of_two_counts(self):
        self.write_source(table("", "Replaces 1", "Replaces 1"))
        self.good()
        found = self.by_number()
        self.assertEqual((found["1"]["state"], found["1"]["replaced_by"]), ("replaced", "garden-D3"))
        self.assertEqual((found["2"]["state"], found["2"].get("replaced_by")), ("current", None))
        self.good("--dry")
        self.assertEqual(self.printed.splitlines(), [
            "garden: 3 decisions, 1 replaced, 0 not certain, 0 files written",
            "  1  replaced by 3  Words 1",
            "  2  current  Words 2",
            "  3  current; replaces 1  Words 3",
        ])
        self.write_source(table("", "Replaces 1.", "Replaces 2.", "Replaces 1."))
        self.good("--dry")
        self.assertEqual(self.printed.splitlines(), [
            "garden: 4 decisions, 2 replaced, 0 not certain, 0 files written",
            "  1  replaced by 4  Words 1",
            "  2  replaced by 3  Words 2",
            "  3  current; replaces 2  Words 3",
            "  4  current; replaces 1  Words 4",
        ])
        self.write_source(table("", "Replaces 1. Replaces 1."))
        self.good("--dry")
        self.assertEqual(self.printed.splitlines(), [
            "garden: 2 decisions, 1 replaced, 0 not certain, 0 files written",
            "  1  replaced by 2  Words 1",
            "  2  current; replaces 1  Words 2",
        ])

    def test_changes_from_one_row_are_listed_once(self):
        cases = [
            table("", "Changes 1 for a only. Changes 1 for b only."),
            "| # | Decision | Effect |\n|---|---|---|\n| 1 | Words 1 | |\n| 2 | Changes 1 for a only. | Changes 1 for b only. |\n",
        ]
        for text in cases:
            with self.subTest(text=text):
                self.write_source(text)
                self.good()
                self.assertEqual(self.by_number()["1"]["text"], "#: 1\nDecision: Words 1\nEffect: \nchanged by garden-D2")

    def test_a_number_twice_is_a_fault(self):
        self.write_source(table("", "") + "\n" + table(""))
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err, "decisions: garden: number 1 stands in line 3 and in line 8\n")

    def test_damaged_rows_are_named(self):
        cases = [
            ("| # | Decision | Effect |\n|---|---|---|\n| J1 | Words | x |\n", "line 3 has no number in its first cell"),
            ("| # | Decision | Effect |\n|---|---|---|\n| 1 | Words | a | b |\n",
             "line 3 has more cells than its table has columns"),
        ]
        for text, message in cases:
            with self.subTest(message=message):
                self.write_source(text)
                self.assertEqual(self.run_it(), 4)
                self.assertEqual(self.err, "decisions: garden: %s\n" % message)

    def test_other_tables_are_left_alone(self):
        self.good()
        found = self.by_number()
        self.assertNotIn("90", found)
        self.assertNotIn("91", found)
        self.write_source("| # | Question |\n|---|---|\n| 1 | Words |\n")
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err, "decisions: garden: the file has no table of decisions\n")

    def test_the_day(self):
        self.assertEqual(decisions.day_of("in 2026-13-01 and 2026-02-29, then 2026-03-01"), MAR_01)
        self.assertEqual(decisions.day_of("1970-01-01"), 0)
        for text in ("31 April 2026", "124 May 2026", "1969-12-31", "12026-01-01", "24 December", "2026-01-02-03"):
            with self.subTest(text=text):
                self.assertIsNone(decisions.day_of(text))
        self.write_source("Begun on 3 January 2026.\n\n" + table(""))
        self.good()
        self.assertEqual(self.by_number()["1"]["time_ms"], JAN_03)
        self.write_source(table(""))
        self.good()
        self.assertNotIn("time_ms", self.by_number()["1"])

    def test_a_cell_is_read_right(self):
        self.assertEqual(decisions.plain("a **b** `c` ~~d~~ *e* 2 * 3 a*b [f](g) h_i_j"), "a b c d e 2 * 3 a*b f h_i_j")
        self.write_source("| # | Decision |\n|---|---|\n| 1 | a%s |\n" % ("Ж" * 200))
        self.good()
        title = self.by_number()["1"]["title"]
        self.assertEqual(len(title.encode("utf-8")), 199)
        self.assertEqual(title, "a" + "Ж" * 99)
        self.write_source("| # | Decision |\n|---|---|\n| 1 | |\n")
        self.good()
        self.assertEqual(self.by_number()["1"]["title"], "(no words)")
        base = TWENTY.read_text(encoding="utf-8")
        self.write_source(base)
        self.good()
        plain_things = [(thing["link"].rsplit(":", 1)[1], thing["text"]) for thing in self.things()]
        self.write_source(b"\xef\xbb\xbf" + base.replace("\n", "\r\n").encode("utf-8"))
        self.good()
        marked_things = [(thing["link"].rsplit(":", 1)[1], thing["text"]) for thing in self.things()]
        self.assertEqual(marked_things, plain_things)
        self.write_source(b"\xef\xbb\xbf" + table("").replace("\n", "\r\n").encode("utf-8"))
        self.good()
        self.assertEqual(self.by_number()["1"]["title"], "Words 1")

    def test_a_second_run_writes_no_thing(self):
        self.good()
        self.assertTrue(self.printed.endswith("1 files written\n"))
        path = self.out / "garden" / "decisions.things.jsonl"
        before = (path.stat().st_ino, path.stat().st_mtime_ns)
        self.good()
        self.assertTrue(self.printed.endswith("0 files written\n"))
        self.assertEqual((path.stat().st_ino, path.stat().st_mtime_ns), before)

    def test_a_fault_keeps_what_was_stored(self):
        self.write_source(table(""))
        self.good()
        things_path = self.out / "garden" / "decisions.things.jsonl"
        about_path = self.out / "garden" / "about.json"
        before = (things_path.read_bytes(), about_path.read_bytes())
        self.write_source(table("Replaces 2.", "Replaces 1."))
        self.assertEqual(self.run_it(), 4)
        self.assertEqual((things_path.read_bytes(), about_path.read_bytes()), before)

    def test_dry_writes_nothing(self):
        self.good("--dry")
        self.assertFalse(self.out.exists())
        lines = self.printed.splitlines()
        self.assertEqual(lines[:3], [
            "garden: 20 decisions, 3 replaced, 7 not certain, 0 files written",
            "  1  replaced by 2  The pond stays",
            "  2  replaced by 3; replaces 1  Paint the shed green",
        ])
        self.assertEqual(self.uncertain(), TWENTY_UNCERTAIN)
        self.assertEqual(lines[-1], "  not certain, line 50: Replaces 77")

    def test_the_limit_of_a_file(self):
        base = table("").encode("utf-8")
        exact = base + b"x" * (1000000 - len(base))
        self.write_source(exact)
        self.good()
        self.write_source(exact + b"x")
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err, "decisions: garden: the file has more than 1000000 bytes\n")
        self.write_source(exact + "Ж".encode("utf-8"))
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err, "decisions: garden: the file has more than 1000000 bytes\n")
        self.write_source(b"\xff")
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err, "decisions: garden: the file cannot be read\n")

    def test_a_bad_file_does_not_stop_the_other(self):
        missing = self.home / "missing.md"
        self.configure("out OUT\ntable missing %s\ntable garden %s\n" % (missing, TWENTY))
        self.assertEqual(self.run_it(), 4)
        self.assertEqual(self.err.count("\n"), 1)
        self.assertTrue(self.err.startswith("decisions: missing: "))
        self.assertNotIn(str(missing), self.err)
        self.assertEqual(self.printed, "garden: 20 decisions, 3 replaced, 7 not certain, 1 files written\n")
        self.assertEqual(len(self.things("garden")), 20)

    def test_wrong_configurations(self):
        long_path = "/" + "a" * 280
        cases = [
            ("out OUT\n", None),
            ("table garden SOURCE\n", None),
            ("out OUT\ntable garden SOURCE\ntable garden SOURCE\n", 3),
            ("out OUT\ntable lock SOURCE\n", 2),
            ("out OUT\n\n# comment\ntable .a SOURCE\n", 4),
            ("out OUT\ntable garden %s\n" % long_path, 2),
        ]
        for text, line in cases:
            with self.subTest(text=text):
                self.configure(text)
                self.assertEqual(self.run_it(), 2)
                self.assertEqual(re.findall(r"line ([0-9]+) is wrong", self.err), [str(line)] if line else [])
                self.assertFalse(self.out.exists())
        with contextlib.redirect_stderr(io.StringIO()):
            for arguments in ([], ["a", "--bad"], ["a", "--dry", "b"]):
                self.assertEqual(decisions.main(arguments), 1)

    def test_the_folder_is_private_and_only_one_run_works(self):
        self.good()
        modes = {path.name: path.stat().st_mode & 0o777 for path in (self.out, *self.out.rglob("*"))}
        self.assertEqual(modes, {
            "out": 0o700, "lock": 0o600, "garden": 0o700, "about.json": 0o600, "decisions.things.jsonl": 0o600,
        })
        os.chmod(self.out, 0o755)
        self.assertEqual(self.run_it(), 3)
        os.chmod(self.out, 0o700)
        with open(self.out / "lock", "ab") as lock:
            fcntl.flock(lock, fcntl.LOCK_SH)
            self.assertEqual(self.run_it(), 7)


if __name__ == "__main__":
    unittest.main()
