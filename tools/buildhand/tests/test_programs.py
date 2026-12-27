#!/usr/bin/env python3
"""buildhand with an invented project: the programs of the tree, each in a box of its own."""

import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from kit import CHECK, GAP, GREEN, Kit, RECIPE, ZEROS  # noqa: E402


class ProgramsTest(Kit):
    def test_each_program_has_a_box_of_its_own_that_changes_nothing(self):
        leaves = self.FINE.replace("pass", "import os, pathlib; place = pathlib.Path(os.environ['HELD'], 'left'); self.assertFalse(place.exists()); place.touch()")
        self.good(self.ask(self.programs(one=leaves, two=leaves)))
        rows = [words for words in self.calls("run") if "/hand/program.py" in words]
        self.assertEqual((len(rows), len({words[words.index("--name") + 1] for words in rows}), self.boxes()), (2, 2, []))
        for words in rows:
            self.assertTrue(all(words[place + 1].endswith(":ro") for place, word in enumerate(words) if word == "-v"))
            self.assertIn(f"{self.builds()[0][3]}:/work/out:ro", words)
            for flag, value in (("--network", "none"), ("--cap-drop", "ALL"), ("--security-opt", "no-new-privileges"), ("--cpus", "1"), ("--pids-limit", "8192")):
                self.assertEqual(words[words.index(flag) + 1], value)
            self.assertIn("--read-only", words)

    def test_a_program_speaks_only_about_itself(self):
        tells = self.FINE.replace("pass", "import os; open(f'/proc/{os.getppid()}/fd/1', 'w').write('WORDS')")
        for words, said in (("hand\\tran\\tpack:user\\n", "one said a word that nobody knows: ran"), ("hand\\tend\\n", "one ended with half an answer"), ("hand\\tcode\\t0\\n", "")):
            answer = self.ask(self.programs(one=tells.replace("WORDS", words)))
            self.fault(answer, said) if said else self.good(answer)
        answer = self.ask(self.programs(one=tells.replace("WORDS", "hand\\tred\\tpack:user\\tno\\n"), two=self.FINE))
        self.assertEqual((answer["verdict"], answer["rows"][:2]), ("red", ["red 3 one pack:user", "says release: no"]))

    def test_a_program_that_ends_with_half_an_answer_is_a_machine_fault(self):
        tree = self.programs(one=self.FINE, two=self.FINE)
        for said in ("1 hand\tcount\t1\nhand\tend", "0 hand\tend", "0 hand\tcount\t1", "0 hand\tcount\t1\nhand\tend\nhand\tcount\t1", "125 "):
            (self.room / "no-programs").write_text(said, encoding="utf-8")
            self.fault(self.ask(tree), "one ended with half an answer")
        (self.room / "no-programs").write_text("0 hand\tcount\t1\nhand\tend", encoding="utf-8")
        self.good(self.ask(tree))

    def test_a_program_that_ran_out_of_time_runs_again_when_the_others_have_ended(self):
        times = self.room / "times"
        slow = self.FINE.replace("pass", f"import os; open({str(times)!r}, 'a').write('one '); os.write(os.open(f'/proc/{{os.getppid()}}/fd/1', 1), b'hand\\tlate\\nhand\\tred\\tx\\ttimeout\\n') if open({str(times)!r}).read().count('one') < LATE else 0")
        other = self.FINE.replace("pass", f"import time; time.sleep(1); open({str(times)!r}, 'a').write('two ')")
        for late, runs, verdict, ends in ((2, "one two one ", "not-proven", "2 times: time limit, good"), (3, "one two one one ", "not-proven", "3 times: time limit, time limit, good"),
                                          (9, "one two one one ", "red", "3 times: time limit, time limit, time limit")):
            times.unlink(missing_ok=True)
            answer = self.ask(self.programs(one=slow.replace("LATE", str(late)), two=other))
            self.assertEqual((answer["verdict"], times.read_text(encoding="utf-8"), answer["not covered"]), (verdict, runs, f"{GAP}; one ran {ends}"))
        times.unlink()
        tree = self.programs(stamp="same", one=slow.replace("LATE", "2"))
        self.assertIn("one ran 2 times: time limit, good", self.look(tree)["not covered"])
        for _ in range(2):
            self.good(self.look(tree))
        self.assertEqual(times.read_text(encoding="utf-8"), "one one one ")

    def test_each_run_that_was_late_stays_in_the_answer(self):
        """The first run lacks memory, so the late one is the second; and what a run after a late one said is told too."""
        self.recipe("small", RECIPE.replace("alone 4 1 1", "alone 4 0.0001 1") + CHECK)
        times = self.room / "times"
        say = f"import os; open({str(times)!r}, 'a').write('one '); os.write(os.open(f'/proc/{{os.getppid()}}/fd/1', 1), [WORDS][min(len(open({str(times)!r}).read()) // 4, 2) - 1])"
        late, red = "b'hand\\tlate\\nhand\\tred\\tx\\ttimeout\\n'", "b'hand\\tred\\tx\\tno\\n'"
        for needs, words, verdict, ends in (("--memory=300000", (late, "b''"), "not-proven", "3 times: memory, time limit, good"), ("--memory=", (late, red), "red", "2 times: time limit, red"),
                                            ("--memory=300000", (late, late), "red", "3 times: memory, time limit, time limit")):
            times.unlink(missing_ok=True)
            (self.room / "needs").write_text(needs, encoding="utf-8")
            answer = self.ask(self.programs(one=self.FINE.replace("pass", say.replace("WORDS", ", ".join(words)))), memory="900000")
            self.assertEqual((answer["verdict"], answer["not covered"]), (verdict, f"{GAP}; one ran {ends}"))

    def test_good_only_after_a_time_limit_proves_nothing(self):
        """Asked without a main line and for a part, because there no other gap hides the difference: more memory is a note, a time limit is a gap."""
        self.recipe("small", RECIPE.replace("alone 4 1 1", "alone 4 0.0001 1") + CHECK)
        late = self.FINE.replace("pass", f"import os; path = {str(self.room / 'once')!r}; os.path.exists(path) or (open(path, 'w').close(), os.write(os.open(f'/proc/{{os.getppid()}}/fd/1', 1), b'hand\\tlate\\nhand\\tred\\tx\\ttimeout\\n'))")
        for needs, text, ends, said in (("--memory=300000", self.FINE, "memory, good", ("green", 5)), ("--memory=", late, "time limit, good", ("not-proven", 3))):
            (self.room / "needs").write_text(needs, encoding="utf-8")
            answer = self.ask(self.programs(one=text), "pack:base pack:far pack:user", against=ZEROS, part="2 of 2", targets="pack:base", memory="900000")
            self.assertEqual((answer["verdict"], answer["code"]), said, answer["not covered"])
            self.assertIn(f"one ran 2 times: {ends}", answer["not covered"])

    def test_an_answer_without_the_box_of_the_build_is_a_machine_fault(self):
        lost = self.FINE.replace("pass", f"import pathlib; [path.unlink() for path in pathlib.Path({str(self.room)!r}).glob('buildhand-1-*') if path.name.count('-') == 2]; self.fail('no such file')")
        for text in (lost, lost.replace("self.fail('no such file')", "None")):
            self.fault(self.ask(self.programs(one=text)), "the box of the build did not last until the end")

    def test_the_boxes_together_get_no_more_than_the_memory(self):
        gets = lambda rows: [int(next(word for word in words if word.startswith("--memory=")).split("=")[1]) for words in rows]
        for alone, one in (("4 0.0001 1", 100000), ("4 1 1", 300000)):
            self.recipe("small", RECIPE.replace("alone 4 1 1", f"alone {alone}") + CHECK)
            self.good(self.ask(self.programs(one=self.FINE, two=self.FINE), memory="900000"))
            build = gets(self.builds())[-1]
            self.assertEqual(gets(words for words in self.calls("run") if "/hand/program.py" in words)[-2:], [one, one])
            self.assertEqual(build + 300000, 900000)
        done = f"{self.room}/done"
        waits = self.FINE.replace("pass", f"import os, time; self.assertTrue(os.path.exists({done!r})); open({done!r} + 'ONE', 'w').close(); end = time.time() + 20\n        while not os.path.exists({done!r} + 'TWO') and time.time() < end: time.sleep(0.05)\n        self.assertLess(time.time(), end)")
        check = {"check.sh": f"sleep 2\ntouch {done}\n"}
        tree = self.programs(one=waits.replace("ONE", "1").replace("TWO", "2"), two=waits.replace("ONE", "2").replace("TWO", "1"))
        self.recipe("small", RECIPE.replace("alone 4 1 1", "alone 4 0.0001 1") + CHECK)
        self.good(self.ask(self.tree({**{path: self.git("show", f"{tree}:{path}") + "\n" for path in ("engine.sh", "base/one.py", "base/two.py")}, "base/code.c": "2", **check}),
                                  against=self.tree(check).ljust(64, "0"), memory="900000"))

    def test_a_program_that_ran_out_of_memory_gets_that_of_all_once(self):
        self.recipe("small", RECIPE.replace("alone 4 1 1", "alone 4 0.0001 1") + CHECK)
        for enough, verdict in ((True, "not-proven"), (False, "machine-fault")):
            before = len(self.calls("run")) if (self.room / "calls").exists() else 0
            (self.room / "needs").write_text("--memory=300000" if enough else "--memory=1", encoding="utf-8")
            answer = self.ask(self.programs(one=self.FINE, two="import sys\n" + self.FINE.replace("pass", "self.assertTrue(sys)")) if enough else self.programs(one=self.FINE), memory="900000")
            rows = [words for words in self.calls("run")[before:] if "/hand/program.py" in words]
            self.assertEqual((answer["verdict"], ["--memory=300000" in words for words in rows]), (verdict, [False, False, True, True] if enough else [False, True]))
            if enough:
                self.good(answer, "one ran 2 times: memory, good", "two ran 2 times: memory, good")
                self.assertIn("\none ran 2 times: memory, good\n", (self.room / "home/logs" / answer["log"]).read_text(encoding="utf-8"))
        self.assertIn("the memory of the box ran out", answer["not covered"])

    def test_a_program_that_says_too_much_is_a_machine_fault(self):
        for words, said in (("'x' * 1000001", "a line has no end"), ("('x' * 99999 + chr(10)) * 41", "a program said too much")):
            self.fault(self.ask(self.programs(one=self.FINE.replace("pass", f"import os; open(f'/proc/{{os.getppid()}}/fd/1', 'w').write({words})"))), said)
        self.assertEqual(self.boxes(), [])

    def test_a_program_that_is_killed_takes_all_boxes_with_it(self):
        kills = self.FINE.replace("pass", "import os; os.kill(os.getppid(), 9)")
        self.fault(self.ask(self.programs(one=kills, two=self.FINE.replace("pass", "import time; time.sleep(20)"))), "killed")
        self.assertEqual((self.boxes(), list(self.room.glob("volume-*"))), ([], []))

    def test_red_and_skipped_programs_stand_in_the_answer(self):
        answer = self.ask(self.programs(one=self.FINE.replace("pass", "self.fail('want 3')"), two=self.FINE), modes="release+san")
        self.assertEqual((answer["verdict"], answer["reds"], answer["rows"][0]), ("red", "1", "red 3 one"))
        self.assertIn("says release: test_x", answer["rows"][1])
        answer = self.ask(self.programs(one=self.FINE.replace("pass", "self.skipTest('no')")))
        self.assertEqual((answer["verdict"], answer["required"], answer["covered"]), ("not-proven", "2", "1"))
        self.assertIn("one: cannot run here: skipped 'no'", answer["not covered"])
        engine = f'printf "hand\\ttest\\tpack:nobody\\tone\\t\\tfile\\tx.py\\n"\n{GREEN}'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "a test of pack:nobody, which nobody asked for")

    def test_only_a_look_takes_the_stored_result_of_the_same_program(self):
        tree, count = self.programs(stamp="same", one=self.FINE), lambda: sum("/hand/program.py" in words for words in self.calls("run"))
        for use, runs in (("look", 1), ("look", 1), ("land", 2), ("look", 3)):
            self.good(self.look(tree) if use == "look" else self.ask(tree))
            self.assertEqual(count(), runs)
        answer = self.good(self.ask(tree, modes="release+san"))
        self.assertEqual((answer["stored"], count()), ("0", 5))
        red = self.programs(stamp="red", one=self.FINE.replace("pass", "self.fail('no')"))
        self.assertEqual([(self.look(red)["code"], count()) for _ in range(2)], [(1, 6), (1, 7)])
        both = self.programs(one=self.FINE, two=self.FINE)
        self.assertEqual([(self.good(self.look(both))["ran"], count()) for _ in range(2)], [("2", 9), ("2", 11)])

    def test_a_name_whose_program_ran_is_not_stored(self):
        stored = GREEN.replace("tran", "tstored")
        for stamp, counts in (("", ("1", "1")), ("same", ("1", "1")), ("same", ("0", "2"))):
            engine = f'printf "hand\\ttest\\tpack:base\\tone\\t{stamp}\\tfile\\tbase/one.py\\n"\n{stored}'
            answer = self.good(self.look(self.tree({"base/code.c": "2", "engine.sh": engine, "base/one.py": self.FINE})))
            self.assertEqual((answer["ran"], answer["stored"]), counts)


if __name__ == "__main__":
    unittest.main()
