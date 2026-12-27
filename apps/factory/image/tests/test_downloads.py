import hashlib
import importlib.machinery
import importlib.util
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest
import urllib.request

PROGRAM = pathlib.Path(__file__).resolve().parent.parent / "factory-downloads"
RIGHT = hashlib.sha256(b"right").hexdigest()
OTHER = hashlib.sha256(b"other").hexdigest()


def program():
    loader = importlib.machinery.SourceFileLoader("factory_downloads", str(PROGRAM))
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
    loader.exec_module(module)
    return module


def rule(url, total, prefix=""):
    return f'fetched_tree(\n    name = "one",\n    {prefix}url = "{url}",\n    {prefix}sha256 = "{total}",\n)\n'


class Downloads(unittest.TestCase):
    def setUp(self):
        sys.dont_write_bytecode = True
        self.module = program()
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        base = pathlib.Path(self.folder.name)
        self.gate, self.store = base / "gate", base / "store"
        (self.gate / "toolchains").mkdir(parents=True)
        self.store.mkdir()
        self.build = self.gate / "toolchains" / "BUCK"
        subprocess.run(["git", "init", "-q", base], check=True)

    def ignored(self):
        words = ["git", "-C", self.gate.parent, "config", "--get", "submodule.gate.ignore"]
        return subprocess.run(words, capture_output=True, text=True, check=False).stdout.strip()

    def keep(self, total, name, text):
        (self.store / total).mkdir()
        (self.store / total / name).write_text(text)

    def test_a_stored_download_is_named_and_its_sum_stays(self):
        self.build.write_text(rule("https://example.org/a/tree.tar.xz", RIGHT) + rule("https://example.org/b/more.deb", OTHER, "overlay_"))
        self.keep(RIGHT, "tree.tar.xz", "right")
        self.keep(OTHER, "more.deb", "other")
        self.assertEqual(self.module.offer(self.gate, self.store), 1)
        self.assertEqual(self.build.read_text(), rule(f"http://127.0.0.1:8792/{RIGHT}/tree.tar.xz", RIGHT)
                         + rule(f"http://127.0.0.1:8792/{OTHER}/more.deb", OTHER, "overlay_"))
        self.assertEqual(self.module.offer(self.gate, self.store), 0)

    def test_a_download_that_is_not_there_keeps_its_address(self):
        text = rule("https://example.org/a/tree.tar.xz", RIGHT)
        self.build.write_text(text)
        self.keep(OTHER, "tree.tar.xz", "other")
        self.assertEqual(self.module.offer(self.gate, self.store), 0)
        self.assertEqual(self.build.read_text(), text)

    def test_a_folder_of_another_kind_changes_and_starts_nothing(self):
        text = rule("https://example.org/a/tree.tar.xz", RIGHT)
        self.build.write_text(text)
        (self.store / "llvm.tar").write_text("tree")
        done = subprocess.run([PROGRAM, "serve", self.gate, self.store], capture_output=True, text=True, timeout=30, check=False)
        self.assertEqual((done.returncode, done.stdout, done.stderr), (0, "", ""))
        self.assertEqual(self.build.read_text(), text)
        self.assertEqual(self.ignored(), "")

    def test_the_server_gives_the_stored_bytes(self):
        self.keep(RIGHT, "tree", "right")
        self.module.PORT = 18792
        self.module.subprocess = Started(self)
        self.assertEqual(self.module.serve(self.gate, self.store), 0)
        self.assertEqual(self.ignored(), "dirty")
        with urllib.request.urlopen(f"http://127.0.0.1:18792/{RIGHT}/tree", timeout=10) as answer:
            self.assertEqual(answer.read(), b"right")

    def fetch(self, body):
        self.build.write_text(rule("https://example.org/a/tree", RIGHT))
        tools = self.gate.parent / "tools"
        tools.mkdir(exist_ok=True)
        curl = tools / "curl"
        curl.write_text(f'#!/bin/sh\nwhile [ "$1" != -o ]; do shift; done\nprintf %s "{body}" > "$2"\n')
        curl.chmod(0o755)
        environment = dict(os.environ, PATH=f"{tools}:/usr/bin:/bin")
        done = subprocess.run([sys.executable, "-I", "-B", PROGRAM, "fetch", self.gate, self.store], env=environment, capture_output=True, timeout=30, check=False)
        return done.returncode, sorted(str(path.relative_to(self.store)) for path in self.store.rglob("*") if path.is_file())

    def test_a_download_is_kept_only_with_its_sum(self):
        self.assertEqual(self.fetch("wrong"), (1, []))
        self.assertEqual(self.fetch("right"), (0, [f"{RIGHT}/tree"]))
        self.assertEqual(self.fetch("wrong"), (0, [f"{RIGHT}/tree"]))
        (self.store / RIGHT / "tree").write_text("changed")
        self.assertEqual(self.fetch("right"), (0, [f"{RIGHT}/tree"]))
        self.assertEqual((self.store / RIGHT / "tree").read_text(), "right")

    def test_the_mounted_store_is_not_searched_for_build_files(self):
        inside = self.gate / "toolchains" / "prefetched" / "BUCK"
        inside.parent.mkdir()
        inside.write_text(rule("https://example.org/a/tree", RIGHT))
        self.keep(RIGHT, "tree", "right")
        self.assertEqual(self.module.offer(self.gate, self.store), 0)


class Started:
    DEVNULL = subprocess.DEVNULL
    run = staticmethod(subprocess.run)

    def __init__(self, case):
        self.case = case

    def Popen(self, words, **options):
        child = subprocess.Popen(words, **options)
        self.case.addCleanup(child.wait)
        self.case.addCleanup(child.terminate)
        return child


if __name__ == "__main__":
    unittest.main()
