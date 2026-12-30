"""Tests for tools/repohome/repohome against the real git. No network, no leftover folders."""

import os
import pathlib
import stat
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "repohome"

TEST_PROC_RECEIVE = """#!/usr/bin/env python3
import pathlib
import sys

LOG = pathlib.Path({log_path!r})

def read_pkt():
    head = sys.stdin.buffer.read(4)
    if not head:
        return None
    length = int(head, 16)
    if length == 0:
        return b""
    return sys.stdin.buffer.read(length - 4)

def write_pkt(data):
    if data is None:
        sys.stdout.buffer.write(b"0000")
    else:
        sys.stdout.buffer.write(f"{{len(data) + 4:04x}}".encode() + data)
    sys.stdout.buffer.flush()

headers = []
while True:
    pkt = read_pkt()
    if pkt is None or pkt == b"":
        break
    headers.append(pkt)

write_pkt(b"version=1\\n")
write_pkt(None)

commands = []
while True:
    pkt = read_pkt()
    if pkt is None or pkt == b"":
        break
    commands.append(pkt)

with LOG.open("ab") as stream:
    stream.write(b"HEADERS:" + b"|".join(headers) + b"\\n")
    for cmd in commands:
        stream.write(b"CMD:" + cmd)

for cmd in commands:
    old_oid, new_oid, ref_name = cmd.decode("ascii").strip().split(" ", 2)
    name = ref_name.rsplit("/", 1)[-1]
    write_pkt(f"ok {{ref_name}}\\n".encode("ascii"))
    write_pkt(f"option refname refs/change/{{name}}\\n".encode("ascii"))
write_pkt(None)
"""


def clean_env(extra=None):
    env = {
        "PATH": os.environ.get("PATH", ""),
        "LC_ALL": "C",
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_TERMINAL_PROMPT": "0",
    }
    if extra:
        env.update(extra)
    return env


def run_cmd(words, cwd=None, env=None, input_data=None, timeout=60):
    return subprocess.run(
        words,
        cwd=cwd,
        env=clean_env(env),
        input=input_data,
        stdin=None if input_data is not None else subprocess.DEVNULL,
        capture_output=True,
        text=True,
        timeout=timeout,
    )


def run_repohome(*args, env=None):
    return run_cmd([sys.executable, "-I", "-B", str(SCRIPT), *args], env=env)


def git_run(repo, *args, input_data=None, env=None, check=True):
    words = ["git", "--git-dir=" + str(repo), *args] if repo is not None else ["git", *args]
    res = run_cmd(words, input_data=input_data, env=env)
    if check and res.returncode != 0:
        raise AssertionError(f"git failed ({res.returncode}): {words}\n{res.stderr}")
    return res


def snapshot_dir(root):
    entries = {}
    for base, dirs, files in os.walk(root):
        dirs.sort()
        files.sort()
        base_path = pathlib.Path(base)
        rel_base = base_path.relative_to(root)
        st = base_path.lstat()
        entries[str(rel_base)] = ("dir", stat.S_IMODE(st.st_mode), None)
        for name in files:
            path = base_path / name
            rel = str(path.relative_to(root))
            fst = path.lstat()
            if stat.S_ISLNK(fst.st_mode):
                entries[rel] = ("link", stat.S_IMODE(fst.st_mode), os.readlink(path))
            else:
                entries[rel] = ("file", stat.S_IMODE(fst.st_mode), path.read_bytes())
    return entries


class RepohomeTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = pathlib.Path(temp.name)
        self.hook_log = self.root / "hook.log"
        self.hook = self.root / "test-hook"
        self.hook.write_text(TEST_PROC_RECEIVE.format(log_path=str(self.hook_log)), encoding="utf-8")
        self.hook.chmod(0o755)
        self.repo = self.root / "home.git"

    def make_repo(self, repo=None, hook=None):
        target = self.repo if repo is None else repo
        chosen_hook = self.hook if hook is None else hook
        res = run_repohome("make", str(target), "--hook", str(chosen_hook))
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        return target

    def clone_and_commit(self, repo, name="work", filename="note.txt", content="hello\n"):
        work = self.root / name
        res = git_run(None, "clone", str(repo), str(work))
        self.assertEqual(res.returncode, 0, res.stderr)
        (work / filename).write_text(content, encoding="utf-8")
        git_run(None, "-C", str(work), "add", filename)
        git_run(
            None, "-C", str(work),
            "-c", "user.name=tester",
            "-c", "user.email=tester@example.invalid",
            "commit", "-m", "test commit",
        )
        return work

    def test_a_push_to_latest_is_refused(self):
        self.make_repo()
        before_latest = git_run(self.repo, "rev-parse", "refs/heads/latest").stdout.strip()
        before_good = git_run(self.repo, "rev-parse", "refs/heads/good").stdout.strip()
        work = self.clone_and_commit(self.repo)

        for target_ref in ("refs/heads/latest", "refs/heads/good", "refs/heads/other", "refs/tags/v1"):
            res = git_run(None, "-C", str(work), "push", str(self.repo), f"HEAD:{target_ref}", check=False)
            self.assertNotEqual(res.returncode, 0, f"push to {target_ref} should fail")
            self.assertIn("direct push refused", res.stderr)

        mixed = git_run(
            None, "-C", str(work), "push", str(self.repo),
            "HEAD:refs/for/latest/mix", "HEAD:refs/heads/latest", check=False,
        )
        self.assertNotEqual(mixed.returncode, 0)
        self.assertIn("direct push refused", mixed.stderr)

        self.assertEqual(git_run(self.repo, "rev-parse", "refs/heads/latest").stdout.strip(), before_latest)
        self.assertEqual(git_run(self.repo, "rev-parse", "refs/heads/good").stdout.strip(), before_good)
        self.assertEqual(git_run(self.repo, "show-ref", "refs/heads/other", check=False).returncode, 1)
        self.assertEqual(git_run(self.repo, "show-ref", "refs/tags/v1", check=False).returncode, 1)
        self.assertFalse(self.hook_log.exists(), "proc-receive hook must not run for refused pushes")

    def test_a_push_to_a_change_name_is_refused(self):
        self.make_repo()
        work = self.clone_and_commit(self.repo)

        for target_ref in ("refs/change/1", "refs/change/topic/2"):
            res = git_run(None, "-C", str(work), "push", str(self.repo), f"HEAD:{target_ref}", check=False)
            self.assertNotEqual(res.returncode, 0, f"push to {target_ref} should fail")
            self.assertIn("direct push refused", res.stderr)

        change_refs = git_run(self.repo, "for-each-ref", "refs/change/").stdout.strip()
        self.assertEqual(change_refs, "")
        self.assertFalse(self.hook_log.exists(), "proc-receive hook must not run for refs/change/")

    def test_an_offer_reaches_the_hook(self):
        self.make_repo()
        work = self.clone_and_commit(self.repo)
        commit_oid = git_run(None, "-C", str(work), "rev-parse", "HEAD").stdout.strip()

        res = git_run(None, "-C", str(work), "push", str(self.repo), "HEAD:refs/for/latest/offer-1", check=False)
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertIn("refs/change/offer-1", res.stderr)
        logged = self.hook_log.read_text(encoding="utf-8")
        self.assertIn("HEADERS:version=1", logged)
        self.assertIn(f"{commit_oid} refs/for/latest/offer-1", logged)

        bare_prefix = git_run(None, "-C", str(work), "push", str(self.repo), "HEAD:refs/for/", check=False)
        self.assertNotEqual(bare_prefix.returncode, 0)

    def test_a_fetch_hides_change_refs_and_clone_uses_one_address(self):
        self.make_repo()
        work = self.clone_and_commit(self.repo)
        change_oid = git_run(None, "-C", str(work), "rev-parse", "HEAD").stdout.strip()
        env_c = {
            "GIT_AUTHOR_NAME": "repohome", "GIT_AUTHOR_EMAIL": "repohome@example.invalid",
            "GIT_AUTHOR_DATE": "2026-01-01T00:00:00Z",
            "GIT_COMMITTER_NAME": "repohome", "GIT_COMMITTER_EMAIL": "repohome@example.invalid",
            "GIT_COMMITTER_DATE": "2026-01-01T00:00:00Z",
        }
        empty_tree = "4b825dc642cb6eb9a060e54bf8d69288fbee4904"
        hidden_oid = git_run(self.repo, "commit-tree", empty_tree, "-m", "hidden change", env=env_c).stdout.strip()
        git_run(self.repo, "update-ref", "refs/change/99", hidden_oid)

        ls_remote = git_run(None, "ls-remote", str(self.repo)).stdout
        self.assertIn("refs/heads/latest", ls_remote)
        self.assertIn("refs/heads/good", ls_remote)
        self.assertNotIn("refs/change/", ls_remote)

        second_clone = self.root / "clone-two"
        cl = git_run(None, "clone", str(self.repo), str(second_clone))
        self.assertEqual(cl.returncode, 0, cl.stderr)
        self.assertEqual(git_run(None, "-C", str(second_clone), "symbolic-ref", "--short", "HEAD").stdout.strip(), "latest")
        fetch_hidden = git_run(None, "-C", str(second_clone), "fetch", "origin", "refs/change/99", check=False)
        self.assertNotEqual(fetch_hidden.returncode, 0)
        self.assertNotEqual(change_oid, "")

    def test_a_broken_object_is_refused(self):
        self.make_repo()
        work = self.clone_and_commit(self.repo)
        empty_tree = "4b825dc642cb6eb9a060e54bf8d69288fbee4904"
        bad_text = f"tree {empty_tree}\nauthor missing-email\ncommitter a <a@example.invalid> 0 +0000\n\nbad\n"
        bad_oid = git_run(work / ".git", "hash-object", "-t", "commit", "--literally", "-w", "--stdin", input_data=bad_text).stdout.strip()

        before = snapshot_dir(self.repo)
        res = git_run(None, "-C", str(work), "push", str(self.repo), f"{bad_oid}:refs/for/latest/bad", check=False)
        after = snapshot_dir(self.repo)

        self.assertNotEqual(res.returncode, 0)
        self.assertIn("fsck", res.stderr.lower())
        self.assertEqual(before, after, "a broken object push must leave nothing behind")
        self.assertEqual(list((self.repo / "objects").glob("incoming*")), [])
        self.assertFalse(self.hook_log.exists())

    def test_too_large_a_push_is_refused(self):
        self.make_repo()
        work = self.clone_and_commit(self.repo, name="big-work")
        blob_path = work / "oversize.bin"
        blob_path.write_bytes(os.urandom(101 * 1024 * 1024))
        git_run(None, "-C", str(work), "add", "oversize.bin")
        blob_path.unlink()
        git_run(
            None, "-C", str(work),
            "-c", "user.name=tester",
            "-c", "user.email=tester@example.invalid",
            "commit", "-m", "oversize commit",
        )

        before = snapshot_dir(self.repo)
        res = git_run(None, "-C", str(work), "push", str(self.repo), "HEAD:refs/for/latest/big", check=False)
        after = snapshot_dir(self.repo)

        self.assertNotEqual(res.returncode, 0)
        self.assertIn("maximum allowed size", res.stderr.lower())
        self.assertEqual(before, after, "an oversized push must leave nothing behind")
        self.assertEqual(list((self.repo / "objects").glob("incoming*")), [])
        self.assertFalse(self.hook_log.exists())

    def test_tidy_keeps_reachable_and_young_and_drops_old(self):
        self.make_repo()
        env_c = {
            "GIT_AUTHOR_NAME": "repohome", "GIT_AUTHOR_EMAIL": "repohome@example.invalid",
            "GIT_AUTHOR_DATE": "2026-01-01T00:00:00Z",
            "GIT_COMMITTER_NAME": "repohome", "GIT_COMMITTER_EMAIL": "repohome@example.invalid",
            "GIT_COMMITTER_DATE": "2026-01-01T00:00:00Z",
        }
        empty_tree = "4b825dc642cb6eb9a060e54bf8d69288fbee4904"
        change_blob = git_run(self.repo, "hash-object", "-w", "--stdin", input_data="change-kept").stdout.strip()
        change_tree = git_run(self.repo, "mktree", input_data=f"100644 blob {change_blob}\tkeep.txt\n").stdout.strip()
        change_commit = git_run(self.repo, "commit-tree", change_tree, "-m", "change", env=env_c).stdout.strip()
        git_run(self.repo, "update-ref", "refs/change/1", change_commit)

        latest_commit = git_run(self.repo, "rev-parse", "refs/heads/latest").stdout.strip()
        good_commit = git_run(self.repo, "rev-parse", "refs/heads/good").stdout.strip()
        young_now = git_run(self.repo, "hash-object", "-w", "--stdin", input_data="young-now").stdout.strip()
        young_13d = git_run(self.repo, "hash-object", "-w", "--stdin", input_data="young-13d").stdout.strip()
        old_15d = git_run(self.repo, "hash-object", "-w", "--stdin", input_data="old-15d").stdout.strip()

        now = time.time()
        os.utime(self.repo / "objects" / young_13d[:2] / young_13d[2:], (now - 13 * 86400, now - 13 * 86400))
        os.utime(self.repo / "objects" / old_15d[:2] / old_15d[2:], (now - 15 * 86400, now - 15 * 86400))

        res = run_repohome("tidy", str(self.repo))
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)

        for oid, label in (
            (empty_tree, "empty tree"),
            (latest_commit, "latest commit"),
            (good_commit, "good commit"),
            (change_commit, "change commit"),
            (change_blob, "change blob"),
            (young_now, "young unreachable now"),
            (young_13d, "young unreachable 13d"),
        ):
            check = git_run(self.repo, "cat-file", "-e", oid, check=False)
            self.assertEqual(check.returncode, 0, f"{label} should still exist")

        gone = git_run(self.repo, "cat-file", "-e", old_15d, check=False)
        self.assertNotEqual(gone.returncode, 0, "15-day-old unreachable object should be removed")

    def test_check_passes_on_fresh_repo_and_changes_nothing(self):
        self.make_repo()
        before = snapshot_dir(self.repo)
        res = run_repohome("check", str(self.repo), "--hook", str(self.hook))
        after = snapshot_dir(self.repo)
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(before, after)

        fsck = git_run(self.repo, "fsck", "--full", "--strict")
        self.assertEqual(fsck.returncode, 0, fsck.stderr)

    def test_check_finds_each_setting(self):
        cases = [
            ("core.bare", lambda r: git_run(r, "config", "core.bare", "false")),
            ("core.repositoryformatversion", lambda r: git_run(r, "config", "core.repositoryformatversion", "0")),
            ("extensions.refstorage", lambda r: git_run(r, "config", "extensions.refstorage", "files")),
            ("extensions.objectformat", lambda r: git_run(r, "config", "extensions.objectformat", "sha256")),
            ("transfer.fsckobjects", lambda r: git_run(r, "config", "transfer.fsckobjects", "false")),
            ("transfer.fsckobjects", lambda r: git_run(r, "config", "--unset-all", "transfer.fsckobjects")),
            ("receive.fsckobjects", lambda r: git_run(r, "config", "receive.fsckobjects", "false")),
            ("receive.fsckobjects", lambda r: git_run(r, "config", "--unset-all", "receive.fsckobjects")),
            ("receive.maxinputsize", lambda r: git_run(r, "config", "receive.maxinputsize", "104857601")),
            ("receive.maxinputsize", lambda r: git_run(r, "config", "--unset-all", "receive.maxinputsize")),
            ("receive.autogc", lambda r: git_run(r, "config", "receive.autogc", "true")),
            ("gc.auto", lambda r: git_run(r, "config", "gc.auto", "100")),
            ("gc.pruneexpire", lambda r: git_run(r, "config", "gc.pruneexpire", "now")),
            ("receive.denydeletes", lambda r: git_run(r, "config", "receive.denydeletes", "false")),
            ("receive.denynonfastforwards", lambda r: git_run(r, "config", "receive.denynonfastforwards", "false")),
            ("receive.procreceiverefs", lambda r: git_run(r, "config", "receive.procreceiverefs", "refs/other/")),
            ("receive.procreceiverefs", lambda r: git_run(r, "config", "--add", "receive.procreceiverefs", "refs/heads/latest")),
            ("uploadpack.hiderefs", lambda r: git_run(r, "config", "uploadpack.hiderefs", "refs/other/")),
            ("uploadpack.hiderefs", lambda r: git_run(r, "config", "--add", "uploadpack.hiderefs", "refs/heads/good")),
            ("core.hookspath", lambda r: git_run(r, "config", "core.hookspath", str(self.root / "alt-hooks"))),
            ("HEAD", lambda r: git_run(r, "symbolic-ref", "HEAD", "refs/heads/good")),
            ("refs/heads/latest", lambda r: git_run(r, "update-ref", "-d", "refs/heads/latest")),
            ("refs/heads/good", lambda r: git_run(r, "update-ref", "-d", "refs/heads/good")),
            ("hooks/pre-receive", lambda r: (r / "hooks" / "pre-receive").unlink()),
            ("hooks/pre-receive", lambda r: (r / "hooks" / "pre-receive").chmod(0o644)),
            ("hooks/pre-receive", lambda r: (r / "hooks" / "pre-receive").chmod(0o601)),
            ("hooks/pre-receive", lambda r: (r / "hooks" / "pre-receive").write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")),
            ("hooks/proc-receive", lambda r: (r / "hooks" / "proc-receive").unlink()),
            ("hooks/proc-receive", lambda r: self.hook.chmod(0o644)),
            ("hooks/proc-receive", lambda r: (r / "hooks" / "proc-receive").unlink() or os.symlink(self.root / "gone-hook", r / "hooks" / "proc-receive")),
        ]
        for index, (expected_name, mutate) in enumerate(cases):
            with self.subTest(index=index, setting=expected_name):
                self.hook.chmod(0o755)
                target = self.root / f"check-{index}.git"
                self.make_repo(repo=target)
                mutate(target)
                before = snapshot_dir(target)
                res = run_repohome("check", str(target))
                after = snapshot_dir(target)
                self.assertEqual(res.returncode, 1, f"{expected_name}: expected exit 1, got {res.returncode}: {res.stdout}{res.stderr}")
                combined = res.stdout + res.stderr
                self.assertIn(expected_name, combined)
                self.assertEqual(before, after, f"check mutated repo for {expected_name}")

        self.hook.chmod(0o755)
        other_hook = self.root / "other-hook"
        other_hook.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
        other_hook.chmod(0o755)
        mismatch_repo = self.root / "mismatch.git"
        self.make_repo(repo=mismatch_repo)
        res = run_repohome("check", str(mismatch_repo), "--hook", str(other_hook))
        self.assertEqual(res.returncode, 1)
        self.assertIn("hooks/proc-receive", res.stdout + res.stderr)

    def test_check_rejects_includes_and_fsck_overrides(self):
        evil = self.root / "evil.cfg"
        evil.write_text(
            "[receive]\n"
            "\tfsckobjects = false\n"
            "\tmaxinputsize = 999999999\n"
            "\tautogc = true\n"
            "[core]\n"
            "\thookspath = /nonexistent-hooks\n"
            "[uploadpack]\n"
            "\thiderefs = !refs/change/\n",
            encoding="utf-8",
        )
        skip = self.root / "skip.list"
        skip.write_text("4b825dc642cb6eb9a060e54bf8d69288fbee4904\n", encoding="utf-8")

        cases = [
            (
                "include.path",
                lambda r: (r / "config").write_text(
                    (r / "config").read_text(encoding="utf-8") + f"\n[include]\n\tpath = {evil}\n",
                    encoding="utf-8",
                ),
            ),
            (
                "include.path",
                lambda r: (r / "config").write_text(
                    (r / "config").read_text(encoding="utf-8") + f"\n[Include]\n\tPath = {evil}\n",
                    encoding="utf-8",
                ),
            ),
            (
                "includeif.",
                lambda r: (r / "config").write_text(
                    (r / "config").read_text(encoding="utf-8") + f'\n[includeIf "gitdir:{r}"]\n\tpath = {evil}\n',
                    encoding="utf-8",
                ),
            ),
            (
                "receive.fsck.missingemail",
                lambda r: git_run(r, "config", "receive.fsck.missingEmail", "ignore"),
            ),
            (
                "receive.fsck.skiplist",
                lambda r: git_run(r, "config", "receive.fsck.skipList", str(skip)),
            ),
            (
                "transfer.fsck.missingemail",
                lambda r: git_run(r, "config", "transfer.fsck.missingEmail", "ignore"),
            ),
            (
                "transfer.fsck.skiplist",
                lambda r: git_run(r, "config", "transfer.fsck.skipList", str(skip)),
            ),
            (
                "extensions.worktreeconfig",
                lambda r: (
                    git_run(r, "config", "extensions.worktreeConfig", "true"),
                    (r / "config.worktree").write_text(
                        "[receive]\n"
                        "\tfsckobjects = false\n"
                        "\tmaxinputsize = 999999999\n"
                        "\tautogc = true\n"
                        "\tdenydeletes = false\n"
                        "\tdenynonfastforwards = false\n"
                        "[transfer]\n"
                        "\tfsckobjects = false\n"
                        "[core]\n"
                        "\thookspath = /nonexistent-hooks\n"
                        "[uploadpack]\n"
                        "\thiderefs = !refs/change/\n",
                        encoding="utf-8",
                    ),
                ),
            ),
            (
                "extensions.worktreeconfig",
                lambda r: git_run(r, "config", "extensions.worktreeConfig", "false"),
            ),
            (
                "extensions.worktreeconfig",
                lambda r: (r / "config").write_text(
                    (r / "config").read_text(encoding="utf-8") + "\n[extensions]\n\tworktreeConfig\n",
                    encoding="utf-8",
                ),
            ),
        ]
        for index, (expected_name, mutate) in enumerate(cases):
            with self.subTest(index=index, key=expected_name):
                target = self.root / f"forbid-{index}.git"
                self.make_repo(repo=target)
                mutate(target)
                before = snapshot_dir(target)
                res = run_repohome("check", str(target), "--hook", str(self.hook))
                after = snapshot_dir(target)
                self.assertEqual(res.returncode, 1, f"{expected_name}: expected exit 1, got {res.returncode}: {res.stdout}{res.stderr}")
                self.assertIn(expected_name, res.stdout + res.stderr)
                self.assertEqual(before, after, f"check mutated repo for {expected_name}")

    def test_check_rejects_hidden_names_set_in_other_sections(self):
        cases = [
            ("transfer.hiderefs", "[transfer]\n\thideRefs = !refs/change/\n", "refs/change/7", True),
            ("transfer.hiderefs", "[transfer]\n\thideRefs = refs/heads/good\n", "refs/heads/good", False),
            ("receive.hiderefs", "[receive]\n\thideRefs = refs/for/\n", "refs/change/7", False),
        ]
        for index, (expected_name, added, ref_name, listed) in enumerate(cases):
            with self.subTest(index=index, key=expected_name):
                target = self.root / f"hidden-{index}.git"
                self.make_repo(repo=target)
                git_run(target, "update-ref", "refs/change/7", "refs/heads/good")
                with (target / "config").open("a", encoding="utf-8") as stream:
                    stream.write(added)
                names = git_run(None, "ls-remote", str(target)).stdout.split()
                self.assertEqual(ref_name in names, listed, f"git reads {added!r} differently than expected")
                before = snapshot_dir(target)
                res = run_repohome("check", str(target), "--hook", str(self.hook))
                after = snapshot_dir(target)
                self.assertEqual(res.returncode, 1, f"{expected_name}: expected exit 1, got {res.returncode}: {res.stdout}{res.stderr}")
                self.assertEqual(res.stdout, f"{expected_name}: not allowed\n")
                self.assertEqual(before, after, f"check mutated repo for {expected_name}")

    def test_check_rejects_carriage_return_in_config_values(self):
        cases = [
            ("uploadpack.hiderefs", b"hiderefs = refs/change/", b'hiderefs = "refs/change/\r"'),
            ("receive.procreceiverefs", b"procreceiverefs = refs/for/", b'procreceiverefs = "refs/for/\r"'),
            ("transfer.fsckobjects", b"[transfer]\n\tfsckobjects = true", b'[transfer]\n\tfsckobjects = "true\r"'),
            ("receive.fsckobjects", b"[receive]\n\tfsckobjects = true", b'[receive]\n\tfsckobjects = "true\r"'),
            ("receive.maxinputsize", b"maxinputsize = 104857600", b'maxinputsize = "104857600\r"'),
            ("receive.autogc", b"autogc = false", b'autogc = "false\r"'),
            ("gc.pruneexpire", b"pruneexpire = 14.days.ago", b'pruneexpire = "14.days.ago\r"'),
            ("receive.denydeletes", b"denydeletes = true", b'denydeletes = "true\r"'),
        ]
        for index, (key_name, old_bytes, new_bytes) in enumerate(cases):
            with self.subTest(index=index, key=key_name):
                target = self.root / f"cr-{index}.git"
                self.make_repo(repo=target)
                cfg = target / "config"
                data = cfg.read_bytes()
                self.assertIn(old_bytes, data)
                cfg.write_bytes(data.replace(old_bytes, new_bytes, 1))
                before = snapshot_dir(target)
                res = run_repohome("check", str(target), "--hook", str(self.hook))
                after = snapshot_dir(target)
                self.assertEqual(res.returncode, 1, f"{key_name}: expected exit 1, got {res.returncode}: {res.stdout}{res.stderr}")
                self.assertIn(key_name, res.stdout + res.stderr)
                self.assertEqual(before, after, f"check mutated repo for {key_name}")

    def test_old_and_missing_git_are_refused(self):
        fake_bin = self.root / "fake-bin"
        fake_bin.mkdir()
        fake_git = fake_bin / "git"
        fake_git.write_text("#!/bin/sh\necho 'git version 2.44.9'\n", encoding="utf-8")
        fake_git.chmod(0o755)
        old_env = {"PATH": str(fake_bin) + os.pathsep + os.environ.get("PATH", "")}

        self.make_repo()
        for args in (
            ("make", str(self.root / "old.git"), "--hook", str(self.hook)),
            ("check", str(self.repo)),
            ("tidy", str(self.repo)),
        ):
            res = run_repohome(*args, env=old_env)
            self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
            self.assertIn("2.45", res.stderr)
            self.assertIn("2.44", res.stderr)

        empty_env = {"PATH": ""}
        res_missing = run_repohome("make", str(self.root / "miss.git"), "--hook", str(self.hook), env=empty_env)
        self.assertEqual(res_missing.returncode, 1)
        self.assertIn("not found", res_missing.stderr)

    def test_make_refuses_bad_arguments_and_cleans_up_on_failure(self):
        non_empty = self.root / "nonempty"
        non_empty.mkdir()
        marker = non_empty / "keep"
        marker.write_text("stay", encoding="utf-8")
        res = run_repohome("make", str(non_empty), "--hook", str(self.hook))
        self.assertEqual(res.returncode, 1)
        self.assertTrue(marker.exists())

        empty_dir = self.root / "empty-home.git"
        empty_dir.mkdir()
        self.make_repo(repo=empty_dir)
        self.assertEqual(run_repohome("check", str(empty_dir)).returncode, 0)

        a_file = self.root / "plain-file"
        a_file.write_text("x", encoding="utf-8")
        self.assertEqual(run_repohome("make", str(a_file), "--hook", str(self.hook)).returncode, 1)
        self.assertEqual(run_repohome("check", str(a_file)).returncode, 1)
        self.assertEqual(run_repohome("tidy", str(a_file)).returncode, 1)

        missing_dir = self.root / "missing.git"
        self.assertEqual(run_repohome("check", str(missing_dir)).returncode, 1)
        self.assertEqual(run_repohome("tidy", str(missing_dir)).returncode, 1)

        non_exec = self.root / "not-exec"
        non_exec.write_text("#!/bin/sh\n", encoding="utf-8")
        non_exec.chmod(0o644)
        self.assertEqual(run_repohome("make", str(self.root / "bad-hook.git"), "--hook", str(non_exec)).returncode, 1)
        self.assertFalse((self.root / "bad-hook.git").exists())

        self.assertEqual(run_repohome("make", str(self.root / "no-hook.git"), "--hook", str(self.root / "absent")).returncode, 1)
        self.assertFalse((self.root / "no-hook.git").exists())

        fail_bin = self.root / "fail-bin"
        fail_bin.mkdir()
        fail_git = fail_bin / "git"
        fail_git.write_text("#!/bin/sh\nif [ \"$1\" = version ]; then echo 'git version 2.45.0'; exit 0; fi\necho 'init boom' >&2\nexit 1\n", encoding="utf-8")
        fail_git.chmod(0o755)
        fail_env = {"PATH": str(fail_bin)}
        failed_target = self.root / "failed-create.git"
        res_fail = run_repohome("make", str(failed_target), "--hook", str(self.hook), env=fail_env)
        self.assertEqual(res_fail.returncode, 1)
        self.assertFalse(failed_target.exists(), "failed make must remove directory it created")

        existing_empty = self.root / "existing-empty.git"
        existing_empty.mkdir()
        res_fail_empty = run_repohome("make", str(existing_empty), "--hook", str(self.hook), env=fail_env)
        self.assertEqual(res_fail_empty.returncode, 1)
        self.assertTrue(existing_empty.exists(), "failed make must keep pre-existing empty directory")

        self.assertEqual(run_repohome().returncode, 2)


if __name__ == "__main__":
    unittest.main()
