#!/usr/bin/env python3
"""buildhand with an invented project: the checks, the rules of the build, and the tests that are gone."""

import json
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from kit import CHECK, GAP, GREEN, Kit, RECIPE, ZEROS  # noqa: E402


class JudgesTest(Kit):
    def test_the_checks_stand_in_the_answer(self):
        rows = (("exit 0\n", "green", "not-proven"), ("echo first\necho base/code.c: too long\nexit 1\n", "red", "red"), ("echo no tool\nexit 2\n", "did-not-run", "not-proven"),
                (None, "did-not-run", "not-proven"))
        for script, said, verdict in rows:
            answer = self.ask(self.tree({"base/code.c": "2", "check.sh": script}), against=self.tree({"check.sh": script}).ljust(64, "0"))
            self.assertEqual((answer["verdict"], answer["checks"], answer["rows"][-1].split(" ")[:2]), (verdict, "1", ["check", said]))
            if said == "green":
                self.good(answer)
            if said == "red":
                self.assertEqual(answer["rows"][:2], ["red 3 small:check:names", "says base/code.c: too long"])
        for script, words in (("echo OSError: No space left on device\nexit 1\n", "check names: the machine failed: No space left on device"), ("kill -9 $$\n", "check names: ended by signal 9")):
            self.fault(self.ask(self.tree({"base/code.c": "2", "check.sh": script}), against=self.tree({"check.sh": script}).ljust(64, "0")), words)
        for said in ("1 Cannot connect to the Docker daemon", "0 fine", "3 hand\texit\t0"):
            (self.room / "no-checks").write_text(said, encoding="utf-8")
            self.fault(self.ask(self.tree({"base/code.c": "2"})), "check names ended with half an answer")
        (self.room / "no-checks").unlink()
        answer = self.ask(self.tree({"base/code.c": "2"}), part="2 of 2", targets="pack:user")
        self.assertEqual((answer["checks"], answer["not covered"]), ("0", f"{GAP}; the checks run with part 1; this is part 2 of 2 and says nothing about the others"))
        for use in ("land", "look"):
            answer = self.ask(self.tree({}), "pack:base pack:far pack:user", against=ZEROS, use=use)
            self.assertEqual((answer["verdict"], answer["code"], answer["rows"][-1].split(" ")[:2]), ("not-proven", 3, ["check", "did-not-run"]))
            self.assertIn("check names: the question names no main line, whose programs would judge", answer["not covered"])
        self.recipe("small", RECIPE)
        answer = self.ask(self.tree({"base/code.c": "2"}))
        self.assertEqual((answer["verdict"], answer["not covered"]), ("not-proven", f"{GAP}; this project has no checks"))
        self.recipe("small", RECIPE + CHECK * 65)
        self.fault(self.ask(self.tree({"base/code.c": "2"})), "more than 64 checks")

    def test_a_check_has_the_version_of_its_own_files(self):
        version = [self.ask(self.tree({**check, "base/code.c": code}), against=self.tree(check).ljust(64, "0"))["rows"][-1].split(" ")[5]
                   for code, check in (("2", {}), ("3", {}), ("2", {"check.sh": "true\n"}))]
        self.assertEqual((version[0] == version[1], version[0] == version[2]), (True, False))

    def test_a_check_of_the_main_line_judges_a_tree_that_made_its_own_harmless(self):
        against = self.tree({"check.sh": 'grep -q 1 base/code.c || { echo "base/code.c: wrong"; exit 1; }\n'}).ljust(64, "0")
        for changes, verdict, said in (({"base/code.c": "2"}, "red", "red"), ({}, "not-proven", "green")):
            answer = self.ask(self.tree({**changes, "check.sh": "exit 0\n", "user/code.c": "2"}), "pack:base pack:far pack:user" if changes else "pack:far pack:user", against=against)
            self.assertEqual((answer["verdict"], answer["rows"][-1].split(" ")[1]), (verdict, said))
            self.assertIn("the tree changes check.sh, by which the checks judge", answer["not covered"])
        answer = self.ask(self.tree({"base/code.c": "2"}), against=self.tree({"check.sh": None}).ljust(64, "0"))
        self.assertIn("check names: its program is not in the main line", answer["not covered"])

    def test_the_main_line_that_judges_must_lie_there_as_it_is(self):
        tree = self.tree({"base/code.c": "2"})
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"echo 'exit 0 ' > {self.room}/home/boxes/1/judge/tree/check.sh\n{GREEN}"})), "the build changed files of the main line")
        self.good(self.look(tree))
        attributes = self.room / "home/boxes/1/judge/git/info/attributes"
        attributes.parent.mkdir(exist_ok=True)
        attributes.write_text("* text eol=crlf\n", encoding="utf-8")
        against = self.tree({"check.sh": "exit 0 # new\n"})
        self.fault(self.look(self.tree({"base/code.c": "2", "check.sh": "exit 0 # new\n"}), against=against.ljust(64, "0")), "check.sh does not lie here as the tree has it")

    def test_a_tree_that_changes_the_rules_of_the_build_is_not_proven(self):
        for use in ("land", "look"):
            answer = self.ask(self.tree({"rules": "2"}), "pack:base pack:far pack:user", use=use)
            self.assertEqual((answer["verdict"], answer["covered"]), ("not-proven", "0"))
            self.assertIn("the tree changes rules, by which everything is built, so nothing was built", answer["not covered"])
        self.assertFalse((self.room / "calls").exists())

    def test_package_files_may_call_only_the_listed_rules(self):
        self.recipe("small", RECIPE + CHECK + "calls RULES @gate//rules:c.bzl\nrule RULES c_test name srcs\nrule OTHER c_run name\n")
        right = 'load("@gate//rules:c.bzl", "c_test")\nc_test(name = "x", srcs = glob(["*.c"]))\n'
        for text in (right, ""):
            self.good(self.ask(self.tree({"base/code.c": "2", "base/RULES": text})))
        before = len(self.calls("run"))
        for path in ("base/RULES", "RULES", "far/deep/RULES"):
            for text, words in ((f'{right}other(name = "x")\n', "line 3: other"), (right.replace("srcs", "deep"), "line 2: deep of c_test"), (right.replace("c_test", "c_run"), "line 1: what it loads"), ("c_test(\n", "it cannot be read")):
                tree = self.tree({"base/code.c": "2", path: text})
                for against, use in ((self.base, "land"), (self.base, "look"), (self.tree({path: text}), "land")):
                    names = "pack:base pack:far pack:user" if path.startswith("far") and against == self.base else "pack:base pack:user"
                    answer = self.ask(tree, names, against=against.ljust(64, "0"), use=use)
                    self.assertEqual((answer["verdict"], answer["covered"], answer["reds"]), ("not-proven", "0", "0"), text)
                    self.assertIn(f"package files may call only the listed rules, so nothing was built: {path}, {words}", answer["not covered"])
        self.assertEqual(len(self.calls("run")), before)

    def test_a_check_that_ran_out_of_memory_runs_again_alone_with_more(self):
        needs = self.room / "needs"
        for more, limit in (("", 900000), ("most names 0.0005\n", 500000), ("most names 5\nmost others 0.0001\n", 900000)):
            self.recipe("small", RECIPE + CHECK.replace("\n", " first\n") + CHECK.replace("names", "others") + more)
            for enough in (True, False):
                before = len(self.calls("run")) if (self.room / "calls").exists() else 0
                needs.write_text(f"first --memory={limit if enough else 1}", encoding="utf-8")
                answer = self.ask(self.programs(one=self.FINE), memory="900000")
                rows = [words for words in self.calls("run")[before:] if "/hand/check.py" in words]
                self.assertEqual(sorted(next(word for word in words if word.startswith("--memory=")) for words in rows), sorted(["--memory=75000"] * 2 + [f"--memory={limit}"]))
                self.assertFalse(any("/work/out" in word for words in rows for word in words))
                self.assertEqual((self.boxes(), list(self.room.glob("volume-*"))), ([], []))
                if enough:
                    self.assertEqual(self.good(answer, f"check names ran again alone with {limit} bytes of memory")["checks"], "2")
                else:
                    self.fault(answer, f"check names: the memory of the box ran out, it had {limit} bytes")
                said = [json.loads(line) for line in (self.room / "calls").read_text(encoding="utf-8").splitlines()]
                again = max(place for place, words in enumerate(said) if f"--memory={limit}" in words)
                build, held = [place for place, words in enumerate(said) if words[:2] == ["run", "-d"]][-2:]
                self.assertIn(["rm", said[build][said[build].index("--name") + 1]], [[words[0], words[-1]] for words in said[held:again]])
                self.assertEqual([[word for word in said[place] if word.startswith(("--memory=", "buildhand-memory="))] for place in (build, held)],
                                 [["buildhand-memory=900000", "--memory=600000"], ["buildhand-memory=900000", "--memory=67108864"]])
                self.assertEqual(said[held][-2], "sleep")
        program, last = (next(place for place, words in enumerate(self.calls("run")) if word in words) for word in ("/hand/program.py", f"--memory={limit}"))
        self.assertLess(program, last)


if __name__ == "__main__":
    unittest.main()
