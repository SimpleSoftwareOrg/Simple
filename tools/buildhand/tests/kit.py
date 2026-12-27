"""For the tests of buildhand: an invented project with a pretended box and small engines."""

import hashlib
import json
import os
import pathlib
import subprocess
import sys
import tempfile
import time
import types
import unittest

HERE = pathlib.Path(__file__).resolve().parent
TOOL = HERE.parent / "buildhand"
ZEROS, IMAGE = "0" * 64, "a" * 64
GAP = "the tests were not compared with main's"
RECIPE = f"""mirror small.git
image sha256:{IMAGE}
at /work
out out 1
keep 1
memory 0.001
alone 4 1 1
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
CHECK = "check names check.sh -- sh {judge}/check.sh {base}\n"
GREEN = 'for name; do case $name in pack:*) printf "hand\\tran\\t$name\\n";; esac; done\nprintf "hand\\tpeak\\t7000\\nhand\\tend\\n"\n'
FILES = {"base/PACK": "", "base/code.c": "1", "base/seen.h": "1", "user/PACK": "needs base\nneeds ...", "user/code.c": "1", "far/PACK": "needs user", "far/code.c": "1",
         "engine.sh": GREEN, "check.sh": "exit 0\n", "rules": "1"}


def text_digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


class Kit(unittest.TestCase):
    compared = False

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
        text = f"home {self.room}/home\nmachine 3\nboxes 1\nwait 0\ndocker {HERE}/box.py\ndoor {self.room}/door\nrecipes {self.recipes}\n{more}"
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
        self.key, self.main = text_digest(question), row["against"] != ZEROS and row["kind"] != "required"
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
        self.assertFalse(self.main and not self.compared and (answer["verdict"] == "green" or answer["verdict"] != "machine-fault" and GAP not in answer["not covered"]), answer)
        return {**answer, "rows": lines, "code": ran.returncode}

    def ended(self, proc):
        """The answer of an order that was begun."""
        return self.read(types.SimpleNamespace(stdout=proc.stdout.read(), stderr="", returncode=proc.wait()))

    def good(self, answer, *notes):
        """All that this order asked for is there and nothing is wrong: the only gap is the one that each order with a main line has, and it stands first."""
        look = ["this is a look and decides about no landing"] * (answer["class"] == "quick")
        self.assertEqual((answer["verdict"], answer["code"], answer["reds"], answer["covered"], answer["not covered"]), ("not-proven", 3, "0", answer["required"], "; ".join([GAP, *notes, *look])))
        self.assertNotEqual(answer["required"], "0")
        self.assertEqual([row for row in answer["rows"] if not row.startswith(("file ", "check green "))], [])
        return answer

    def calls(self, word):
        rows = [json.loads(line) for line in (self.room / "calls").read_text(encoding="utf-8").splitlines()]
        return [row for row in rows if row[0] == word]

    def builds(self):
        """The boxes that were started for a build, without those of one program."""
        return [row for row in self.calls("run") if row[1] == "-d"]

    def fault(self, answer, words):
        self.assertEqual((answer["verdict"], answer["reds"], answer["covered"], answer["checks"]), ("machine-fault", "0", "0", "0"))
        self.assertIn(words, answer["not covered"])

    def look(self, tree, names="pack:base pack:user", **more):
        return self.ask(tree, use="look", targets=names, required=text_digest(names), **more)

    def programs(self, stamp="", modes="release", **files):
        """A tree whose engine names these Python files as tests of pack:base, and the answer that is asked with `use`."""
        rows = "".join(f'printf "hand\\ttest\\tpack:base\\t{name}\\t{stamp and stamp + name}\\tfile\\tbase/{name}.py\\n"\n' for name in files)
        return self.tree({"base/code.c": "2", "engine.sh": rows + GREEN, **{f"base/{name}.py": text for name, text in files.items()}})

    FINE = "import unittest\nclass T(unittest.TestCase):\n    def test_x(self):\n        pass\nunittest.main()\n"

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
