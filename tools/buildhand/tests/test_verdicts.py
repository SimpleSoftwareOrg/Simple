#!/usr/bin/env python3
"""buildhand with an invented project: green, red, not proven or a machine fault."""

import hashlib
import importlib.machinery
import importlib.util
import os
import pathlib
import resource
import shutil
import subprocess
import sys
import tempfile
import types
import unittest
import unittest.mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from kit import CHECK, GAP, GREEN, HERE, Kit, RECIPE, TOOL, ZEROS, text_digest  # noqa: E402


def program():
    """buildhand itself, as a module."""
    loader = importlib.machinery.SourceFileLoader("buildhand", str(TOOL))
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader("buildhand", loader))
    sys.path.insert(0, str(TOOL.parent))
    loader.exec_module(module)
    return module


class ClaimTest(unittest.TestCase):
    def test_only_an_answer_with_all_that_was_asked_for_is_green(self):
        claim = program().Claim(types.SimpleNamespace(), 3, ZEROS)
        for required, pairs, checks, gaps, verdict in ((0, 0, [], [], "not-proven"), (2, 1, [], [], "not-proven"), (2, 2, [], [], "green"), (2, 2, ["green"], [], "green"),
                                                       (2, 2, ["green", "did-not-run"], [], "not-proven"), (2, 2, [], ["x"], "not-proven")):
            claim.required, claim.pairs, claim.checks, claim.gaps = required, dict.fromkeys(range(pairs), "ran"), [(word,) for word in checks], gaps
            self.assertEqual(claim.verdict(), verdict)

    def test_many_notes_leave_the_words_of_a_gap_whole(self):
        """The line holds 1,024 bytes. What it cuts off is never the reason why nothing is proven."""
        names = [f"test_{number:02}_{'n' * 30}" for number in range(40)]
        claim = program().Claim(types.SimpleNamespace(key=ZEROS, asker=ZEROS, look=True, kind="folder"), 3, ZEROS)
        claim.gaps, claim.notes = [GAP, "another gap"], [f"{name} ran 2 times: memory, good" for name in names]
        said = next(line for line in claim.text().splitlines() if line.startswith("not covered "))
        self.assertTrue(said.startswith(f"not covered {GAP}; another gap; {names[0]} ran 2 times"), said)
        self.assertLessEqual(len(said), 1024 + len("not covered "))


class WholeFileTest(unittest.TestCase):
    def test_a_file_that_was_cut_off_is_never_seen(self):
        """A program may write only 20 bytes to a file. Neither buildhand nor the pretended docker leaves such a half under the name that others read."""
        with tempfile.TemporaryDirectory() as folder:
            room = pathlib.Path(folder)
            (room / "calls").symlink_to("/dev/null")
            writes = "import importlib.machinery, pathlib, sys; importlib.machinery.SourceFileLoader('buildhand', sys.argv[1]).load_module().put(pathlib.Path(sys.argv[2]), 'new' * 99)"
            (room / "box").write_text("old", encoding="utf-8")
            for words, name, before in ((["-B", "-c", writes, str(TOOL), str(room / "box")], "box", ["old"]), (["-B", str(HERE / "box.py"), "run", "-d", "--name", "buildhand-1", "image"], "buildhand-1", [])):
                for most, after in ((20, before), (9999, None)):
                    ran = subprocess.run([sys.executable, *words], env={**os.environ, "BOX_ROOM": folder, "PYTHONPATH": str(TOOL.parent)}, capture_output=True, text=True, check=False,
                                         preexec_fn=lambda most=most: resource.setrlimit(resource.RLIMIT_FSIZE, (most, most)))
                    there = [path.read_text(encoding="utf-8") for path in room.glob(name)]
                    self.assertEqual("File too large" in ran.stderr, most == 20, ran.stderr)
                    self.assertTrue(there == after if most == 20 else len(there[0]) > 20, there)


class ComparedTest(Kit):
    """Each answer with a main line has one gap that would hide every other. Here it is taken out of a copy of the tool, so each other gap must hold alone.
    The first test here is red when the gap is still in the copy."""
    compared = True

    def setUp(self):
        super().setUp()
        shutil.copytree(TOOL.parent, self.room / "tool")
        tool, words = self.room / "tool/buildhand", "self.claim.gaps.append(UNCOMPARED)"
        text = tool.read_text(encoding="utf-8")
        tool.write_text(text.replace(words, "pass"), encoding="utf-8")
        change = unittest.mock.patch("kit.TOOL", tool)
        change.start()
        self.addCleanup(change.stop)

    def says(self, answer, verdict, code, words):
        self.assertEqual((answer["verdict"], answer["code"], answer["not covered"]), (verdict, code, words))

    def test_a_good_landing_is_green(self):
        tree = self.tree({"base/code.c": "2"})
        self.says(self.ask(tree), "green", 0, "")
        self.says(self.look(tree), "green", 5, "this is a look and decides about no landing")

    def test_what_nobody_looked_at_is_a_gap(self):
        self.says(self.ask(self.tree({"base/code.c": "2", "other.txt": "2"})), "not-proven", 3, "no package holds other.txt, so no test may reach that")
        self.says(self.ask(self.tree({"base/code.c": "2", "engine.sh": GREEN.replace("hand\\tend", "hand\\tgap\\tone test was skipped\\nhand\\tend")})), "not-proven", 3, "one test was skipped")
        self.recipe("small", RECIPE)
        self.says(self.ask(self.tree({"base/code.c": "2"})), "not-proven", 3, "this project has no checks")

    def test_a_time_limit_is_a_gap_and_more_memory_a_note(self):
        self.recipe("small", RECIPE.replace("alone 4 1 1", "alone 4 0.0001 1") + CHECK)
        times = self.room / "times"
        late = self.FINE.replace("pass", f"import os; open({str(times)!r}, 'a').write('x'); os.path.getsize({str(times)!r}) > LATE or os.write(os.open(f'/proc/{{os.getppid()}}/fd/1', 1), b'hand\\tlate\\nhand\\tred\\tx\\ttimeout\\n')")
        for needs, text, ends, verdict in (("--memory=300000", self.FINE, "2 times: memory, good", ("green", 0)), ("--memory=", late.replace("LATE", "1"), "2 times: time limit, good", ("not-proven", 3)),
                                           ("--memory=300000", late.replace("LATE", "1"), "3 times: memory, time limit, good", ("not-proven", 3))):
            times.unlink(missing_ok=True)
            (self.room / "needs").write_text(needs, encoding="utf-8")
            self.says(self.ask(self.programs(one=text), memory="900000"), *verdict, f"one ran {ends}")


class VerdictsTest(Kit):
    def test_honest_counts(self):
        answer = self.ask(self.tree({"base/code.c": "2", "notes.md": "x"}), modes="release+san")
        self.assertEqual([answer[mark] for mark in ("verdict", "level", "class", "required", "covered", "ran", "stored", "peak", "reds", "touched", "checks", "not covered")],
                         ["not-proven", "shared-machine", "judge", "4", "4", "4", "0", "7000", "0", "1", "1", GAP])
        self.assertEqual(answer["rows"][0], "file base/code.c")
        self.assertRegex(answer["rows"][1], r"^check green always 0 \d+ [0-9a-f]{64} names$")
        log = (self.room / "home/logs" / answer["log"]).read_bytes()
        self.assertEqual(hashlib.sha256(log).hexdigest(), answer["log"])
        self.assertIn("sh engine.sh san -- pack:base pack:user", log.decode())

    def test_red_keeps_the_first_sixteen_with_their_words(self):
        engine = 'for n in $(seq 1 20); do printf "hand\\tred\\tpack:user test $n\\twant 3\\tgot 4\\n"; done; printf "hand\\tend\\n"\n'
        answer = self.ask(self.tree({"base/code.c": "2", "engine.sh": engine}))
        self.assertEqual((answer["verdict"], answer["reds"]), ("red", "20"))
        self.assertNotEqual(answer["first red"], "0")
        self.assertEqual(answer["rows"][:2], ["red 3 pack:user test 1", "says release: want 3 got 4"])
        self.assertEqual(sum(row.startswith("red ") for row in answer["rows"]), 16)

    def test_out_of_time_is_a_machine_fault(self):
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": "sleep 30\n"}), wall="1500"), "out of time")

    def test_what_ran_out_in_the_box_is_a_machine_fault(self):
        engine = 'printf "hand\\tred\\tpack:base\\tno\\nhand\\tfault\\tthe disk of the box ran out\\n"\n'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "the disk of the box ran out")

    def test_half_an_output_is_a_machine_fault(self):
        engine = 'printf "hand\\tran\\tpack:base\\nhand\\tran\\tpack:user\\n"\n'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "half an answer")

    def test_a_word_that_nobody_knows_is_a_machine_fault(self):
        for word in ("rad\\tpack:base\\tno", "", "end\\nhand\\tstop"):
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f'printf "hand\\t{word}\\n"\n{GREEN}'})), "a word that nobody knows")

    def test_an_engine_that_ends_wrongly_is_a_machine_fault(self):
        for last, words in (("exit 3", "the engine ended with 3"), ("kill -TERM $$", "the engine ended with 143"), ('printf "hand\\tran\\tpack:base\\n"', "half an answer")):
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"{GREEN}{last}\n"})), words)

    def test_anything_that_nobody_looked_at_is_not_proven(self):
        engine = GREEN.replace("hand\\tend", "hand\\tgap\\tone test was skipped\\nhand\\tend")
        tree = self.tree({"base/code.c": "2", "engine.sh": engine})
        for answer in (self.ask(tree), self.look(tree), self.ask(tree, part="1 of 2", targets="pack:base")):
            self.assertEqual((answer["verdict"], answer["code"], answer["required"] == answer["covered"]), ("not-proven", 3, True))
            self.assertIn("one test was skipped", answer["not covered"])
        long = "x" * 700
        answer = self.ask(self.tree({"base/code.c": "2", "engine.sh": engine.replace("hand\\tend", f"hand\\tgap\\t{long}\\nhand\\tgap\\t{long}\\nhand\\tend")}))
        self.assertEqual((len(answer["not covered"]), answer["not covered"][-6:]), (1024, " (cut)"))

    def test_a_name_without_a_result_is_not_proven(self):
        engine = 'printf "hand\\tran\\tpack:base\\nhand\\tran\\tpack:nobody\\nhand\\tend\\n"\n'
        answer = self.ask(self.tree({"base/code.c": "2", "engine.sh": engine}))
        self.assertEqual((answer["verdict"], answer["required"], answer["covered"], answer["code"]), ("not-proven", "2", "1", 3))
        self.assertIn("no result for pack:user in release", answer["not covered"])

    def test_a_list_without_names_is_not_proven(self):
        self.recipe("small", RECIPE.replace("least pack:base\n", "") + CHECK)
        answer = self.ask(self.tree({"notes.md": "2"}), "")
        self.assertEqual((answer["verdict"], answer["required"], answer["not covered"]), ("not-proven", "0", f"{GAP}; the list of names is empty"))
        answer = self.ask(self.tree({"notes.md": "2"}), kind="required", required=ZEROS)
        self.assertEqual((answer["verdict"], answer["required"]), ("not-proven", "0"))

    def test_changed_files_of_no_package_are_named(self):
        many = {f"loose/{number}.txt": "1" for number in range(7)}
        answer = self.ask(self.tree({"base/code.c": "2", "notes.md": "2", **many}))
        self.assertEqual((answer["verdict"], answer["code"], answer["not covered"]),
                         ("not-proven", 3, f"{GAP}; no package holds loose/0.txt, loose/1.txt, loose/2.txt, loose/3.txt, loose/4.txt and 2 more, so no test may reach that"))

    def test_a_build_that_changes_its_tree_is_a_machine_fault(self):
        for change in ("echo 3 > user/code.c", "echo 3 > far/new.c", "rm far/code.c"):
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"{change}\n{GREEN}"})), "changed files")

    def test_a_look_is_never_an_answer_for_a_landing(self):
        tree = self.tree({"base/code.c": "2"})
        land, look = self.ask(tree), self.look(tree)
        self.assertEqual([self.good(row)["class"] for row in (land, look)], ["judge", "quick"])
        self.assertNotEqual(land["engine"], look["engine"])
        self.fault(self.ask(tree, engine=look["engine"]), "another engine")
        self.fault(self.look(tree, engine=land["engine"]), "another engine")
        self.assertEqual(self.good(self.ask(tree, "pack:base", kind="folder"))["class"], "quick")

    def test_a_landing_builds_the_real_list_and_a_part_is_not_the_whole(self):
        tree, whole = self.tree({"base/code.c": "2"}), "pack:base pack:user"
        for more, words in (({"required": ZEROS, "targets": "pack:far"}, "not the list"), ({"required": text_digest("pack:far"), "targets": "pack:far"}, "not the list"),
                            ({"targets": "pack:base"}, "names no targets"), ({"targets": whole}, "names no targets"),
                            ({"part": "2 of 2", "targets": "pack:far"}, "names pack:far, which"), ({"part": "1 of 2", "targets": "pack:base", "required": text_digest("pack:base")}, "not the list")):
            answer = self.ask(tree, **more)
            self.fault(answer, words)
            self.assertEqual(answer["code"], 4)
        self.assertFalse((self.room / "calls").exists())
        for part, name, checks in (("1 of 2", "pack:base", "1"), ("2 of 2", "pack:user", "0")):
            answer = self.ask(tree, part=part, targets=name)
            self.good(answer, *["the checks run with part 1"] * (checks == "0"), f"this is part {part} and says nothing about the others")
            self.assertEqual([answer[mark] for mark in ("class", "required", "checks")], ["judge", "1", checks])
        self.good(self.ask(tree))

    def test_an_order_with_a_main_line_is_never_green(self):
        """The engine is content with everything. Only a list claims nothing, so it has no gap; and what is green here is so for no landing: 5, never 0."""
        tree, names = self.tree({"base/code.c": "2"}), "pack:base pack:far pack:user"
        for more in ({}, {"use": "look"}, {"kind": "folder"}, {"kind": "required", "required": ZEROS}, {"part": "2 of 2", "targets": "pack:base"}):
            answer, lists = self.ask(tree, "pack:base" if more.get("kind") else "pack:base pack:user", **more), more.get("kind") == "required"
            self.assertEqual((answer["verdict"], answer["code"], answer["not covered"].count(GAP)), ("green", 5, 0) if lists else ("not-proven", 3, 1), more)
            answer = self.ask(tree, names, against=ZEROS, **more)
            self.assertNotIn(GAP, answer["not covered"])
            self.assertEqual((answer["verdict"], answer["code"]), ("green", 5) if lists or "part" in more else ("not-proven", 3), more)

    def test_what_breaks_buildhand_itself_is_never_red_or_green(self):
        tree = self.tree({"base/code.c": "2", "user/PACK": "needs base "})
        order = self.order(tree)
        with open("/dev/full", "w", encoding="ascii") as full:
            for words, text in ((["answer", str(self.room / "settings")], order), (["say", str(self.room / "settings"), "small"], "")):
                ran = subprocess.run([sys.executable, "-I", "-B", str(TOOL), *words], input=text, stdout=full, stderr=subprocess.PIPE, text=True, env={**os.environ, "BOX_ROOM": str(self.room)}, check=False)
                self.assertEqual(ran.returncode, 4)
                self.assertIn("No space left", ran.stderr)
            ran = subprocess.run([sys.executable, "-I", "-B", str(TOOL), "answer", "/nonexistent"], input="", stdout=full, stderr=full, text=True, check=False)
            self.assertEqual(ran.returncode, 2)
        with open(self.room / "small", "w", encoding="ascii") as short:  # takes the first bytes and no more
            ran = subprocess.run([sys.executable, "-I", "-B", str(TOOL), "say", str(self.room / "settings"), "small"], stdout=short, stderr=subprocess.PIPE,
                                 preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_FSIZE, (50, 50)), check=False)
        self.assertEqual((ran.returncode, (self.room / "small").stat().st_size), (4, 50))
        blob = self.blobs["needs base "]
        (self.mirror / "objects" / blob[:2] / blob[2:]).unlink()
        self.fault(self.ask(tree), f"the mirror does not hold {blob[:12]}")
        self.settings("floor much")
        self.fault(self.ask(self.base), "ValueError: ")
        (self.room / "home/logs").rename(self.room / "home/old")
        (self.room / "home/logs").touch()
        ran = self.tool("answer", str(self.room / "settings"), text=order)
        self.assertEqual((ran.returncode, ran.stdout), (4, ""))

    def test_what_this_machine_cannot_judge_is_a_machine_fault(self):
        tree = self.tree({"base/code.c": "2"})
        for more, words in (({"project": "nobody"}, "no recipe for nobody"), ({"image": "d" * 64}, "another image"), ({"engine": "d" * 64}, "another engine"), ({"kind": "whole"}, "no whole")):
            self.fault(self.ask(tree, **more), words)
        self.fault(self.ask("12" * 20), "does not hold")
        self.fault(self.ask(tree + "1".zfill(24)), "does not hold")
        self.recipe("small", RECIPE + CHECK + "kept vendor vendor\n")
        self.fault(self.ask(tree), "no kept copy of vendor")
        self.recipe("small", RECIPE.replace("small.git", "gone.git"))
        self.fault(self.ask(tree), "mirror")

    def test_an_order_that_cannot_be_read_gets_no_answer(self):
        right = self.order(self.base)
        for wrong in ("", right[:-1], right + "more\n", right.replace("build order 2", "build order 3"), right.replace("part 1 of 1", "part 2 of 1"), right.replace("part 1 of 1", "part 1 of 2"), right.replace("targets ", "targets b a"),
                      right.replace("targets ", "targets --rm"), right.replace("modes release", "modes +san")):
            ran = self.tool("answer", str(self.room / "settings"), text=wrong)
            self.assertEqual((ran.returncode, ran.stdout), (2, ""), wrong)

    def test_a_long_log_says_that_it_was_cut(self):
        engine = "i=0; while [ $i -lt 170 ]; do printf '%0100000d\\n' 0; i=$((i + 1)); done\n" + GREEN
        answer = self.ask(self.tree({"base/code.c": "2", "engine.sh": engine}))
        log = (self.room / "home/logs" / answer["log"]).read_text(encoding="utf-8")
        self.assertTrue(log.endswith("the log was cut at 16000000 bytes\n") or log.endswith("the log was cut at 16000000 bytes"), log[-100:])


if __name__ == "__main__":
    unittest.main()
