#!/usr/bin/env python3
"""buildhand with an invented project: which tree is built, which names must be green, and what lies there."""

import fnmatch
import os
import pathlib
import re
import shutil
import subprocess
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

from kit import CHECK, GREEN, Kit, RECIPE, TOOL, ZEROS, text_digest  # noqa: E402


class TreesTest(Kit):
    def test_a_text_matters_only_when_its_package_names_it(self):
        named = self.tree({"base/PACK": "notes.md"})
        for base, touched in ((self.base, "0"), (named, "1")):
            more = {"base/PACK": "notes.md"} if base == named else {}
            self.assertEqual(self.ask(self.tree({**more, "base/notes.md": "2"}), "pack:base pack:user" if more else "pack:base", against=base.ljust(64, "0"))["touched"], touched)

    def test_an_update_of_the_tool_does_not_reach_a_build_that_runs(self):
        """The engine of the second mode is the one whose digest stands in the answer."""
        tool = self.room / "tool"
        shutil.copytree(TOOL.parent, tool)
        engine = f'cat {self.room}/home/boxes/1/hand/hand.py > {self.room}/seen-$1\necho "changed = 1" > {tool}/engines/hand.py\nshift\n{GREEN}'
        said = subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "say", str(self.room / "settings"), "small"], capture_output=True, text=True, check=True).stdout.split()
        order = self.order(self.tree({"base/code.c": "2", "engine.sh": engine}), modes="release+san", engine=said[3])
        ran = subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "answer", str(self.room / "settings")], input=order, capture_output=True, text=True, env={**os.environ, "BOX_ROOM": str(self.room)}, check=False)
        self.assertEqual(self.good(self.read(ran))["engine"], said[3])
        right = (TOOL.parent / "engines/hand.py").read_bytes()
        self.assertEqual([(self.room / f"seen-{mode}").read_bytes() == right for mode in ("release", "san")], [True, True])
        self.assertEqual(self.builds()[0].count(f"{os.path.realpath(self.room)}/home/boxes/1/hand:/hand:ro"), 1)
        again = subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "say", str(self.room / "settings"), "small"], capture_output=True, text=True, check=True).stdout.split()
        self.assertEqual((again[1], again[3] == said[3], again[5] == said[5]), (said[1], False, False))
        for name in ("buildhand", "reading.py"):
            with open(tool / name, "a", encoding="utf-8") as file:
                file.write("\n")
            before, again = again, subprocess.run([sys.executable, "-I", "-B", str(tool / "buildhand"), "say", str(self.room / "settings"), "small"], capture_output=True, text=True, check=True).stdout.split()
            self.assertEqual((again[1], again[3] == before[3], again[5] == before[5]), (before[1], False, False), name)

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
        self.good(self.ask(tree))
        changes = (lambda: ((copy / "link").unlink(), (copy / "link").symlink_to("deep/same")), lambda: (copy / "deep/rule").write_text("2", encoding="utf-8"),
                   lambda: (copy / "more").touch(), lambda: (copy / "deep/rule").chmod(0o755))
        for change in changes:
            beside.write_text(self.tool("digest", str(copy)).stdout, encoding="utf-8")
            change()
            self.fault(self.ask(tree), "does not have the digest beside it")
        self.assertEqual(len(self.builds()), 1)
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
        for path in (".gitattributes", "lib/a/.gitattributes", ".buckconfig.local", ".buckconfig.d", ".buckconfig.d/any", ".buckconfig.d/deep/any", "BUCK.v2", "lib/a/BUCK.v2", "PACKAGE", "lib/PACKAGE", "BUCK_TREE", "lib/BUCK_TREE", "lib/a/own.bzl"):
            self.assertTrue(any(fnmatch.fnmatchcase(path, rule) for rule in rules), path)
        self.assertFalse(any(fnmatch.fnmatchcase(path, rule) for rule in rules for path in ("BUCK", "lib/a/BUCK", ".buckconfig", ".github/ci/local.buckconfig", ".buckroot")))

    def test_nothing_of_buildhand_takes_a_name_of_the_tree(self):
        tree = self.tree({"..git.new": "2"})
        self.good(self.ask(self.tree({"..git.new": "2", "base/code.c": "2"}), against=tree.ljust(64, "0")))

    def test_a_tree_with_a_link_is_a_machine_fault(self):
        self.tree({"base/code.c": "2"})
        self.git("update-index", "--add", "--cacheinfo", f"120000,{self.git('hash-object', '-w', '--stdin', data='../rules')},user/link.c")
        self.fault(self.ask(self.git("write-tree")), "the tree holds the link user/link.c")

    def test_a_file_that_git_wrote_with_other_bytes_is_a_machine_fault(self):
        crlf, words = "* text eol=crlf\n", "user/PACK does not lie here as the tree has it"
        tree = self.tree({"base/code.c": "2"})
        self.good(self.look(tree))
        attributes = self.room / "home/boxes/1/git/info/attributes"
        attributes.parent.mkdir(exist_ok=True)
        attributes.write_text(crlf, encoding="utf-8")
        other = self.tree({"base/code.c": "3", "user/PACK": "needs base\nneeds more\n"})
        self.fault(self.look(other), words)
        attributes.unlink()
        for asked in (other, tree):
            self.good(self.look(asked))
        self.recipe("small", (RECIPE + CHECK).replace(" .gitattributes */.gitattributes", ""))
        hidden = self.tree({"base/code.c": "2", "user/.gitattributes": "PACK text eol=crlf\n"})
        self.fault(self.ask(hidden, "pack:base pack:far pack:user"), words)
        self.good(self.look(tree))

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
        self.good(self.ended(proc))
        roles = {f"GIT_{role}_{what}" for role in ("AUTHOR", "COMMITTER") for what in ("NAME", "EMAIL", "DATE")}
        heard = set(re.findall(r"^(?:export|declare -x) (\w+)", seen.read_text(encoding="utf-8"), re.M)) - {"PWD", "OLDPWD", "SHLVL", "_"}
        self.assertEqual(heard, {"PATH", "HOME", "GIT_CONFIG_NOSYSTEM", "GIT_ATTR_NOSYSTEM", "GIT_INDEX_FILE", *roles})

    def test_the_list_is_the_changed_packages_and_one_step_up(self):
        lists = {"parents": "pack:base pack:user", "folder": "pack:base"}
        for kind, names in lists.items():
            self.good(self.ask(self.tree({"base/code.c": "2"}), names, kind=kind))
        self.fault(self.ask(self.tree({"base/code.c": "2"}), "pack:base"), "not the list")
        notes = {"other.txt": "no package holds other.txt, so no test may reach that", "rules": "the tree changes rules, by which everything is built, so nothing was built"}
        for changes, against, names in (({"base/code.c": "2"}, self.base, "pack:base pack:user"), ({"notes.md": "2"}, self.base, "pack:base"),
                                        ({"base/notes.md": "2"}, self.base, "pack:base"), ({"other.txt": "2"}, self.base, "pack:base"),
                                        ({"user/notes.md": "2", "user/PACK": "needs base notes.md"}, self.base, "pack:far pack:user"),
                                        ({"rules": "2"}, self.base, "pack:base pack:far pack:user"), ({}, "", "pack:base pack:far pack:user"),
                                        ({"base/PACK": None, "base/code.c": None, "base/seen.h": None}, self.base, "pack:user")):
            answer = self.ask(self.tree(changes), kind="required", required=ZEROS, against=against.ljust(64, "0"))
            self.assertEqual((answer["verdict"], answer["code"], answer["required"], answer["log"]), ("green", 5, str(len(names.split())), text_digest(names)))
            self.assertEqual(answer["not covered"], "; ".join([*[said for name, said in notes.items() if name in changes], "nothing was built, the log is the list", "this is a look and decides about no landing"]))
            self.assertEqual((self.room / "home/logs" / answer["log"]).read_text(encoding="utf-8"), names)

    def test_a_look_builds_only_the_names_it_asks_for(self):
        answer = self.look(self.tree({"base/code.c": "2"}), "pack:far")
        self.assertEqual(self.good(answer)["required"], "1")
        self.fault(self.look(self.tree({}), "other:far"), "no engine")

    def test_an_avoided_machine_hands_the_order_on(self):
        tree = self.tree({"base/code.c": "2"})
        whole = self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).stdout
        (self.room / "told").write_text(whole.replace("machine 3", "machine 5"), encoding="utf-8")
        self.settings(f"other 5 cat {self.room}/told\n")
        self.assertIn("\nmachine 5\n", self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).stdout)
        self.good(self.ask(tree))
        self.assertIn("\nverdict not-proven\n", whole)
        whole = whole.replace("verdict not-proven", "verdict green")
        (self.room / "told").write_text(whole, encoding="utf-8")
        self.assertEqual(self.tool("answer", str(self.room / "settings"), text=self.order(tree, avoid="8")).returncode, 0)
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


if __name__ == "__main__":
    unittest.main()
