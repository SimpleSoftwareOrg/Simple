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


VERIFY = """import pathlib, sys
tree, manifest = map(pathlib.Path, sys.argv[2:4])
sys.exit((tree / "clang").read_text() != manifest.read_text())
"""
COMPILER = "".join(f'fetched_tree(\n    name = "{name}",\n    url = "https://example.org/{name}",\n)\n' for name in ("llvm", "sysroot"))
NAME = hashlib.sha256("".join(hashlib.sha256(text.encode()).hexdigest() + "\n" for text in ("right", COMPILER, "rule")).encode()).hexdigest()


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
        self.assertEqual(self.fetch("wrong"), (1, [f"{RIGHT}/tree"]))
        self.assertEqual(self.fetch("right"), (0, [f"{RIGHT}/tree"]))
        self.assertEqual((self.store / RIGHT / "tree").read_text(), "right")

    def test_the_mounted_store_is_not_searched_for_build_files(self):
        inside = self.gate / "toolchains" / "prefetched" / "BUCK"
        inside.parent.mkdir()
        inside.write_text(rule("https://example.org/a/tree", RIGHT))
        self.keep(RIGHT, "tree", "right")
        self.assertEqual(self.module.offer(self.gate, self.store), 0)


    def compiler(self, kept):
        self.build.write_text(COMPILER)
        (self.gate / "toolchains" / "llvm.manifest").write_text("right")
        (self.gate / "toolchains" / "verify_tree.py").write_text(VERIFY)
        (self.gate / "toolchains" / "fetch.bzl").write_text("rule")
        self.keep(OTHER, "sysroot", "other")
        if kept is not None:
            self.lay(self.gate / "toolchains" / "prefetched", kept)

    def lay(self, store, kept):
        tree = store / "trees" / NAME
        tree.mkdir(parents=True)
        (tree / "clang").write_text(kept)

    def served(self):
        done = subprocess.run([sys.executable, "-I", "-B", PROGRAM, "serve", self.gate, self.store], capture_output=True, text=True, timeout=30, check=False)
        return done.returncode, done.stderr

    def test_the_unpacked_compiler_is_used_as_it_lies(self):
        self.compiler("right")
        self.assertTrue(self.module.point(self.gate))
        text = self.build.read_text()
        self.assertIn('load(":stored.bzl", "stored_tree")\n', text)
        self.assertIn(f'stored_tree(\n    name = "llvm",\n    tree = "prefetched/trees/{NAME}",\n    url', text)
        self.assertIn('fetched_tree(\n    name = "sysroot"', text)
        self.assertIn("TreeLibs", (self.gate / "toolchains" / "stored.bzl").read_text())
        self.assertTrue(self.module.point(self.gate))
        self.assertEqual(self.build.read_text(), text)

    def test_a_run_without_the_right_compiler_ends(self):
        self.compiler(None)
        code, said = self.served()
        self.assertEqual((code, self.build.read_text(), self.ignored()), (66, COMPILER, ""))
        self.assertIn(f"the unpacked compiler trees/{NAME} is missing", said)

    def test_a_compiler_that_lies_elsewhere_does_not_count(self):
        self.compiler(None)
        self.lay(self.store, "right")
        self.assertEqual(self.served()[0], 66)

    def test_a_run_with_a_changed_compiler_ends(self):
        self.compiler("wrong")
        self.assertEqual(self.served()[0], 66)
        self.assertEqual(self.build.read_text(), COMPILER)
        self.assertFalse((self.gate / "toolchains" / "stored.bzl").exists())


    def test_a_changed_rule_ends_the_run_though_the_manifest_is_the_same(self):
        for name, text in (("BUCK", COMPILER.replace("https://example.org/llvm", "https://example.org/other")), ("fetch.bzl", "another rule")):
            with self.subTest(name):
                self.setUp()
                self.compiler("right")
                (self.gate / "toolchains" / name).write_text(text)
                self.assertEqual(self.served()[0], 66)

    def test_a_gate_without_its_manifest_ends_the_run(self):
        self.compiler("right")
        (self.gate / "toolchains" / "llvm.manifest").unlink()
        self.assertEqual(self.served()[0], 66)
        self.assertEqual(self.build.read_text(), COMPILER)

    def test_a_link_in_the_store_ends_the_run(self):
        self.compiler("right")
        tree = self.gate / "toolchains" / "prefetched" / "trees" / NAME
        tree.rename(self.gate / "elsewhere")
        tree.symlink_to(self.gate / "elsewhere")
        self.assertEqual(self.served()[0], 66)

    def test_both_programs_give_the_folder_the_same_name(self):
        self.compiler("right")
        script = (PROGRAM.parent / "simple" / "unpack-compiler.sh").read_text()
        head = script[script.index('tools="$tree'):script.index("right() {")]
        words = ["bash", "-euc", head + 'echo "$place"', "unpack"]
        done = subprocess.run(words, env=dict(os.environ, tree=str(self.gate.parent), store="/store"), capture_output=True, text=True, timeout=30, check=False)
        self.assertEqual(done.stdout.strip(), f"/store/{self.module.place_of(self.gate)}")

    def test_a_gate_that_names_its_compiler_in_another_way_ends_the_run(self):
        self.compiler("right")
        place = self.module.place_of(self.gate)
        self.build.write_text(COMPILER.replace("fetched_tree(\n", "fetched_tree(  # moved\n"))
        trees = self.gate / "toolchains" / "prefetched"
        (trees / place).rename(trees / self.module.place_of(self.gate))
        code, said = self.served()
        self.assertEqual(code, 66)
        self.assertIn("names its compiler in another way", said)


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
