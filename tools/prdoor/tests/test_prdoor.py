"""Tests for tools/prdoor/prdoor against the real git and a local proc-receive hook."""

import json
import os
import pathlib
import signal
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "prdoor"

REPO_NAME = "org/repo"
ZERO_OID = "0" * 40
MAX_PR_NUMBER = 4294967295
MAX_PULL_REQUESTS = 10000
MAX_LIST_BYTES = 16 * 1024 * 1024

PRE_RECEIVE_HOOK = (
    "#!/bin/sh\n"
    "refused=0\n"
    "while IFS=' ' read -r old_oid new_oid ref_name || [ -n \"$old_oid\" ]; do\n"
    "  case \"$ref_name\" in\n"
    "    refs/for/?*)\n"
    "      ;;\n"
    "    *)\n"
    "      printf 'repohome: R24 direct push refused: %s\\n' \"$ref_name\" >&2\n"
    "      refused=1\n"
    "      ;;\n"
    "  esac\n"
    "done\n"
    "exit \"$refused\"\n"
)

PROC_RECEIVE_HOOK = """#!/usr/bin/env python3
import json
import pathlib
import re
import subprocess
import sys
import time

LOG = pathlib.Path({log_path!r})
HOME = pathlib.Path({home_path!r})
REFUSE_FILE = pathlib.Path({refuse_path!r})
BANNER_FILE = pathlib.Path({banner_path!r})
HOLD_DIR = pathlib.Path({hold_path!r})
ZERO = "0" * 40
PR_REF_RE = re.compile(r"^refs/for/latest/pr-([1-9][0-9]*)\\Z")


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
        sys.stdout.buffer.write(f"{{len(data) + 4:04x}}".encode("ascii") + data)
    sys.stdout.buffer.flush()


def next_version(number):
    prefix = f"refs/change/pr-{{number}}/"
    res = subprocess.run(
        ["git", "--git-dir=" + str(HOME), "for-each-ref", "--format=%(refname)", prefix],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        check=True,
    )
    highest = 0
    for line in res.stdout.splitlines():
        suffix = line[len(prefix):]
        if re.fullmatch(r"[1-9][0-9]*", suffix):
            value = int(suffix)
            if value > highest:
                highest = value
    return highest + 1


headers = []
while True:
    pkt = read_pkt()
    if pkt is None or pkt == b"":
        break
    headers.append(pkt.decode("utf-8", "replace").strip())

write_pkt(b"version=1\\n")
write_pkt(None)

commands = []
while True:
    pkt = read_pkt()
    if pkt is None or pkt == b"":
        break
    commands.append(pkt.decode("ascii").strip())

refusals = {{}}
if REFUSE_FILE.is_file():
    refusals = json.loads(REFUSE_FILE.read_text(encoding="utf-8"))

if BANNER_FILE.is_file():
    sys.stderr.write(BANNER_FILE.read_text(encoding="utf-8"))
    sys.stderr.flush()

with LOG.open("a", encoding="utf-8") as stream:
    for cmd in commands:
        stream.write(cmd + "\\n")

if len(commands) != 1:
    for cmd in commands:
        _, _, ref_name = cmd.split(" ", 2)
        write_pkt(f"ng {{ref_name}} one push offers one change\\n".encode("ascii"))
    write_pkt(None)
    sys.exit(0)

old_oid, new_oid, ref_name = commands[0].split(" ", 2)
if new_oid == ZERO:
    write_pkt(f"ng {{ref_name}} nothing can be deleted by a push\\n".encode("ascii"))
    write_pkt(None)
    sys.exit(0)

match = PR_REF_RE.fullmatch(ref_name)
if not match:
    write_pkt(f"ng {{ref_name}} the word must be item-N, pr-N or push-N\\n".encode("ascii"))
    write_pkt(None)
    sys.exit(0)

number = match.group(1)
key = f"pr-{{number}}"
if (HOLD_DIR / f"hold-{{key}}").is_file():
    (HOLD_DIR / f"started-{{key}}").write_text("")
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline and not (HOLD_DIR / "go").is_file():
        time.sleep(0.02)
if key in refusals:
    reason = refusals[key]
    write_pkt(f"ng {{ref_name}} {{reason}}\\n".encode("utf-8"))
    write_pkt(None)
    sys.exit(0)

version = next_version(number)
target = f"refs/change/pr-{{number}}/{{version}}"
subprocess.run(
    ["git", "--git-dir=" + str(HOME), "update-ref", target, new_oid],
    stdout=subprocess.PIPE,
    stderr=subprocess.PIPE,
    check=True,
)
write_pkt(f"ok {{ref_name}}\\n".encode("ascii"))
write_pkt(f"option refname {{target}}\\n".encode("ascii"))
write_pkt(None)
"""

WITHDRAW_SCRIPT = """#!/usr/bin/env python3
import json
import pathlib
import sys

LOG = pathlib.Path({log_path!r})
FAIL_FILE = pathlib.Path({fail_path!r})

args = sys.argv[1:]
with LOG.open("a", encoding="utf-8") as stream:
    stream.write(json.dumps(args) + "\\n")

if FAIL_FILE.is_file():
    sys.stderr.write("withdraw refused by policy\\n")
    sys.exit(1)
sys.exit(0)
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


def run_cmd(words, env=None, input_data=None, timeout=60):
    return subprocess.run(
        words,
        env=clean_env(env),
        input=input_data,
        stdin=None if input_data is not None else subprocess.DEVNULL,
        capture_output=True,
        text=True,
        timeout=timeout,
    )


def git_run(repo, *args, input_data=None, check=True):
    words = ["git", "--git-dir=" + str(repo), *args] if repo is not None else ["git", *args]
    res = run_cmd(words, input_data=input_data)
    if check and res.returncode != 0:
        raise AssertionError(f"git failed ({res.returncode}): {words}\n{res.stderr}")
    return res


def parse_decisions(stdout):
    rows = []
    for line in stdout.splitlines():
        parts = line.split("\t")
        if len(parts) != 4:
            raise AssertionError(f"malformed decision line: {line!r}")
        rows.append(tuple(parts))
    return rows


class PrdoorTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = pathlib.Path(temp.name)
        self.home = self.root / "home.git"
        self.mirror = self.root / "mirror.git"
        self.hook_log = self.root / "hook.log"
        self.refuse_file = self.root / "refuse.json"
        self.banner_file = self.root / "banner.txt"
        self.withdraw_log = self.root / "withdraw.log"
        self.withdraw_fail = self.root / "withdraw.fail"
        self.hold = self.root / "hold"
        self.hold.mkdir()
        self.hook = self.root / "proc-receive"
        self.withdraw = self.root / "withdraw-cmd"
        self.hook.write_text(
            PROC_RECEIVE_HOOK.format(
                log_path=str(self.hook_log),
                home_path=str(self.home),
                refuse_path=str(self.refuse_file),
                banner_path=str(self.banner_file),
                hold_path=str(self.hold),
            ),
            encoding="utf-8",
        )
        self.hook.chmod(0o755)
        self.withdraw.write_text(
            WITHDRAW_SCRIPT.format(
                log_path=str(self.withdraw_log),
                fail_path=str(self.withdraw_fail),
            ),
            encoding="utf-8",
        )
        self.withdraw.chmod(0o755)
        self._init_home()
        self._init_mirror()
        self.base = self._make_commit("base.txt", "base\n", None)
        git_run(self.mirror, "update-ref", "refs/heads/latest", self.base)

    def _init_home(self):
        git_run(
            None,
            "init",
            "--bare",
            "--object-format=sha1",
            "--ref-format=reftable",
            "--initial-branch=latest",
            str(self.home),
        )
        for key, value in (
            ("transfer.fsckobjects", "true"),
            ("receive.fsckobjects", "true"),
            ("receive.autogc", "false"),
            ("gc.auto", "0"),
            ("receive.denydeletes", "true"),
            ("receive.denynonfastforwards", "true"),
            ("receive.procreceiverefs", "refs/for/"),
            ("uploadpack.hiderefs", "refs/change/"),
        ):
            git_run(self.home, "config", "--local", key, value)
        hooks_dir = self.home / "hooks"
        hooks_dir.mkdir(exist_ok=True)
        pre = hooks_dir / "pre-receive"
        pre.write_text(PRE_RECEIVE_HOOK, encoding="utf-8")
        pre.chmod(0o755)
        os.symlink(self.hook, hooks_dir / "proc-receive")

    def _init_mirror(self):
        git_run(None, "init", "--bare", "--object-format=sha1", "--initial-branch=latest", str(self.mirror))

    def _make_commit(self, filename, content, parent):
        blob = git_run(self.mirror, "hash-object", "-w", "--stdin", input_data=content).stdout.strip()
        tree = git_run(self.mirror, "mktree", input_data=f"100644 blob {blob}\t{filename}\n").stdout.strip()
        args = ["commit-tree", tree, "-m", f"change {filename}"]
        if parent is not None:
            args.extend(["-p", parent])
        env = {
            "GIT_AUTHOR_NAME": "tester",
            "GIT_AUTHOR_EMAIL": "tester@example.invalid",
            "GIT_AUTHOR_DATE": "2026-01-01T00:00:00Z",
            "GIT_COMMITTER_NAME": "tester",
            "GIT_COMMITTER_EMAIL": "tester@example.invalid",
            "GIT_COMMITTER_DATE": "2026-01-01T00:00:00Z",
        }
        res = run_cmd(["git", "--git-dir=" + str(self.mirror), *args], env=env)
        self.assertEqual(res.returncode, 0, res.stderr)
        return res.stdout.strip()

    def _write_list(self, data, name="prs.json"):
        path = self.root / name
        if isinstance(data, (bytes, bytearray)):
            path.write_bytes(data)
        else:
            path.write_text(json.dumps(data), encoding="utf-8")
        return path

    def _run_prdoor(self, list_path, expected_count=None, withdraw_cmd=None, repo=REPO_NAME, home=None, mirror=None, env=None, script=SCRIPT):
        words = [
            sys.executable,
            "-I",
            "-B",
            str(script),
            "--list",
            str(list_path),
            "--mirror",
            str(self.mirror if mirror is None else mirror),
            "--home",
            str(self.home if home is None else home),
            "--repo",
            repo,
        ]
        if expected_count is not None:
            words.extend(["--expected-count", str(expected_count)])
        if withdraw_cmd is not None:
            words.extend(["--withdraw-cmd", str(withdraw_cmd)])
        return run_cmd(words, env=env)

    def _pr(self, number, head, branch="fix-topic", head_repository=REPO_NAME, draft=False, labels=None, title="Example fix"):
        entry = {
            "number": number,
            "head": head,
            "branch": branch,
            "head_repository": head_repository,
            "draft": draft,
            "title": title,
        }
        if labels is not None:
            entry["labels"] = labels
        return entry

    def _home_refs(self):
        out = git_run(self.home, "for-each-ref", "--format=%(refname) %(objectname)", "refs/change/").stdout
        refs = {}
        for line in out.splitlines():
            name, oid = line.split(" ", 1)
            refs[name] = oid
        return refs

    def _hook_commands(self):
        if not self.hook_log.exists():
            return []
        return [line for line in self.hook_log.read_text(encoding="utf-8").splitlines() if line]

    def _withdraw_calls(self):
        if not self.withdraw_log.exists():
            return []
        return [json.loads(line) for line in self.withdraw_log.read_text(encoding="utf-8").splitlines() if line]

    def _short_limit_script(self, seconds):
        text = SCRIPT.read_text(encoding="utf-8")
        line = "GIT_TIMEOUT_SECONDS = 50\n"
        self.assertEqual(text.count(line), 1)
        path = self.root / "prdoor-short"
        path.write_text(text.replace(line, f"GIT_TIMEOUT_SECONDS = {seconds}\n"), encoding="utf-8")
        return path

    def _stand_in_git(self, case_body):
        real_git = run_cmd(["sh", "-c", "command -v git"]).stdout.strip()
        self.assertTrue(real_git)
        folder = self.root / "stand-in"
        folder.mkdir(exist_ok=True)
        program = folder / "git"
        program.write_text(f'#!/bin/sh\ncase "$*" in\n{case_body}\nesac\nexec {real_git} "$@"\n', encoding="utf-8")
        program.chmod(0o755)
        return {"PATH": str(folder) + os.pathsep + os.environ.get("PATH", "")}

    def _wait_for(self, path):
        deadline = time.monotonic() + 40
        while not path.exists():
            self.assertLess(time.monotonic(), deadline, f"{path.name} did not appear")
            time.sleep(0.02)

    def test_the_same_head_is_offered_once(self):
        head_one = self._make_commit("one.txt", "one\n", self.base)
        head_two = self._make_commit("two.txt", "two\n", self.base)
        self.refuse_file.write_text(json.dumps({"pr-2": "busy right now"}), encoding="utf-8")

        prs = self._write_list([self._pr(1, head_one, "one"), self._pr(2, head_two, "two")])
        first = self._run_prdoor(prs, expected_count=2)
        self.assertEqual(first.returncode, 1, first.stdout + first.stderr)
        rows = parse_decisions(first.stdout)
        self.assertEqual(rows[0][0], "offered")
        self.assertEqual(rows[0][1], "pr-1")
        self.assertEqual(rows[1][0], "refused")
        self.assertEqual(rows[1][1], "pr-2")
        self.assertIn("busy right now", rows[1][3])
        self.assertEqual(self._home_refs(), {"refs/change/pr-1/1": head_one})
        self.assertEqual(len(self._hook_commands()), 2)

        self.refuse_file.unlink()
        prs_restart = self._write_list([self._pr(1, head_one, "one"), self._pr(2, head_two, "two")], name="prs2.json")
        second = self._run_prdoor(prs_restart, expected_count=2)
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        rows2 = parse_decisions(second.stdout)
        self.assertEqual(rows2[0][0], "known")
        self.assertEqual(rows2[0][1], "pr-1")
        self.assertEqual(rows2[1][0], "offered")
        self.assertEqual(rows2[1][1], "pr-2")
        self.assertEqual(self._home_refs(), {"refs/change/pr-1/1": head_one, "refs/change/pr-2/1": head_two})
        self.assertEqual(len(self._hook_commands()), 3)

        third = self._run_prdoor(prs_restart, expected_count=2)
        self.assertEqual(third.returncode, 0, third.stdout + third.stderr)
        rows3 = parse_decisions(third.stdout)
        self.assertEqual([r[0] for r in rows3], ["known", "known"])
        self.assertEqual(len(self._hook_commands()), 3)

        ls_remote = git_run(None, "ls-remote", str(self.home)).stdout
        self.assertNotIn("refs/change/", ls_remote)

    def test_a_new_head_is_a_new_version(self):
        head_a = self._make_commit("a.txt", "a\n", self.base)
        head_b = self._make_commit("a.txt", "b\n", head_a)

        first = self._run_prdoor(self._write_list([self._pr(7, head_a)]), expected_count=1)
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        self.assertEqual(parse_decisions(first.stdout)[0][0], "offered")
        self.assertEqual(self._home_refs(), {"refs/change/pr-7/1": head_a})

        same = self._run_prdoor(self._write_list([self._pr(7, head_a)]), expected_count=1)
        self.assertEqual(same.returncode, 0, same.stdout + same.stderr)
        self.assertEqual(parse_decisions(same.stdout)[0][0], "known")
        self.assertEqual(len(self._hook_commands()), 1)

        second = self._run_prdoor(self._write_list([self._pr(7, head_b)]), expected_count=1)
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertEqual(parse_decisions(second.stdout)[0][0], "offered")
        self.assertEqual(
            self._home_refs(),
            {"refs/change/pr-7/1": head_a, "refs/change/pr-7/2": head_b},
        )
        self.assertEqual(len(self._hook_commands()), 2)

        again_b = self._run_prdoor(self._write_list([self._pr(7, head_b)]), expected_count=1)
        self.assertEqual(again_b.returncode, 0, again_b.stdout + again_b.stderr)
        self.assertEqual(parse_decisions(again_b.stdout)[0][0], "known")
        self.assertEqual(len(self._hook_commands()), 2)

        stale_a = self._run_prdoor(self._write_list([self._pr(7, head_a)]), expected_count=1)
        self.assertEqual(stale_a.returncode, 0, stale_a.stdout + stale_a.stderr)
        self.assertEqual(parse_decisions(stale_a.stdout)[0][0], "known")
        self.assertEqual(len(self._hook_commands()), 2)

    def test_a_foreign_head_is_never_offered(self):
        head = self._make_commit("f.txt", "f\n", self.base)
        entries = [
            self._pr(10, head, branch="latest", head_repository="other-org/fork"),
            {"number": 11, "head": head, "branch": "main", "draft": False},
            self._pr(12, head, branch="fix-12", head_repository=""),
            self._pr(13, head, branch="fix-13", head_repository=None),
            self._pr(14, head, branch="fix-14", head_repository=123),
            self._pr(15, head, branch="fix-15", head_repository="org/repo "),
            self._pr(16, head, branch="fix-16", head_repository="Org/Repo"),
            self._pr(17, head, branch="fix-17", head_repository="other/repo\nfake"),
            self._pr(18, head, branch="fix-18", head_repository="other-org/fork", draft=True),
            self._pr(19, head, branch="fork/feature", head_repository=REPO_NAME),
        ]
        res = self._run_prdoor(self._write_list(entries), expected_count=len(entries))
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        rows = parse_decisions(res.stdout)
        self.assertEqual(len(rows), len(entries))
        for row in rows[:-1]:
            self.assertEqual(row[0], "foreign", f"expected foreign for {row}")
        self.assertEqual(rows[-1][0], "offered")
        self.assertEqual(rows[-1][1], "pr-19")
        self.assertEqual(self._home_refs(), {"refs/change/pr-19/1": head})
        self.assertEqual(len(self._hook_commands()), 1)
        self.assertIn("refs/for/latest/pr-19", self._hook_commands()[0])

    def test_a_list_that_was_cut_off_takes_nothing_back(self):
        head_one = self._make_commit("c1.txt", "1\n", self.base)
        head_two = self._make_commit("c2.txt", "2\n", self.base)
        setup = self._run_prdoor(
            self._write_list([self._pr(1, head_one), self._pr(2, head_two)]),
            expected_count=2,
        )
        self.assertEqual(setup.returncode, 0, setup.stdout + setup.stderr)

        short = self._write_list([self._pr(1, head_one)], name="short.json")
        res_missing = self._run_prdoor(short, expected_count=None, withdraw_cmd=self.withdraw)
        self.assertEqual(res_missing.returncode, 1)
        self.assertEqual(parse_decisions(res_missing.stdout)[-1][0], "list_incomplete")
        self.assertEqual(self._withdraw_calls(), [])

        res_diff = self._run_prdoor(short, expected_count=2, withdraw_cmd=self.withdraw)
        self.assertEqual(res_diff.returncode, 1)
        self.assertEqual(parse_decisions(res_diff.stdout)[-1][0], "list_incomplete")
        self.assertEqual(self._withdraw_calls(), [])

        malformed = self._write_list([self._pr(1, head_one), "bad-entry"], name="malformed.json")
        res_mal = self._run_prdoor(malformed, expected_count=2, withdraw_cmd=self.withdraw)
        self.assertEqual(res_mal.returncode, 1)
        rows_mal = parse_decisions(res_mal.stdout)
        self.assertIn("refused", [r[0] for r in rows_mal])
        self.assertEqual(rows_mal[-1][0], "list_incomplete")
        self.assertEqual(self._withdraw_calls(), [])

        bad_num = self._write_list([self._pr(1, head_one), self._pr(0, head_two)], name="badnum.json")
        res_badnum = self._run_prdoor(bad_num, expected_count=2, withdraw_cmd=self.withdraw)
        self.assertEqual(res_badnum.returncode, 1)
        self.assertEqual(parse_decisions(res_badnum.stdout)[-1][0], "list_incomplete")
        self.assertEqual(self._withdraw_calls(), [])

        dups = self._write_list([self._pr(1, head_one), self._pr(1, head_two)], name="dups.json")
        res_dups = self._run_prdoor(dups, expected_count=2, withdraw_cmd=self.withdraw)
        self.assertEqual(res_dups.returncode, 1)
        rows_dups = parse_decisions(res_dups.stdout)
        self.assertEqual(rows_dups[0][0], "refused")
        self.assertEqual(rows_dups[1][0], "refused")
        self.assertEqual(rows_dups[2][0], "list_incomplete")
        self.assertEqual(self._withdraw_calls(), [])

        self.assertIn("refs/change/pr-2/1", self._home_refs())

    def test_closed_pr_is_taken_back_when_list_is_complete(self):
        head_a = self._make_commit("w1.txt", "a\n", self.base)
        head_b = self._make_commit("w1.txt", "b\n", head_a)
        head_c = self._make_commit("w2.txt", "c\n", self.base)

        self.assertEqual(
            self._run_prdoor(self._write_list([self._pr(1, head_a), self._pr(2, head_c)]), expected_count=2).returncode,
            0,
        )
        self.assertEqual(
            self._run_prdoor(self._write_list([self._pr(1, head_b), self._pr(2, head_c)]), expected_count=2).returncode,
            0,
        )

        only_one = self._write_list([self._pr(1, head_b)], name="only1.json")
        pending = self._run_prdoor(only_one, expected_count=1)
        self.assertEqual(pending.returncode, 1)
        pending_rows = parse_decisions(pending.stdout)
        self.assertEqual(pending_rows[0][0], "known")
        self.assertEqual(pending_rows[1], ("withdraw_pending", "pr-2", head_c, "closed but no withdraw command given"))

        still_draft = self._write_list([self._pr(1, head_b, draft=True), self._pr(2, head_c, head_repository="other/fork")], name="still.json")
        res_still = self._run_prdoor(still_draft, expected_count=2, withdraw_cmd=self.withdraw)
        self.assertEqual(res_still.returncode, 0, res_still.stdout + res_still.stderr)
        self.assertEqual(self._withdraw_calls(), [])

        done = self._run_prdoor(only_one, expected_count=1, withdraw_cmd=self.withdraw)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        done_rows = parse_decisions(done.stdout)
        self.assertEqual(done_rows[1][0], "withdrawn")
        self.assertEqual(done_rows[1][1], "pr-2")
        self.assertEqual(done_rows[1][2], head_c)
        self.assertEqual(self._withdraw_calls(), [["pr-2.1", head_c, "no"]])

        self.withdraw_fail.write_text("1", encoding="utf-8")
        failed = self._run_prdoor(self._write_list([], name="empty.json"), expected_count=0, withdraw_cmd=self.withdraw)
        self.assertEqual(failed.returncode, 1)
        fail_rows = parse_decisions(failed.stdout)
        self.assertEqual(fail_rows, [("withdraw_failed", "pr-1", head_b, "withdraw refused by policy")])

        self.withdraw_fail.unlink()
        self.withdraw_log.unlink()
        empty_ok = self._run_prdoor(self._write_list([], name="empty2.json"), expected_count=0, withdraw_cmd=self.withdraw)
        self.assertEqual(empty_ok.returncode, 0, empty_ok.stdout + empty_ok.stderr)
        self.assertEqual(self._withdraw_calls(), [["pr-1.2", head_b, "no"]])

        for cmd in self._hook_commands():
            _, new_oid, _ = cmd.split(" ", 2)
            self.assertNotEqual(new_oid, ZERO_OID)

    def test_a_closed_version_is_taken_back_once(self):
        head_one = self._make_commit("t1.txt", "1\n", self.base)
        head_two = self._make_commit("t2.txt", "2\n", self.base)
        both = self._write_list([self._pr(1, head_one), self._pr(2, head_two)])
        self.assertEqual(self._run_prdoor(both, 2, self.withdraw).returncode, 0)
        git_run(self.home, "update-ref", "refs/heads/latest", head_one)

        closed = self._write_list([], name="closed.json")
        first = self._run_prdoor(closed, 0, self.withdraw)
        self.assertEqual(first.returncode, 0, first.stdout + first.stderr)
        self.assertEqual([row[:2] for row in parse_decisions(first.stdout)], [("withdrawn", "pr-1"), ("withdrawn", "pr-2")])
        for command in (self.withdraw, self.withdraw, None):
            later = self._run_prdoor(closed, 0, command)
            self.assertEqual((later.returncode, later.stdout, later.stderr), (0, "", ""))
        self.assertEqual(self._withdraw_calls(), [["pr-1.1", head_one, "no"], ["pr-2.1", head_two, "no"]])
        self.assertNotIn("refs/change/", git_run(None, "ls-remote", str(self.home)).stdout)

    def test_a_reopened_pull_request_is_offered_again(self):
        head_a = self._make_commit("r.txt", "a\n", self.base)
        head_b = self._make_commit("r.txt", "b\n", head_a)
        closed = self._write_list([], name="closed.json")
        for head in (head_a, head_b):
            self.assertEqual(self._run_prdoor(self._write_list([self._pr(6, head)]), 1).returncode, 0)
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)

        reopened = self._write_list([self._pr(6, head_b)], name="reopened.json")
        for kind in ("offered", "known"):
            res = self._run_prdoor(reopened, 1, self.withdraw)
            self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
            self.assertEqual([row[0] for row in parse_decisions(res.stdout)], [kind])
        self.assertEqual(self._home_refs()["refs/change/pr-6/3"], head_b)

        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        older = self._run_prdoor(self._write_list([self._pr(6, head_a)]), 1, self.withdraw)
        self.assertEqual(parse_decisions(older.stdout)[0][0], "offered")
        self.assertEqual(self._home_refs()["refs/change/pr-6/4"], head_a)
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        self.assertEqual(
            self._withdraw_calls(),
            [["pr-6.2", head_b, "no"], ["pr-6.3", head_b, "no"], ["pr-6.4", head_a, "no"]],
        )

    def test_a_mark_that_was_not_written_is_not_believed(self):
        head = self._make_commit("m.txt", "m\n", self.base)
        opened = self._write_list([self._pr(4, head)])
        self.assertEqual(self._run_prdoor(opened, 1).returncode, 0)
        closed = self._write_list([], name="closed.json")
        env = self._stand_in_git("*update-ref*withdrawn*) echo 'fatal: disk is full' >&2; exit 128;;")

        broken = self._run_prdoor(closed, 0, self.withdraw, env=env)
        self.assertEqual(broken.returncode, 1)
        row = parse_decisions(broken.stdout)[0]
        self.assertEqual(row[0], "withdraw_failed")
        self.assertIn("taken back, but not remembered", row[3])
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        self.assertEqual(self._withdraw_calls(), [["pr-4.1", head, "no"]] * 2)

    def test_known_names_the_version_that_waits(self):
        head = self._make_commit("k.txt", "k\n", self.base)
        opened = self._write_list([self._pr(6, head)])
        closed = self._write_list([], name="closed.json")
        self.assertEqual(self._run_prdoor(opened, 1).returncode, 0)
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        self.assertEqual(parse_decisions(self._run_prdoor(opened, 1).stdout)[0][0], "offered")
        for _ in range(2):
            later = self._run_prdoor(opened, 1)
            self.assertEqual(parse_decisions(later.stdout), [("known", "pr-6", head, "already offered at refs/change/pr-6/2")])
        self.assertEqual(self._withdraw_calls(), [["pr-6.1", head, "no"]])

    def test_a_version_that_was_taken_back_is_never_known_again(self):
        head_a = self._make_commit("k.txt", "a\n", self.base)
        head_b = self._make_commit("k.txt", "b\n", head_a)
        self.assertEqual(self._run_prdoor(self._write_list([self._pr(6, head_a)]), 1).returncode, 0)
        self.assertEqual(self._run_prdoor(self._write_list([]), 0, self.withdraw).returncode, 0)
        for head, kind in ((head_b, "offered"), (head_a, "offered"), (head_b, "known"), (head_a, "known")):
            res = self._run_prdoor(self._write_list([self._pr(6, head)]), 1)
            self.assertEqual((res.returncode, parse_decisions(res.stdout)[0][0]), (0, kind), res.stdout + res.stderr)
        self.assertEqual(self._home_refs()["refs/change/pr-6/3"], head_a)
        self.assertEqual(self._withdraw_calls(), [["pr-6.1", head_a, "no"]])

    def test_one_push_that_hangs_stops_no_other(self):
        head_one = self._make_commit("h1.txt", "1\n", self.base)
        head_two = self._make_commit("h2.txt", "2\n", self.base)
        prs = self._write_list([self._pr(1, head_one), self._pr(2, head_two)])
        (self.hold / "hold-pr-1").write_text("", encoding="utf-8")

        res = self._run_prdoor(prs, 2, script=self._short_limit_script(6))
        self.assertEqual(res.returncode, 1)
        self.assertEqual(
            parse_decisions(res.stdout),
            [("refused", "pr-1", head_one, "git timed out after 6 s"), ("offered", "pr-2", head_two, "refs/for/latest/pr-2")],
        )
        self.assertTrue((self.hold / "started-pr-1").exists())

        (self.hold / "go").write_text("", encoding="utf-8")
        time.sleep(1)
        self.assertEqual(self._home_refs(), {"refs/change/pr-2/1": head_two})
        after = self._run_prdoor(prs, 2)
        self.assertEqual([row[0] for row in parse_decisions(after.stdout)], ["offered", "known"])

    def test_one_git_that_fails_stops_no_other(self):
        head_one = self._make_commit("g1.txt", "1\n", self.base)
        head_two = self._make_commit("g2.txt", "2\n", self.base)
        prs = self._write_list([self._pr(1, head_one), self._pr(2, head_two)])
        cases = (
            (f"*cat-file*{head_one}*) exec sleep 60;;", "git timed out after 6 s"),
            (f"*cat-file*{head_one}*) echo odd >&2; exit 7;;", "failed (7): odd"),
            (f"*push*{head_one}*) echo odd >&2; exit 7;;", "failed (7): odd"),
        )
        script = self._short_limit_script(6)
        for body, reason in cases:
            with self.subTest(body=body):
                res = self._run_prdoor(prs, 2, env=self._stand_in_git(body), script=script)
                self.assertEqual(res.returncode, 1)
                rows = parse_decisions(res.stdout)
                self.assertEqual(rows[0][:3], ("refused", "pr-1", head_one))
                self.assertIn(reason, rows[0][3])
                self.assertIn(rows[1][0], ("offered", "known"))
        self.assertEqual(self._home_refs(), {"refs/change/pr-2/1": head_two})

    def test_a_withdraw_program_that_hangs_is_ended(self):
        head = self._make_commit("wh.txt", "w\n", self.base)
        self.assertEqual(self._run_prdoor(self._write_list([self._pr(1, head)]), 1).returncode, 0)
        program = self.root / "slow-withdraw"
        tidied = self.root / "tidied"
        program.write_text(f"#!/bin/sh\ntrap 'echo done > {tidied}; exit 1' TERM\nsleep 60 &\nwait\n", encoding="utf-8")
        program.chmod(0o755)
        res = self._run_prdoor(self._write_list([]), 0, program, script=self._short_limit_script(6))
        self.assertEqual(res.returncode, 1)
        self.assertEqual(
            parse_decisions(res.stdout),
            [("withdraw_failed", "pr-1", head, "withdraw command timed out after 6 s")],
        )
        self.assertEqual(tidied.read_text(encoding="utf-8"), "done\n")

        program.write_text("#!/bin/sh\ntrap '' TERM\nsleep 60\n", encoding="utf-8")
        begin = time.monotonic()
        deaf = self._run_prdoor(self._write_list([]), 0, program, script=self._short_limit_script(6))
        self.assertLess(time.monotonic() - begin, 40)
        self.assertEqual(parse_decisions(deaf.stdout)[0][0], "withdraw_failed")
        self.assertEqual(self._home_refs(), {"refs/change/pr-1/1": head})

    def _stop_between_two_pushes(self, number, expected_code):
        head_one = self._make_commit("s1.txt", "1\n", self.base)
        head_two = self._make_commit("s2.txt", "2\n", self.base)
        prs = self._write_list([self._pr(1, head_one), self._pr(2, head_two)])
        (self.hold / "hold-pr-2").write_text("", encoding="utf-8")
        said = self.root / "said.txt"
        words = [sys.executable, "-I", "-B", str(SCRIPT), "--list", str(prs), "--mirror", str(self.mirror)]
        words += ["--home", str(self.home), "--repo", REPO_NAME, "--expected-count", "2"]
        with said.open("w", encoding="utf-8") as stream:
            process = subprocess.Popen(words, stdin=subprocess.DEVNULL, stdout=stream, env=clean_env())
            try:
                self._wait_for(self.hold / "started-pr-2")
                process.send_signal(number)
                self.assertEqual(process.wait(timeout=30), expected_code)
            finally:
                process.kill()
                process.wait()
                (self.hold / "go").write_text("", encoding="utf-8")
        self.assertEqual(
            parse_decisions(said.read_text(encoding="utf-8")),
            [("offered", "pr-1", head_one, "refs/for/latest/pr-1")],
        )
        return prs, {"refs/change/pr-1/1": head_one, "refs/change/pr-2/1": head_two}

    def test_a_run_that_is_stopped_keeps_its_lines(self):
        prs, both = self._stop_between_two_pushes(signal.SIGTERM, 143)
        time.sleep(1)
        self.assertEqual(list(self._home_refs()), ["refs/change/pr-1/1"])
        second = self._run_prdoor(prs, 2)
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertEqual([row[0] for row in parse_decisions(second.stdout)], ["known", "offered"])
        self.assertEqual(self._home_refs(), both)

    def test_a_run_that_is_killed_keeps_its_lines(self):
        prs, both = self._stop_between_two_pushes(signal.SIGKILL, -signal.SIGKILL)
        deadline = time.monotonic() + 30
        while self._home_refs() != both:
            self.assertLess(time.monotonic(), deadline, "the push that was under way did not arrive")
            time.sleep(0.05)
        second = self._run_prdoor(prs, 2)
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertEqual([row[0] for row in parse_decisions(second.stdout)], ["known", "known"])
        self.assertEqual(self._home_refs(), both)

    def test_draft_is_not_offered(self):
        head = self._make_commit("d.txt", "d\n", self.base)
        res = self._run_prdoor(self._write_list([self._pr(3, head, draft=True)]), expected_count=1)
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(parse_decisions(res.stdout), [("draft", "pr-3", head, "draft pull request")])
        self.assertEqual(self._home_refs(), {})

        for bad_draft in ("yes", 1, None):
            res_bad = self._run_prdoor(self._write_list([self._pr(3, head, draft=bad_draft)]), expected_count=1)
            self.assertEqual(res_bad.returncode, 1)
            self.assertEqual(parse_decisions(res_bad.stdout)[0][0], "refused")

    def test_real_git_hook_offers_and_refuses(self):
        head_ok = self._make_commit("ok.txt", "ok\n", self.base)
        head_bad = self._make_commit("bad.txt", "bad\n", self.base)
        self.refuse_file.write_text(json.dumps({"pr-9": "hook says no (policy)"}), encoding="utf-8")

        res = self._run_prdoor(
            self._write_list([self._pr(8, head_ok, labels=["ready", "area-1"]), self._pr(9, head_bad)]),
            expected_count=2,
        )
        self.assertEqual(res.returncode, 1)
        rows = parse_decisions(res.stdout)
        self.assertEqual(rows[0][0], "offered")
        self.assertEqual(rows[0][1], "pr-8")
        self.assertEqual(rows[1][0], "refused")
        self.assertEqual(rows[1][1], "pr-9")
        self.assertEqual(rows[1][3], "hook says no (policy)")
        self.assertNotIn("skipped", (res.stdout + res.stderr).lower())

        direct = git_run(self.mirror, "push", "--", str(self.home), f"{head_ok}:refs/heads/latest", check=False)
        self.assertNotEqual(direct.returncode, 0)
        self.assertIn("R24 direct push refused", direct.stderr)

    def test_unsafe_names_and_data_are_refused(self):
        head = self._make_commit("u.txt", "u\n", self.base)
        marker = self.root / "pwned"

        bad_branches = [
            "",
            "-upload-pack=evil",
            "has space",
            "has\ttab",
            "has\nnewline",
            "has\x00nul",
            "has\x7fdel",
            "/leading",
            "trailing/",
            "a//b",
            "a..b",
            "a@{b}",
            "name.lock",
            "bad~1",
            "bad^1",
            "bad:1",
            "bad?1",
            "bad*1",
            "bad[1",
            "bad\\1",
            "a" * 256,
            f"$(touch {marker})",
            f";touch {marker}",
        ]
        for idx, branch in enumerate(bad_branches, 1):
            with self.subTest(branch=branch):
                res = self._run_prdoor(self._write_list([self._pr(idx, head, branch=branch)]), expected_count=1)
                self.assertEqual(res.returncode, 1)
                rows = parse_decisions(res.stdout)
                self.assertEqual(len(rows), 1)
                self.assertEqual(rows[0][0], "refused")
                self.assertIn("branch", rows[0][3])
                self.assertFalse(marker.exists())

        ok_all = self._run_prdoor(
            self._write_list([
                self._pr(50, head, branch="a" * 255),
                self._pr(150, head, labels=["b" * 128] * 64),
                self._pr(250, head, title="t" * 1024),
            ], name="ok_limits.json"),
            expected_count=3,
        )
        self.assertEqual(ok_all.returncode, 0, ok_all.stdout + ok_all.stderr)
        self.assertEqual([r[0] for r in parse_decisions(ok_all.stdout)], ["offered", "offered", "offered"])

        bad_labels = [
            [""],
            ["-flag"],
            ["has space"],
            ["has\ttab"],
            ["has\nline"],
            ["a" * 129],
            ["a"] * 65,
            [123],
            "not-a-list",
        ]
        for idx, labels in enumerate(bad_labels, 100):
            with self.subTest(labels=labels):
                res = self._run_prdoor(self._write_list([self._pr(idx, head, labels=labels)]), expected_count=None)
                self.assertEqual(res.returncode, 1)
                row = parse_decisions(res.stdout)[0]
                self.assertEqual(row[0], "refused")
                self.assertIn("label", row[3])

        for idx, title in enumerate(["bad\ntitle", "bad\x00title", "t" * 1025, 42], 200):
            with self.subTest(title_idx=idx):
                res = self._run_prdoor(self._write_list([self._pr(idx, head, title=title)]), expected_count=None)
                self.assertEqual(res.returncode, 1)
                row = parse_decisions(res.stdout)[0]
                self.assertEqual(row[0], "refused")
                self.assertIn("title", row[3])

        self.assertFalse(marker.exists())

    def test_limits_and_invalid_inputs_are_refused(self):
        head = self._make_commit("l.txt", "l\n", self.base)

        at_limit = self._run_prdoor(self._write_list([self._pr(MAX_PR_NUMBER, head)]), expected_count=1)
        self.assertEqual(at_limit.returncode, 0, at_limit.stdout + at_limit.stderr)

        for bad_num in (0, -1, True, "5", MAX_PR_NUMBER + 1):
            res = self._run_prdoor(self._write_list([self._pr(bad_num, head)]), expected_count=1)
            self.assertEqual(res.returncode, 1)
            self.assertEqual(parse_decisions(res.stdout)[0][0], "refused")

        for bad_head in ("a" * 39, "a" * 41, "A" * 40, "g" * 40, 123, None):
            res = self._run_prdoor(self._write_list([self._pr(40, bad_head)]), expected_count=1)
            self.assertEqual(res.returncode, 1)
            self.assertEqual(parse_decisions(res.stdout)[0][0], "refused")

        missing_oid = "f" * 40
        res_missing = self._run_prdoor(self._write_list([self._pr(41, missing_oid)]), expected_count=1)
        self.assertEqual(res_missing.returncode, 1)
        self.assertIn("missing in mirror", parse_decisions(res_missing.stdout)[0][3])

        blob_oid = git_run(self.mirror, "hash-object", "-w", "--stdin", input_data="just a blob\n").stdout.strip()
        res_blob = self._run_prdoor(self._write_list([self._pr(42, blob_oid)]), expected_count=1)
        self.assertEqual(res_blob.returncode, 1)
        self.assertIn("missing in mirror", parse_decisions(res_blob.stdout)[0][3])

        res_absent = self._run_prdoor(self.root / "absent.json", expected_count=0)
        self.assertEqual(res_absent.returncode, 1)
        self.assertIn("list file not found", res_absent.stderr)

        res_obj = self._run_prdoor(self._write_list(b"{}", name="obj.json"), expected_count=0)
        self.assertEqual(res_obj.returncode, 1)
        self.assertIn("JSON array", res_obj.stderr)

        res_utf8 = self._run_prdoor(self._write_list(b"\xff\xfe", name="badutf8.json"), expected_count=0)
        self.assertEqual(res_utf8.returncode, 1)
        self.assertIn("UTF-8", res_utf8.stderr)

        res_nan = self._run_prdoor(self._write_list(b'[{"number": NaN}]', name="nan.json"), expected_count=1)
        self.assertEqual(res_nan.returncode, 1)
        self.assertIn("invalid JSON constant", res_nan.stderr)

        res_deep = self._run_prdoor(self._write_list(b"[" * 200000, name="deep.json"), expected_count=0)
        self.assertEqual(res_deep.returncode, 1)
        self.assertIn("invalid JSON in list file", res_deep.stderr)

        dup_key = b'[{"number": 1, "head": "' + head.encode() + b'", "branch": "a", "head_repository": "org/repo", "head_repository": "evil/fork", "draft": false}]'
        res_dupkey = self._run_prdoor(self._write_list(dup_key, name="dupkey.json"), expected_count=1)
        self.assertEqual(res_dupkey.returncode, 1)
        self.assertIn("duplicate JSON key", res_dupkey.stderr)

        too_many = self._write_list([{}] * (MAX_PULL_REQUESTS + 1), name="toomany.json")
        res_many = self._run_prdoor(too_many, expected_count=0)
        self.assertEqual(res_many.returncode, 1)
        self.assertIn("limit is", res_many.stderr)
        self.assertEqual(self._run_prdoor(too_many, expected_count=MAX_PULL_REQUESTS + 1).returncode, 2)

        oversize = self.root / "oversize.json"
        with oversize.open("wb") as stream:
            stream.write(b"[" + b" " * MAX_LIST_BYTES + b"]")
        res_over = self._run_prdoor(oversize, expected_count=0)
        self.assertEqual(res_over.returncode, 1)
        self.assertIn("exceeds", res_over.stderr)

        good_list = self._write_list([self._pr(43, head)], name="good.json")
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, env={"PATH": ""}).returncode, 1)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, home=self.root / "no-home").returncode, 1)
        not_repo = self.root / "not-a-repo"
        not_repo.mkdir()
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, home=not_repo).returncode, 1)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, mirror=not_repo).returncode, 1)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, repo="-bad/repo").returncode, 2)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, repo="org/-bad").returncode, 1)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, repo="onlyname").returncode, 1)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, repo="org/repo ").returncode, 1)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, repo="../repo").returncode, 1)

        non_exec = self.root / "non-exec"
        non_exec.write_text("#!/bin/sh\n", encoding="utf-8")
        non_exec.chmod(0o644)
        self.assertEqual(self._run_prdoor(good_list, expected_count=1, withdraw_cmd=non_exec).returncode, 1)

        bad_count = run_cmd([
            sys.executable, "-I", "-B", str(SCRIPT),
            "--list", str(good_list),
            "--mirror", str(self.mirror),
            "--home", str(self.home),
            "--repo", REPO_NAME,
            "--expected-count", "-1",
        ])
        self.assertEqual(bad_count.returncode, 2)
        self.assertEqual(run_cmd([sys.executable, "-I", "-B", str(SCRIPT)]).returncode, 2)

    def test_unversioned_change_ref_counts_as_offered(self):
        plain_hook = self.root / "plain-proc-receive"
        plain_hook.write_text(
            "#!/usr/bin/env python3\n"
            "import pathlib, subprocess, sys\n"
            f"HOME = pathlib.Path({str(self.home)!r})\n"
            "def read_pkt():\n"
            "    h = sys.stdin.buffer.read(4)\n"
            "    if not h: return None\n"
            "    n = int(h, 16)\n"
            "    return b'' if n == 0 else sys.stdin.buffer.read(n - 4)\n"
            "def write_pkt(d):\n"
            "    sys.stdout.buffer.write(b'0000' if d is None else f'{len(d)+4:04x}'.encode() + d)\n"
            "    sys.stdout.buffer.flush()\n"
            "while True:\n"
            "    p = read_pkt()\n"
            "    if p is None or p == b'': break\n"
            "write_pkt(b'version=1\\n')\n"
            "write_pkt(None)\n"
            "cmds = []\n"
            "while True:\n"
            "    p = read_pkt()\n"
            "    if p is None or p == b'': break\n"
            "    cmds.append(p.decode('ascii').strip())\n"
            "_, new_oid, ref_name = cmds[0].split(' ', 2)\n"
            "target = 'refs/change/' + ref_name.rsplit('/', 1)[-1]\n"
            "subprocess.run(['git', '--git-dir=' + str(HOME), 'update-ref', target, new_oid], check=True)\n"
            "write_pkt(f'ok {ref_name}\\n'.encode())\n"
            "write_pkt(f'option refname {target}\\n'.encode())\n"
            "write_pkt(None)\n",
            encoding="utf-8",
        )
        plain_hook.chmod(0o755)
        proc_link = self.home / "hooks" / "proc-receive"
        proc_link.unlink()
        os.symlink(plain_hook, proc_link)

        head_a = self._make_commit("u1.txt", "a\n", self.base)
        head_b = self._make_commit("u1.txt", "b\n", head_a)
        git_run(self.home, "fetch", "--no-tags", str(self.mirror), f"{head_a}:refs/change/pr-5")
        git_run(self.home, "update-ref", "refs/change/item-5", head_a)
        git_run(self.home, "update-ref", "refs/change/57/2", head_a)
        git_run(self.home, "update-ref", "refs/change/pr-05", head_a)

        same = self._run_prdoor(self._write_list([self._pr(5, head_a)]), expected_count=1)
        self.assertEqual(same.returncode, 0, same.stdout + same.stderr)
        self.assertEqual(parse_decisions(same.stdout), [("known", "pr-5", head_a, "already offered at refs/change/pr-5")])
        self.assertEqual(self._hook_commands(), [])

        updated = self._run_prdoor(self._write_list([self._pr(5, head_b)]), expected_count=1)
        self.assertEqual(updated.returncode, 0, updated.stdout + updated.stderr)
        self.assertEqual(parse_decisions(updated.stdout)[0][0], "offered")
        self.assertEqual(self._home_refs()["refs/change/pr-5"], head_b)

        closed = self._write_list([], name="closed.json")
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).stdout, "")
        self.assertEqual(self._withdraw_calls(), [["pr-5.0", head_b, "no"]])
        env = self._stand_in_git("*update-ref*withdrawn*) echo 'fatal: disk is full' >&2; exit 128;;")
        stays = self._run_prdoor(self._write_list([self._pr(5, head_b)]), expected_count=1, env=env)
        self.assertEqual(stays.returncode, 1)
        row = parse_decisions(stays.stdout)[0]
        self.assertEqual(row[0], "offered")
        self.assertIn("the old mark stays", row[3])
        for kind in ("offered", "known"):
            reopened = self._run_prdoor(self._write_list([self._pr(5, head_b)]), expected_count=1)
            self.assertEqual(parse_decisions(reopened.stdout)[0][0], kind)

        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        git_run(self.home, "update-ref", "refs/change/pr-5", head_a)
        self.assertEqual(self._run_prdoor(closed, 0, self.withdraw).returncode, 0)
        self.assertEqual(self._withdraw_calls()[1:], [["pr-5.0", head_b, "no"], ["pr-5.0", head_a, "no"]])

    def test_long_push_rejection_reason_is_preserved(self):
        head = self._make_commit("long_refusal.txt", "x\n", self.base)
        reason_200 = "policy failure: " + ("x" * 173) + " END_MARKER"
        self.assertEqual(len(reason_200.encode("utf-8")), 200)
        self.banner_file.write_text("unrelated notice\n", encoding="utf-8")
        self.refuse_file.write_text(json.dumps({"pr-1234": reason_200}), encoding="utf-8")

        res = self._run_prdoor(self._write_list([self._pr(1234, head)]), expected_count=1)
        self.assertEqual(res.returncode, 1)
        rows = parse_decisions(res.stdout)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0][0], "refused")
        self.assertEqual(rows[0][1], "pr-1234")
        self.assertEqual(rows[0][3], reason_200)

    def test_control_separators_and_surrogates_are_handled(self):
        head_one = self._make_commit("cs1.txt", "1\n", self.base)
        head_two = self._make_commit("cs2.txt", "2\n", self.base)

        foreign_raw = (
            '['
            '{"number": 10, "head": "' + head_one + '", "branch": "ok", '
            '"head_repository": "other/fork\\u2028offered\\tpr-99\\t' + head_one + '\\tok", "draft": false},'
            '{"number": 11, "head": "' + head_one + '", "branch": "ok", '
            '"head_repository": "other/fork\\u0085fake", "draft": false},'
            '{"number": 12, "head": "' + head_one + '", "branch": "ok", '
            '"head_repository": "other/repo\\tfake", "draft": false},'
            '{"number": 13, "head": "' + head_one + '", "branch": "ok", '
            '"head_repository": "other/\\ud800fork", "draft": false},'
            '{"number": 14, "head": "' + head_two + '", "branch": "ok", '
            '"head_repository": "' + REPO_NAME + '", "draft": false}'
            ']'
        )
        res_foreign = self._run_prdoor(
            self._write_list(foreign_raw.encode("utf-8"), name="foreign_ctrl.json"),
            expected_count=5,
        )
        self.assertEqual(res_foreign.returncode, 0, res_foreign.stdout + res_foreign.stderr)
        raw_lines = res_foreign.stdout.splitlines()
        self.assertEqual(len(raw_lines), 5, raw_lines)
        rows = parse_decisions(res_foreign.stdout)
        self.assertEqual([r[0] for r in rows], ["foreign", "foreign", "foreign", "foreign", "offered"])
        self.assertIn("other/repo?fake", rows[2][3])
        for row in rows[:4]:
            for ch in ("\u2028", "\u0085", "\t", "\ud800"):
                self.assertNotIn(ch, row[3])

        bad_branches = [
            ('"a\\u009bb"', "c1-csi"),
            ('"a\\u0085b"', "c1-nel"),
            ('"a\\u2028b"', "line-sep"),
            ('"a\\u2029b"', "para-sep"),
            ('"\\ud800"', "high-surrogate"),
            ('"\\udc80"', "low-surrogate"),
        ]
        for idx, (branch_json, label) in enumerate(bad_branches, 20):
            with self.subTest(branch=label):
                payload = (
                    '['
                    '{"number": ' + str(idx) + ', "head": "' + head_one + '", "branch": ' + branch_json + ', '
                    '"head_repository": "' + REPO_NAME + '", "draft": false},'
                    '{"number": ' + str(idx + 50) + ', "head": "' + head_one + '", "branch": "ok-' + str(idx) + '", '
                    '"head_repository": "' + REPO_NAME + '", "draft": false}'
                    ']'
                )
                res = self._run_prdoor(
                    self._write_list(payload.encode("utf-8"), name=f"br_{idx}.json"),
                    expected_count=None,
                )
                self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
                parsed = parse_decisions(res.stdout)
                self.assertEqual(len(parsed), 3, parsed)
                self.assertEqual(parsed[0][0], "refused")
                self.assertIn("branch", parsed[0][3])
                self.assertEqual(parsed[1][0], "offered")
                self.assertEqual(parsed[2][0], "list_incomplete")

        bad_labels = [
            ('["a\\u009bb"]', "c1-csi"),
            ('["a\\u2028b"]', "line-sep"),
            ('["\\ud800"]', "high-surrogate"),
            ('["\\udc80"]', "low-surrogate"),
        ]
        for idx, (labels_json, label) in enumerate(bad_labels, 120):
            with self.subTest(label=label):
                payload = (
                    '[{"number": ' + str(idx) + ', "head": "' + head_one + '", "branch": "ok", '
                    '"head_repository": "' + REPO_NAME + '", "draft": false, "labels": ' + labels_json + '}]'
                )
                res = self._run_prdoor(
                    self._write_list(payload.encode("utf-8"), name=f"lb_{idx}.json"),
                    expected_count=1,
                )
                self.assertEqual(res.returncode, 1)
                parsed = parse_decisions(res.stdout)
                self.assertEqual(parsed[0][0], "refused")
                self.assertIn("label", parsed[0][3])

        bad_titles = [
            ('"t\\u009bm"', "c1-csi"),
            ('"t\\u2028m"', "line-sep"),
            ('"t\\u2029m"', "para-sep"),
            ('"\\ud800"', "high-surrogate"),
            ('"\\udc80"', "low-surrogate"),
        ]
        for idx, (title_json, label) in enumerate(bad_titles, 220):
            with self.subTest(title=label):
                payload = (
                    '[{"number": ' + str(idx) + ', "head": "' + head_one + '", "branch": "ok", '
                    '"head_repository": "' + REPO_NAME + '", "draft": false, "title": ' + title_json + '}]'
                )
                res = self._run_prdoor(
                    self._write_list(payload.encode("utf-8"), name=f"tt_{idx}.json"),
                    expected_count=1,
                )
                self.assertEqual(res.returncode, 1)
                parsed = parse_decisions(res.stdout)
                self.assertEqual(parsed[0][0], "refused")
                self.assertIn("title", parsed[0][3])

    def test_untested_readme_rules(self):
        head = self._make_commit("ur.txt", "u\n", self.base)
        good_list = self._write_list([self._pr(30, head)], name="ur.json")

        # MAX_REPO_BYTES = 255 boundary
        repo_255 = "o/" + ("r" * 253)
        repo_256 = "o/" + ("r" * 254)
        self.assertEqual(len(repo_255.encode("utf-8")), 255)
        self.assertEqual(len(repo_256.encode("utf-8")), 256)
        list_255 = self._write_list([self._pr(31, head, head_repository=repo_255)], name="r255.json")
        res_255 = self._run_prdoor(list_255, expected_count=1, repo=repo_255)
        self.assertEqual(res_255.returncode, 0, res_255.stdout + res_255.stderr)
        res_256 = self._run_prdoor(good_list, expected_count=1, repo=repo_256)
        self.assertEqual(res_256.returncode, 1)
        self.assertIn("255", res_256.stderr)

        # Control characters in --repo (non-whitespace, so has_whitespace alone does not catch them)
        for bad_repo in ("org/re\x01po", "org/re\x9bpo"):
            res_repo_ctrl = run_cmd([
                sys.executable, "-I", "-B", str(SCRIPT),
                "--list=" + str(good_list),
                "--mirror=" + str(self.mirror),
                "--home=" + str(self.home),
                "--repo=" + bad_repo,
                "--expected-count=1",
            ])
            self.assertEqual(res_repo_ctrl.returncode, 1)
            self.assertIn("invalid --repo:", res_repo_ctrl.stderr)

        # Paths starting with '-' or containing control characters (using --flag=value so validate_path runs)
        for flag in ("--list=-bad.json", "--mirror=-bad", "--home=-bad", "--withdraw-cmd=-bad"):
            args = [
                sys.executable, "-I", "-B", str(SCRIPT),
                "--list=" + str(good_list),
                "--mirror=" + str(self.mirror),
                "--home=" + str(self.home),
                "--repo=" + REPO_NAME,
            ]
            name = flag.split("=", 1)[0]
            args = [a for a in args if not a.startswith(name + "=")]
            args.append(flag)
            res_dash = run_cmd(args)
            self.assertEqual(res_dash.returncode, 1, f"{flag}: {res_dash.stdout}{res_dash.stderr}")
            self.assertIn("must not start with '-'", res_dash.stderr)

        res_path_ctrl = run_cmd([
            sys.executable, "-I", "-B", str(SCRIPT),
            "--list=" + str(self.root / "bad\x1flist.json"),
            "--mirror=" + str(self.mirror),
            "--home=" + str(self.home),
            "--repo=" + REPO_NAME,
        ])
        self.assertEqual(res_path_ctrl.returncode, 1)
        self.assertIn("control characters", res_path_ctrl.stderr)

        # Failed git for-each-ref on --home is never treated as empty
        real_git = run_cmd(["sh", "-c", "command -v git"]).stdout.strip()
        self.assertTrue(real_git)
        fake_bin = self.root / "fakebin"
        fake_bin.mkdir()
        git_wrap = fake_bin / "git"
        git_wrap.write_text(
            "#!/bin/sh\n"
            "for arg in \"$@\"; do\n"
            "  if [ \"$arg\" = \"for-each-ref\" ]; then\n"
            "    printf 'fatal: cannot read refs\\n' >&2\n"
            "    exit 128\n"
            "  fi\n"
            "done\n"
            f"exec {real_git!r} \"$@\"\n",
            encoding="utf-8",
        )
        git_wrap.chmod(0o755)
        res_broken = self._run_prdoor(
            good_list,
            expected_count=1,
            env={"PATH": str(fake_bin) + os.pathsep + os.environ.get("PATH", "")},
        )
        self.assertEqual(res_broken.returncode, 1)
        self.assertEqual(res_broken.stdout, "")
        self.assertIn("for-each-ref", res_broken.stderr)


if __name__ == "__main__":
    unittest.main()
