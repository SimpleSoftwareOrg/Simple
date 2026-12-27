#!/usr/bin/env python3
"""buildhand with an invented project, a pretended box, and engines that are green, red, killed, late or silent."""

import fcntl
import fnmatch
import hashlib
import json
import os
import pathlib
import re
import resource
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
TOOL = HERE.parent / "buildhand"
ZEROS, IMAGE = "0" * 64, "a" * 64
RECIPE = f"""mirror small.git
image sha256:{IMAGE}
at /work
out out 1
keep 1
memory 0.001
cpus 1
wall 60
package PACK pack:{{}}
users PACK 'needs (\\S+)'
declared PACK .h
wide rules
least pack:base
idle *.md engine.sh check.sh
never hidden */hidden .gitattributes */.gitattributes
build pack: sh engine.sh {{mode}}
"""
CHECK = "check names check.sh -- sh check.sh {base}\n"
GREEN = 'for name; do case $name in pack:*) printf "hand\\tran\\t$name\\n";; esac; done\nprintf "hand\\tpeak\\t7000\\nhand\\tend\\n"\n'
FILES = {"base/PACK": "", "base/code.c": "1", "base/seen.h": "1", "user/PACK": "needs base\nneeds ...", "user/code.c": "1", "far/PACK": "needs user", "far/code.c": "1",
         "engine.sh": GREEN, "check.sh": "exit 0\n", "rules": "1"}


def text_digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


class BuildhandTest(unittest.TestCase):
    def setUp(self):
        room = tempfile.TemporaryDirectory(prefix="buildhand-test-")
        self.addCleanup(room.cleanup)
        self.room = pathlib.Path(room.name)
        self.mirror = self.room / "home/mirrors/small.git"
        self.recipes = self.room / "recipes"
        self.blobs, self.said = {}, {}
        for folder in (self.mirror, self.recipes):
            folder.mkdir(parents=True)
        self.git("init", "-q", "--bare", ".")
        self.recipe("small", RECIPE + CHECK)
        self.settings()
        self.base = self.tree({})

    def git(self, *words, data=None):
        environment = {**os.environ, "GIT_CONFIG_GLOBAL": "/dev/null", "GIT_INDEX_FILE": str(self.room / "index")}
        return subprocess.run(["git", *words], cwd=self.mirror, input=data, capture_output=True, text=True, check=True, env=environment).stdout.strip()

    def tree(self, changes):
        """The id of a tree that no commit names; None takes a file away."""
        files = {path: text for path, text in {**FILES, **changes}.items() if text is not None}
        for text in set(files.values()) - set(self.blobs):
            self.blobs[text] = self.git("hash-object", "-w", "--stdin", data=text)
        (self.room / "index").unlink(missing_ok=True)
        self.git("update-index", "--index-info", data="".join(f"100644 {self.blobs[text]}\t{path}\n" for path, text in files.items()))
        return self.git("write-tree")

    def recipe(self, project, text):
        (self.recipes / f"{project}.conf").write_text(text, encoding="utf-8")
        self.said.pop(project, None)

    def settings(self, more=""):
        text = f"home {self.room}/home\nmachine 3\nboxes 1\nwait 0\ndocker {HERE}/box.py\nrecipes {self.recipes}\n{more}"
        (self.room / "settings").write_text(text, encoding="utf-8")

    def tool(self, *words, text=""):
        environment = {**os.environ, "BOX_ROOM": str(self.room)}
        return subprocess.run([sys.executable, "-I", "-B", str(TOOL), *words], input=text, capture_output=True, text=True, env=environment, timeout=60, check=False)

    def boxes(self):
        return sorted(self.room.glob("buildhand-1-*"))

    def order(self, tree, names="pack:base pack:user", **more):
        project = more.get("project", "small")
        if project not in self.said:
            self.said[project] = self.tool("say", str(self.room / "settings"), project).stdout.split() or ["", IMAGE, "", "b" * 64, "", "b" * 64]
        said = self.said[project]
        look = more.get("use") == "look" or more.get("kind") in ("folder", "required")
        row = {"project": "small", "avoid": "0", "tree": tree.ljust(64, "0"), "against": self.base.ljust(64, "0"), "kind": "parents", "use": "land", "modes": "release",
               "targets": "", "part": "1 of 1", "required": text_digest(names), "engine": said[5 if look else 3], "image": said[1], "policy": ZEROS, "wall": "0", "memory": "0", "store": "any", **more}
        head = f"build order 2\nworkspace 7\nedit 2\ntable {ZEROS}\navoid {row.pop('avoid')}\nended 1\ngone 4 edit 9\n"
        question = "build question 2\n" + "".join(f"{mark} {value}\n" for mark, value in row.items())
        self.key = text_digest(question)
        return f"{head}{question}asker {'c' * 64}\n"

    def ask(self, tree, names="pack:base pack:user", **more):
        return self.read(self.tool("answer", str(self.room / "settings"), text=self.order(tree, names, **more)))

    def read(self, ran):
        self.assertEqual(ran.stderr, "")
        lines = ran.stdout.splitlines()
        marks = ("build answer", "key", "asker", "verdict", "level", "class", "engine", "machine", "required", "covered", "ran", "stored", "not covered", "waited", "first red", "ended",
                 "peak", "log", "reds", "touched", "checks")
        answer = {}
        for mark in marks:
            line = lines.pop(0)
            self.assertTrue(line.startswith(mark + " "), line)
            answer[mark] = line[len(mark) + 1:]
        self.assertEqual((answer["key"], answer["asker"], answer["machine"]), (self.key, "c" * 64, "3"))
        green = 5 if answer["class"] == "quick" or "this is part" in answer["not covered"] else 0
        self.assertEqual(ran.returncode, {"green": green, "red": 1, "not-proven": 3, "machine-fault": 4}[answer["verdict"]])
        self.assertEqual("this is a look" in answer["not covered"], answer["class"] == "quick")
        return {**answer, "rows": lines, "code": ran.returncode}

    def calls(self, word):
        rows = [json.loads(line) for line in (self.room / "calls").read_text(encoding="utf-8").splitlines()]
        return [row for row in rows if row[0] == word]

    def fault(self, answer, words):
        self.assertEqual((answer["verdict"], answer["reds"], answer["covered"], answer["checks"]), ("machine-fault", "0", "0", "0"))
        self.assertIn(words, answer["not covered"])

    def test_green_with_honest_counts(self):
        answer = self.ask(self.tree({"base/code.c": "2", "notes.md": "x"}), modes="release+san")
        self.assertEqual([answer[mark] for mark in ("verdict", "level", "class", "required", "covered", "ran", "stored", "peak", "reds", "touched", "checks", "not covered")],
                         ["green", "shared-machine", "judge", "4", "4", "4", "0", "7000", "0", "1", "1", ""])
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

    def test_a_killed_build_is_a_machine_fault_and_its_box_goes(self):
        engine = 'printf "hand\\tred\\tpack:base\\tno\\n"\nkill -9 $$\n'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "killed")
        self.assertEqual(self.boxes(), [])

    def test_a_box_that_does_not_go_blocks_no_other(self):
        good = self.tree({"base/code.c": "2"})
        for trouble in ("stalls", "away"):
            (self.room / trouble).touch()
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"touch {self.room}/stalls; kill -9 $$\n"})), "killed")
            self.assertEqual(self.ask(good)["verdict"], "green")
            self.assertEqual(len(self.boxes()), 2)
            for name in ("stalls", "away"):
                (self.room / name).unlink(missing_ok=True)
            self.assertEqual(self.ask(good)["verdict"], "green")
            self.assertEqual(self.boxes(), [])

    def test_out_of_time_is_a_machine_fault(self):
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": "sleep 30\n"}), wall="1500"), "out of time")

    def test_what_ran_out_in_the_box_is_a_machine_fault(self):
        engine = 'printf "hand\\tred\\tpack:base\\tno\\nhand\\tfault\\tthe disk of the box ran out\\n"\n'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "the disk of the box ran out")

    def test_a_text_matters_only_when_its_package_names_it(self):
        named = self.tree({"base/PACK": "notes.md"})
        for base, touched in ((self.base, "0"), (named, "1")):
            more = {"base/PACK": "notes.md"} if base == named else {}
            self.assertEqual(self.ask(self.tree({**more, "base/notes.md": "2"}), "pack:base pack:user" if more else "pack:base", against=base.ljust(64, "0"))["touched"], touched)

    def test_no_room_on_the_machine_starts_nothing(self):
        for rule, words in (("floor 100000000", "no disk room"), ("spare 100000000", "no memory")):
            self.settings(rule)
            self.fault(self.ask(self.tree({"base/code.c": "2"})), words)
        self.assertFalse((self.room / "calls").exists())

    def test_half_an_output_is_a_machine_fault(self):
        engine = 'printf "hand\\tran\\tpack:base\\nhand\\tran\\tpack:user\\n"\n'
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": engine})), "half an answer")

    def test_a_word_that_nobody_knows_is_a_machine_fault(self):
        for word in ("rad\\tpack:base\\tno", "", "end\\nhand\\tstop"):
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f'printf "hand\\t{word}\\n"\n{GREEN}'})), "a word that nobody knows")

    def test_an_engine_that_ends_wrongly_is_a_machine_fault(self):
        for last, words in (("exit 3", "the engine ended with 3"), ("kill -TERM $$", "the engine ended with 143"), ('printf "hand\\tran\\tpack:base\\n"', "half an answer")):
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"{GREEN}{last}\n"})), words)

    def test_an_update_of_the_tool_does_not_reach_a_build_that_runs(self):
        """The engine of the second mode is the one whose digest stands in the answer."""
        tool = self.room / "tool"
        shutil.copytree(TOOL.parent, tool)
        engine = f'cat {self.room}/home/boxes/1/hand/hand.py > {self.room}/seen-$1\necho "changed = 1" > {tool}/engines/hand.py\nshift\n{GREEN}'
        said = subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "say", str(self.room / "settings"), "small"], capture_output=True, text=True, check=True).stdout.split()
        order = self.order(self.tree({"base/code.c": "2", "engine.sh": engine}), modes="release+san", engine=said[3])
        ran = subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "answer", str(self.room / "settings")], input=order, capture_output=True, text=True, env={**os.environ, "BOX_ROOM": str(self.room)}, check=False)
        self.assertEqual((ran.returncode, self.read(ran)["engine"]), (0, said[3]))
        right = (TOOL.parent / "engines/hand.py").read_bytes()
        self.assertEqual([(self.room / f"seen-{mode}").read_bytes() == right for mode in ("release", "san")], [True, True])
        self.assertEqual(self.calls("run")[0].count(f"{os.path.realpath(self.room)}/home/boxes/1/hand:/hand:ro"), 1)
        again = subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "say", str(self.room / "settings"), "small"], capture_output=True, text=True, check=True).stdout.split()
        self.assertEqual((again[1], again[3] == said[3], again[5] == said[5]), (said[1], False, False))

    def test_a_kept_copy_must_have_the_digest_beside_it(self):
        self.recipe("small", RECIPE + CHECK + "kept vendor vendor\n")
        copy = self.room / "home/kept/vendor/none"
        (copy / "deep").mkdir(parents=True)
        (copy / "deep/rule").write_text("1", encoding="utf-8")
        (copy / "deep/same").write_text("1", encoding="utf-8")
        (copy / "link").symlink_to("deep/rule")
        tree, beside = self.tree({"base/code.c": "2"}), copy.with_name("none.digest")
        self.fault(self.ask(tree), "does not have the digest beside it")
        beside.write_text(self.tool("digest", str(copy)).stdout, encoding="utf-8")
        self.assertEqual(self.ask(tree)["code"], 0)
        changes = (lambda: ((copy / "link").unlink(), (copy / "link").symlink_to("deep/same")), lambda: (copy / "deep/rule").write_text("2", encoding="utf-8"),
                   lambda: (copy / "more").touch(), lambda: (copy / "deep/rule").chmod(0o755))
        for change in changes:
            beside.write_text(self.tool("digest", str(copy)).stdout, encoding="utf-8")
            change()
            self.fault(self.ask(tree), "does not have the digest beside it")
        beside.write_text(self.tool("digest", str(copy)).stdout, encoding="utf-8")
        self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"echo late > {copy}/deep/late\n{GREEN}"})), "does not have the digest beside it")
        (copy / "deep").chmod(0o300)
        ran = self.tool("digest", str(copy))
        (copy / "deep").chmod(0o700)
        self.assertEqual((ran.returncode, ran.stdout), (4, ""))
        ran = self.tool("digest", str(self.room / "gone"))
        self.assertEqual((ran.returncode, ran.stdout), (4, ""))

    def test_a_tree_that_changes_the_build_unseen_is_a_machine_fault(self):
        for path in ("hidden", "base/hidden", ".gitattributes", "base/.gitattributes"):
            for use in ("land", "look"):
                self.fault(self.ask(self.tree({"base/code.c": "2", path: "x"}), use=use), f"the tree holds {path}, and that changes the build unseen")
        self.assertFalse((self.room / "calls").exists())
        real = (TOOL.parent / "recipes/simple.conf").read_text(encoding="utf-8")
        rules = next(line for line in real.splitlines() if line.startswith("never ")).split()[1:]
        for path in (".gitattributes", "lib/a/.gitattributes", ".buckconfig.local", ".buckconfig.d", ".buckconfig.d/any", ".buckconfig.d/deep/any", "BUCK.v2", "lib/a/BUCK.v2", "PACKAGE", "lib/PACKAGE", "BUCK_TREE", "lib/BUCK_TREE"):
            self.assertTrue(any(fnmatch.fnmatchcase(path, rule) for rule in rules), path)
        self.assertFalse(any(fnmatch.fnmatchcase(path, rule) for rule in rules for path in ("BUCK", "lib/a/BUCK", ".buckconfig", ".github/ci/local.buckconfig", ".buckroot")))

    def test_a_tree_with_a_link_is_a_machine_fault(self):
        self.tree({"base/code.c": "2"})
        self.git("update-index", "--add", "--cacheinfo", f"120000,{self.git('hash-object', '-w', '--stdin', data='../rules')},user/link.c")
        self.fault(self.ask(self.git("write-tree")), "the tree holds the link user/link.c")

    def test_a_file_that_git_wrote_with_other_bytes_is_a_machine_fault(self):
        crlf, words = "* text eol=crlf\n", "user/PACK does not lie here as the tree has it"
        tree = self.tree({"base/code.c": "2"})
        self.assertEqual(self.look(tree)["verdict"], "green")
        attributes = self.room / "home/boxes/1/git/info/attributes"
        attributes.parent.mkdir(exist_ok=True)
        attributes.write_text(crlf, encoding="utf-8")
        other = self.tree({"base/code.c": "3", "user/PACK": "needs base\nneeds more\n"})
        self.fault(self.look(other), words)
        attributes.unlink()
        self.assertEqual([self.look(asked)["verdict"] for asked in (other, tree)], ["green", "green"])
        self.recipe("small", (RECIPE + CHECK).replace(" .gitattributes */.gitattributes", ""))
        hidden = self.tree({"base/code.c": "2", "user/.gitattributes": "PACK text eol=crlf\n"})
        self.fault(self.ask(hidden, "pack:base pack:far pack:user"), words)
        self.assertEqual(self.look(tree)["verdict"], "green")

    def test_git_hears_nothing_from_outside(self):
        tools, seen = self.room / "tools", self.room / "seen"
        tools.mkdir()
        (tools / "git").write_text(f'#!/bin/sh\nexport -p >> {seen}\nexec {shutil.which("git")} "$@"\n', encoding="utf-8")
        (tools / "git").chmod(0o755)
        os.environ["GIT_CONFIG_COUNT"] = "0"
        self.addCleanup(os.environ.pop, "GIT_CONFIG_COUNT")
        order = self.order(self.tree({"base/code.c": "2"}))
        (self.mirror / "info").mkdir(exist_ok=True)
        (self.mirror / "info/attributes").write_text("* text eol=crlf\n", encoding="utf-8")
        self.git("config", "core.autocrlf", "true")
        self.git("config", "core.attributesFile", str(self.mirror / "info/attributes"))
        proc = self.begin(order, tools)
        self.assertIn("\nverdict green\n", proc.stdout.read())
        roles = {f"GIT_{role}_{what}" for role in ("AUTHOR", "COMMITTER") for what in ("NAME", "EMAIL", "DATE")}
        heard = set(re.findall(r"^(?:export|declare -x) (\w+)", seen.read_text(encoding="utf-8"), re.M)) - {"PWD", "OLDPWD", "SHLVL", "_"}
        self.assertEqual(heard, {"PATH", "HOME", "GIT_CONFIG_NOSYSTEM", "GIT_ATTR_NOSYSTEM", "GIT_INDEX_FILE", *roles})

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
        self.assertEqual((answer["verdict"], answer["required"], answer["not covered"]), ("not-proven", "0", "the list of names is empty"))
        answer = self.ask(self.tree({"notes.md": "2"}), kind="required", required=ZEROS)
        self.assertEqual((answer["verdict"], answer["required"]), ("not-proven", "0"))

    def test_changed_files_of_no_package_are_named(self):
        many = {f"loose/{number}.txt": "1" for number in range(7)}
        answer = self.ask(self.tree({"base/code.c": "2", "notes.md": "2", **many}))
        self.assertEqual((answer["verdict"], answer["code"], answer["not covered"]),
                         ("not-proven", 3, "no package holds loose/0.txt, loose/1.txt, loose/2.txt, loose/3.txt, loose/4.txt and 2 more, so no test may reach that"))

    def test_a_build_that_changes_its_tree_is_a_machine_fault(self):
        for change in ("echo 3 > user/code.c", "echo 3 > far/new.c", "rm far/code.c"):
            self.fault(self.ask(self.tree({"base/code.c": "2", "engine.sh": f"{change}\n{GREEN}"})), "changed files")

    def look(self, tree, names="pack:base pack:user", **more):
        return self.ask(tree, use="look", targets=names, required=text_digest(names), **more)

    def test_a_look_may_take_a_warm_box_and_a_fresh_one_uses_none(self):
        engine = 'word=ran; case "$*" in *--warm*) word=stored;; esac\nprintf "hand\\t$word\\tpack:base\\nhand\\t$word\\tpack:user\\nhand\\tend\\n"\n'
        tree = self.tree({"base/code.c": "2", "engine.sh": engine})
        for ran, stored in (("2", "0"), ("0", "2")):
            answer = self.look(tree)
            self.assertEqual((answer["verdict"], answer["ran"], answer["stored"]), ("green", ran, stored))
        self.assertEqual(len(self.calls("run")), 1)
        (self.room / "home/boxes/1/tree/out/kept").write_text("old", encoding="utf-8")
        answer = self.look(tree, store="none")
        self.assertEqual((answer["verdict"], answer["ran"], answer["stored"], len(self.calls("run"))), ("green", "2", "0", 2))
        self.assertFalse((self.room / "home/boxes/1/tree/out/kept").exists())
        self.assertEqual(self.boxes(), [])

    def test_a_landing_takes_nothing_that_other_code_has_touched(self):
        poison = 'touch "$HELD/stored"\n' + GREEN
        reads = '[ -f "$HELD/stored" ] || { printf "hand\\tred\\tpack:base\\twrong\\nhand\\tend\\n"; exit; }\n' + GREEN
        first, second = self.tree({"base/code.c": "3", "engine.sh": poison}), self.tree({"base/code.c": "2", "engine.sh": reads})
        self.assertEqual(self.look(first)["verdict"], "green")
        self.assertEqual((self.look(second)["verdict"], len(self.calls("run"))), ("green", 1))
        landing = self.ask(second)
        self.assertEqual((landing["verdict"], landing["stored"], len(self.calls("run")), self.boxes()), ("red", "0", 2, []))
        self.assertEqual(self.ask(first)["verdict"], "green")
        self.assertEqual((self.look(second)["verdict"], len(self.calls("run"))), ("red", 4))

    def test_a_look_is_never_an_answer_for_a_landing(self):
        tree = self.tree({"base/code.c": "2"})
        land, look = self.ask(tree), self.look(tree)
        self.assertEqual([(row["verdict"], row["class"], row["code"]) for row in (land, look)], [("green", "judge", 0), ("green", "quick", 5)])
        self.assertNotEqual(land["engine"], look["engine"])
        self.fault(self.ask(tree, engine=look["engine"]), "another engine")
        self.fault(self.look(tree, engine=land["engine"]), "another engine")
        for kind in ("folder", "required"):
            self.assertEqual(self.ask(tree, "pack:base", kind=kind, **({"required": ZEROS} if kind == "required" else {}))["code"], 5)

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
            self.assertEqual([answer[mark] for mark in ("verdict", "class", "required", "covered", "checks", "code")], ["green", "judge", "1", "1", checks, 5])
            self.assertIn(f"this is part {part} and says nothing about the others", answer["not covered"])
        self.assertEqual(self.ask(tree)["code"], 0)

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

    def test_a_stop_before_the_order_is_no_red(self):
        fifo = self.room / "settings.fifo"
        os.mkfifo(fifo)
        proc = subprocess.Popen([sys.executable, "-I", "-B", str(TOOL), "answer", str(fifo)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        with open(fifo, "w", encoding="utf-8") as file:  # opens when buildhand reads it, so its handlers stand
            file.write((self.room / "settings").read_text(encoding="utf-8"))
        proc.send_signal(signal.SIGTERM)
        out, why = proc.communicate(timeout=60)
        self.assertEqual((proc.returncode, out, why), (4, "", "buildhand: stopped\n"))

    def test_a_header_that_no_package_names_needs_a_new_box(self):
        first = {"base/PACK": "seen.h"}
        self.look(self.tree(first))
        self.look(self.tree({**first, "base/seen.h": "2"}))
        self.assertEqual(len(self.calls("run")), 1)
        self.look(self.tree({**first, "base/hidden.h": "2"}))
        self.assertEqual(len(self.calls("run")), 2)

    def test_a_box_that_holds_too_much_goes(self):
        self.look(self.tree({"base/code.c": "2", "engine.sh": GREEN.replace("7000", "7000\\nhand\\theld\\t2000000000")}))
        self.assertEqual(self.boxes(), [])

    def test_the_box_has_no_network_and_reads_only(self):
        self.ask(self.tree({"base/code.c": "2"}), memory="900000")
        words = self.calls("run")[0]
        self.assertEqual(words[words.index("--network") + 1], "none")
        self.assertIn("--memory=900000", words)
        for flag, value in (("--cap-drop", "ALL"), ("--security-opt", "no-new-privileges"), ("--user", f"{os.getuid()}:{os.getgid()}"), ("--pids-limit", "8192"), ("--ulimit", "core=0")):
            self.assertEqual(words[words.index(flag) + 1], value)
        self.assertIn("--read-only", words)
        self.assertTrue(all(words[place + 1].endswith(":ro") for place, word in enumerate(words) if word == "-v"))

    def test_the_list_is_the_changed_packages_and_one_step_up(self):
        lists = {"parents": "pack:base pack:user", "folder": "pack:base"}
        for kind, names in lists.items():
            self.assertEqual(self.ask(self.tree({"base/code.c": "2"}), names, kind=kind)["verdict"], "green")
        self.fault(self.ask(self.tree({"base/code.c": "2"}), "pack:base"), "not the list")
        for changes, against, names in (({"base/code.c": "2"}, self.base, "pack:base pack:user"), ({"notes.md": "2"}, self.base, "pack:base"),
                                        ({"base/notes.md": "2"}, self.base, "pack:base"), ({"other.txt": "2"}, self.base, "pack:base"),
                                        ({"user/notes.md": "2", "user/PACK": "needs base notes.md"}, self.base, "pack:far pack:user"),
                                        ({"rules": "2"}, self.base, "pack:base pack:far pack:user"), ({}, "", "pack:base pack:far pack:user"),
                                        ({"base/PACK": None, "base/code.c": None, "base/seen.h": None}, self.base, "pack:user")):
            answer = self.ask(self.tree(changes), kind="required", required=ZEROS, against=against.ljust(64, "0"))
            self.assertEqual((answer["verdict"], answer["required"], answer["log"]), ("green", str(len(names.split())), text_digest(names)))
            self.assertEqual((self.room / "home/logs" / answer["log"]).read_text(encoding="utf-8"), names)

    def test_a_look_builds_only_the_names_it_asks_for(self):
        answer = self.look(self.tree({"base/code.c": "2"}), "pack:far")
        self.assertEqual((answer["verdict"], answer["required"], answer["covered"]), ("green", "1", "1"))
        self.fault(self.look(self.tree({}), "other:far"), "no engine")

    def test_the_checks_stand_in_the_answer(self):
        rows = (("exit 0\n", "green", "green"), ("echo first\necho base/code.c: too long\nexit 1\n", "red", "red"), ("echo no tool\nexit 2\n", "did-not-run", "not-proven"),
                (None, "did-not-run", "not-proven"))
        for script, said, verdict in rows:
            answer = self.ask(self.tree({"base/code.c": "2", "check.sh": script}))
            self.assertEqual((answer["verdict"], answer["checks"], answer["rows"][-1].split(" ")[:2]), (verdict, "1", ["check", said]))
            if said == "red":
                self.assertEqual(answer["rows"][:2], ["red 3 small:check:names", "says base/code.c: too long"])
        for script, words in (("echo OSError: No space left on device\nexit 1\n", "check names: the machine failed: No space left on device"), ("kill -9 $$\n", "check names: ended by signal 9")):
            self.fault(self.ask(self.tree({"base/code.c": "2", "check.sh": script})), words)
        for said in ("1 Cannot connect to the Docker daemon", "0 fine", "3 hand\texit\t0"):
            (self.room / "no-checks").write_text(said, encoding="utf-8")
            self.fault(self.ask(self.tree({"base/code.c": "2"})), "check names ended with half an answer")
        (self.room / "no-checks").unlink()
        answer = self.ask(self.tree({"base/code.c": "2"}), part="2 of 2", targets="pack:user")
        self.assertEqual((answer["checks"], answer["not covered"]), ("0", "the checks run with part 1; this is part 2 of 2 and says nothing about the others"))
        for use in ("land", "look"):
            answer = self.ask(self.tree({}), "pack:base pack:far pack:user", against=ZEROS, use=use)
            self.assertEqual((answer["verdict"], answer["code"], answer["rows"][-1].split(" ")[:2]), ("not-proven", 3, ["check", "did-not-run"]))
            self.assertIn("check names: it compares with another version, and the question names none", answer["not covered"])
        self.recipe("small", RECIPE)
        answer = self.ask(self.tree({"base/code.c": "2"}))
        self.assertEqual((answer["verdict"], answer["not covered"]), ("not-proven", "this project has no checks"))
        self.recipe("small", RECIPE + CHECK * 65)
        self.fault(self.ask(self.tree({"base/code.c": "2"})), "more than 64 checks")

    def test_a_check_has_the_version_of_its_own_files(self):
        version = [self.ask(self.tree(changes))["rows"][-1].split(" ")[5] for changes in ({"base/code.c": "2"}, {"base/code.c": "3"}, {"base/code.c": "2", "check.sh": "true\n"})]
        self.assertEqual((version[0] == version[1], version[0] == version[2]), (True, False))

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

    def test_two_projects_have_their_own_recipe_and_box(self):
        self.recipe("other", RECIPE.replace("memory 0.001", "memory 0.002") + CHECK)
        tree = self.tree({"base/code.c": "2"})
        for project in ("small", "other", "small"):
            self.assertEqual(self.ask(tree, project=project)["verdict"], "green")
        self.assertEqual(["--memory=2000000" in words for words in self.calls("run")], [False, True, False])

    def test_an_avoided_machine_hands_the_order_on(self):
        tree = self.tree({"base/code.c": "2"})
        whole = self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).stdout
        (self.room / "told").write_text(whole.replace("machine 3", "machine 5"), encoding="utf-8")
        self.settings(f"other 5 cat {self.room}/told\n")
        self.assertIn("\nmachine 5\n", self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).stdout)
        self.assertEqual(self.ask(tree)["verdict"], "green")
        for text in (whole[:-9], whole.replace(self.key, "e" * 64), ""):
            (self.room / "told").write_text(text, encoding="utf-8")
            self.fault(self.ask(tree, avoid="8"), "machine 5 gave no whole answer")
        for old, new in (("covered 2", "covered 1"), ("required 2\ncovered 2", "required 0\ncovered 0"), ("reds 0\ntouched 1\nchecks 1\n", "reds 1\ntouched 1\nchecks 1\nred 5 x\nsays y\n")):
            self.assertIn(old, whole)
            (self.room / "told").write_text(whole.replace(old, new), encoding="utf-8")
            self.fault(self.ask(tree, avoid="8"), "machine 5 gave no whole answer")
        (self.room / "told").write_text(whole.replace("\nengine ", "\nengine 0")[:].replace(self.said["small"][3], self.said["small"][3][:-1]), encoding="utf-8")
        self.fault(self.ask(tree, avoid="8"), "machine 5 answered with another engine")
        (self.room / "told").write_text(whole.replace("class judge", "class quick"), encoding="utf-8")
        self.assertEqual(self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).returncode, 5)
        looks = self.order(tree, avoid="8", use="look", targets="pack:base", required=text_digest("pack:base"))
        (self.room / "told").write_text(whole.replace(whole.splitlines()[1], f"key {self.key}").replace(*self.said["small"][3::2]), encoding="utf-8")
        self.assertEqual(self.tool("answer", str(self.room / "settings"), text=looks).returncode, 5)
        self.order(tree, avoid="8")
        for verdict, code in (("red", 1), ("not-proven", 3), ("machine-fault", 4)):
            (self.room / "told").write_text(whole.replace("verdict green", f"verdict {verdict}"), encoding="utf-8")
            self.assertEqual(self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).returncode, code)

    def begin(self, order, path=None):
        """An answer that is still being made."""
        environment = {**os.environ, "BOX_ROOM": str(self.room), "PATH": f"{path or self.room}:{os.environ['PATH']}"}
        proc = subprocess.Popen([sys.executable, "-I", "-B", str(TOOL), "answer", str(self.room / "settings")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env=environment)
        self.addCleanup(proc.wait)
        self.addCleanup(proc.stdout.close)
        proc.stdin.write(order)
        proc.stdin.close()
        return proc

    def until(self, proc, found):
        while not found() and proc.poll() is None:
            time.sleep(0.05)

    def test_a_stop_is_a_machine_fault_and_ends_the_box(self):
        proc = self.begin(self.order(self.tree({"base/code.c": "2", "engine.sh": "sleep 30\n"})))
        self.until(proc, self.boxes)
        time.sleep(0.3)
        proc.send_signal(signal.SIGTERM)
        self.assertIn("not covered stopped\n", proc.stdout.read())
        self.assertEqual((proc.wait(), self.boxes()), (4, []))

    def test_two_at_once_never_share_a_slot(self):
        tree = self.tree({"base/code.c": "2", "engine.sh": f"while [ ! -f {self.room}/go ]; do sleep 0.05; done\n{GREEN}"})
        first = self.begin(self.order(tree))
        self.until(first, self.boxes)
        self.fault(self.ask(tree), "no free box")
        (self.room / "go").touch()
        self.assertIn("\nverdict green\n", first.stdout.read())
        self.assertEqual(first.wait(), 0)

    def test_a_stopped_checkout_does_not_block_the_slot(self):
        """A git that leaves its lock file, once with a stop and once with the death of buildhand, when the git itself lives on."""
        place, tools, real = self.room / "home/boxes/1", self.room / "tools", shutil.which("git")
        lock, waits = place / "git/index.lock", f"for n in $(seq 600); do [ -f {self.room}/go ] && exit 1; sleep 0.05; done"
        tools.mkdir()
        (tools / "git").write_text(f'#!/bin/sh\ncase "$*" in *read-tree*) touch {lock}; {waits};; esac\nexec {real} "$@"\n', encoding="utf-8")
        (tools / "git").chmod(0o755)
        tree = self.tree({"base/code.c": "2"})
        for number in (signal.SIGTERM, signal.SIGKILL):
            proc = self.begin(self.order(tree), tools)
            self.until(proc, lock.exists)
            proc.send_signal(number)
            proc.wait()
            self.assertTrue(lock.exists())
            if number == signal.SIGKILL:
                self.fault(self.ask(tree), "no free box")
            (self.room / "go").touch()
            with open(place / "lock", "a", encoding="ascii") as slot:
                fcntl.flock(slot, fcntl.LOCK_EX)  # until the last git has ended
            (self.room / "go").unlink()
            self.assertEqual(self.look(tree)["verdict"], "green")
            self.assertFalse(lock.exists())

    def test_a_long_log_says_that_it_was_cut(self):
        engine = "i=0; while [ $i -lt 170 ]; do printf '%0100000d\\n' 0; i=$((i + 1)); done\n" + GREEN
        answer = self.ask(self.tree({"base/code.c": "2", "engine.sh": engine}))
        log = (self.room / "home/logs" / answer["log"]).read_text(encoding="utf-8")
        self.assertTrue(log.endswith("the log was cut at 16000000 bytes\n") or log.endswith("the log was cut at 16000000 bytes"), log[-100:])


if __name__ == "__main__":
    unittest.main()
