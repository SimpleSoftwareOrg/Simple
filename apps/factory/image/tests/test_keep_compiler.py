import fcntl
import os
import pathlib
import shutil
import subprocess
import tempfile
import time
import unittest

IMAGE = pathlib.Path(__file__).resolve().parent.parent
KEEP = IMAGE / "simple" / "keep-compiler.sh"
RULE = 'fetched_tree(\n    name = "llvm",\n    url = "https://example.org/llvm",\n)\n'
VERIFY = 'import pathlib, sys\ntree, manifest = map(pathlib.Path, sys.argv[2:4])\nsys.exit((tree / "clang").read_text() != manifest.read_text())\n'
DOCKER = '''#!/bin/sh
echo "$1" >> "$SAID"
case "$1" in
  ps) cat "$BOXES" ;;
  run)
    [ ! -e "$SAID.refuse" ] || exit 125
    for word in "$@"; do case "$word" in --volume=*:/cache) cache="${word#--volume=}"; cache="${cache%:/cache}" ;; esac; done
    mkdir "$cache/tree"; printf %s "$GIVES" > "$cache/tree/clang" ;;
esac
'''


class Keep(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(subprocess.run, ["chmod", "-R", "u+w", folder.name], check=False)
        self.base = pathlib.Path(folder.name)
        self.store, self.work, self.gate, self.main = (self.base / name for name in ("store", "work", "gate", "main"))
        for each in (self.store, self.work, self.base / "tools", self.gate / "toolchains"):
            each.mkdir(parents=True)
        (self.base / "tools" / "docker").write_text(DOCKER)
        (self.base / "tools" / "docker").chmod(0o755)
        (self.base / "boxes").write_text("")
        self.env = dict(os.environ, PATH=f"{self.base / 'tools'}:/usr/bin:/bin", SAID=str(self.base / "said"), BOXES=str(self.base / "boxes"), GIVES="one",
                        KEEP_URL=str(self.main), KEEP_FREE_GB="0", GIT_CONFIG_GLOBAL="/dev/null", GIT_CONFIG_COUNT="1",
                        GIT_CONFIG_KEY_0="protocol.file.allow", GIT_CONFIG_VALUE_0="always")
        for name, text in (("BUCK", RULE), ("fetch.bzl", "rule"), ("llvm.manifest", "one"), ("verify_tree.py", VERIFY)):
            (self.gate / "toolchains" / name).write_text(text)
        self.git(self.gate, "init", "-q", "-b", "main")
        self.commit(self.gate)
        self.git(self.base, "init", "-q", "-b", "main", self.main)
        self.git(self.main, "submodule", "--quiet", "add", self.gate, "gate")
        self.commit(self.main)

    def git(self, where, *words):
        subprocess.run(["git", "-C", where, *words], env=self.env, check=True, capture_output=True, timeout=30)

    def old(self, name):
        week = time.time() - 8 * 86400
        os.utime(self.store / "trees" / f"{name}.main", (week, week))

    def commit(self, where, *words):
        self.git(where, "add", "-A")
        self.git(where, "-c", "user.name=a", "-c", "user.email=a@example.org", "commit", "-q", "-m", "one", *words)

    def pin(self, name, text):
        (self.gate / "toolchains" / name).write_text(text)
        self.commit(self.gate)
        self.git(self.main / "gate", "pull", "-q", "origin", "main")
        self.commit(self.main)

    def keep(self, **more):
        done = subprocess.run([KEEP, self.store, self.work, "image"], env=dict(self.env, **more), capture_output=True, text=True, timeout=60, check=False)
        state = self.work / "state"
        return done.returncode, state.read_text().strip() if state.exists() else ""

    def trees(self):
        return sorted(path.name for path in (self.store / "trees").glob("*") if path.is_dir())

    def runs(self):
        said = self.base / "said"
        return said.read_text().split().count("run") if said.exists() else 0

    def test_the_compiler_of_main_is_laid_once(self):
        code, state = self.keep()
        self.assertEqual((code, len(self.trees())), (0, 1))
        self.assertEqual(state, f"is there: {self.trees()[0]}")
        self.assertEqual(self.keep(KEEP_FREE_GB="999999"), (0, state))
        self.assertEqual(self.runs(), 1)

    def test_a_new_pin_gets_its_own_and_the_old_one_stays(self):
        self.keep()
        old = self.trees()
        self.pin("fetch.bzl", "another rule")
        code, state = self.keep()
        self.assertEqual((code, self.runs(), len(self.trees())), (0, 2, 2))
        self.assertNotIn(old[0], state)

    def test_an_old_one_goes_after_a_week_when_no_box_works(self):
        self.keep()
        old = self.trees()[0]
        self.pin("fetch.bzl", "another rule")
        self.keep()
        self.old(old)
        (self.base / "boxes").write_text("3f\n")
        self.keep()
        self.assertIn(old, self.trees())
        (self.base / "boxes").unlink()
        self.keep()
        self.assertIn(old, self.trees())
        (self.base / "boxes").write_text("")
        self.keep()
        self.assertEqual((old in self.trees(), len(self.trees())), (False, 1))
        self.old(self.trees()[0])
        self.keep()
        self.assertEqual(len(self.trees()), 1)

    def test_an_old_one_goes_before_the_room_is_measured(self):
        self.keep()
        old = self.trees()[0]
        self.pin("fetch.bzl", "another rule")
        self.assertIn("less than 999999 GB are free", self.keep(KEEP_FREE_GB="999999")[1])
        self.assertEqual(self.trees(), [old])
        self.old(old)
        self.assertIn("less than 999999 GB are free", self.keep(KEEP_FREE_GB="999999")[1])
        self.assertEqual(self.trees(), [])
        self.assertEqual((self.keep()[0], len(self.trees())), (0, 1))

    def test_what_it_did_not_lay_stays(self):
        self.keep()
        mine = self.store / "trees" / f"{self.trees()[0]}.main"
        mine.unlink()
        self.commit(self.main, "--allow-empty")
        (self.store / "trees" / "another").mkdir()
        self.keep()
        self.pin("fetch.bzl", "another rule")
        self.keep()
        self.assertEqual((mine.exists(), len(self.trees())), (False, 3))

    def test_a_changed_one_is_told_when_main_moves(self):
        self.keep()
        held = self.store / "trees" / self.trees()[0]
        held.chmod(0o755)
        (held / "clang").chmod(0o644)
        (held / "clang").write_text("two")
        self.commit(self.main, "--allow-empty")
        self.assertIn("not the one of the gate's list", self.keep()[1])
        self.git(self.main, "reset", "-q", "--hard", "HEAD~1")
        self.assertIn("not the one of the gate's list", self.keep()[1])

    def test_a_new_download_is_fetched_when_the_compiler_stays(self):
        self.keep()
        (self.gate / "third_party").mkdir()
        self.pin("../third_party/BUCK", f'http_archive(\n    url = "https://example.invalid/more",\n    sha256 = "{"ab" * 32}",\n)\n')
        self.assertRegex(self.keep()[1], "^MISSING since .*: a pinned download cannot be fetched, so builds")
        self.assertRegex(self.keep(KEEP_FREE_GB="999999")[1], "^MISSING since .*: less than 999999 GB are free, so builds")
        self.pin("fetch.bzl", "another rule")
        self.assertRegex(self.keep()[1], "^MISSING since .*: runs of Simple end at their start, because a pinned download")

    def test_the_week_begins_when_main_leaves(self):
        self.keep()
        old = self.trees()[0]
        self.old(old)
        self.pin("fetch.bzl", "another rule")
        self.keep()
        self.assertIn(old, self.trees())

    def test_what_a_killed_one_left_goes(self):
        self.keep()
        left = [self.work / "factory-compiler.abc", self.store / "trees" / "abc.gone"]
        for each in left:
            each.mkdir(mode=0o500)
        self.keep()
        self.assertEqual([each.exists() for each in left], [False, False])

    def test_a_gate_that_cannot_be_fetched_is_not_called_missing(self):
        self.keep()
        self.commit(self.main, "--allow-empty")
        self.gate.rename(self.base / "away")
        shutil.rmtree(self.work / "simple" / "gate")
        shutil.rmtree(self.work / "simple" / ".git" / "modules")
        self.assertRegex(self.keep()[1], "^UNKNOWN since .*: the gate of main cannot be fetched")
        (self.base / "away").rename(self.gate)
        self.pin("BUCK", RULE.replace("fetched_tree", "taken_tree"))
        self.assertRegex(self.keep()[1], "^MISSING since ")

    def test_a_state_that_cannot_be_written_is_no_old_one(self):
        self.keep()
        (self.work / "state.next").mkdir()
        self.assertEqual(self.keep(), (1, ""))

    def test_a_folder_that_is_not_there_is_an_error(self):
        self.work.rename(self.base / "work-away")
        self.assertEqual(self.keep(), (64, ""))
        (self.base / "work-away").rename(self.work)
        self.keep()
        self.store.rename(self.base / "away")
        self.assertRegex(self.keep()[1], "^MISSING since .*: runs of Simple end at their start, because there is no folder")

    def test_a_gate_that_moved_is_followed(self):
        self.keep()
        moved = self.base / "moved"
        self.gate.rename(moved)
        self.gate = moved
        self.git(self.main, "submodule", "--quiet", "set-url", "gate", moved)
        self.git(self.main, "submodule", "--quiet", "sync", "gate")
        self.pin("fetch.bzl", "another rule")
        self.assertEqual((self.keep()[0], len(self.trees())), (0, 2))

    def test_what_is_wrong_stands_in_the_state_until_it_is_right(self):
        (self.base / "said.refuse").touch()
        code, first = self.keep()
        self.assertEqual((code, self.trees()), (1, []))
        self.assertRegex(first, "^MISSING since .*: runs of Simple end at their start, because it was not unpacked")
        self.assertIn("less than 999999 GB are free", self.keep(KEEP_FREE_GB="999999")[1])
        (self.base / "said.refuse").unlink()
        self.assertIn("not the one of the gate's list", self.keep(GIVES="another")[1])
        self.assertEqual(self.trees(), [])
        self.assertEqual(self.keep()[0], 0)
        self.assertFalse((self.work / "since").exists())

    def test_a_gate_that_names_its_compiler_in_another_way_is_told(self):
        self.pin("BUCK", RULE.replace("fetched_tree", "taken_tree"))
        self.assertIn("names its compiler in a new way", self.keep()[1])

    def test_a_main_that_cannot_be_read_changes_nothing(self):
        before = self.keep()[1]
        self.assertEqual(self.keep(KEEP_URL=str(self.base / "nothing")), (1, before))

    def test_two_at_once_do_not_disturb_each_other(self):
        with open(self.work / "lock", "w") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertEqual(self.keep(), (0, ""))
        self.assertEqual(self.runs(), 0)


if __name__ == "__main__":
    unittest.main()
