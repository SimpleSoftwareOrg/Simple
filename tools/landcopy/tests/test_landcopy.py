"""Tests for tools/landcopy/landcopy against the real git. No network, no leftover folders."""

import contextlib
import fcntl
import hashlib
import importlib.machinery
import importlib.util
import io
import json
import os
import pathlib
import shlex
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "landcopy"
ROOT = HERE.parents[2]
REAL_GITLEAKS = os.environ.get("LANDSCAN_GITLEAKS", "")
ZERO = "0" * 40
FIXED_TIME = "1767225600"

STAND_IN_GITLEAKS = r'''#!/usr/bin/env -S python3 -I -B
import json, os, re, sys
RULES = {"google-access-token": r"ya29\.[A-Za-z0-9_.-]{16,}", "github-pat": r"ghp_[0-9a-zA-Z]{36}",
         "private-key": r"-----BEGIN[ A-Z0-9_-]{0,100}PRIVATE KEY-----[\s\S]{64,}?KEY-----"}
text = sys.stdin.buffer.read().decode("utf-8", "ignore")
finds = []
for rule, pattern in RULES.items():
    for match in re.finditer(pattern, text):
        first, last = match.start(), match.end() - 1
        finds.append({"RuleID": rule, "StartLine": 1 + text.count("\n", 0, first), "EndLine": 1 + text.count("\n", 0, last)})
print(json.dumps(finds))
sys.exit(7 if finds else 0)
'''


def made_up_pat(seed):
    digest = hashlib.sha256(seed.encode("utf-8")).hexdigest()
    return "gh" + "p_" + (digest[:36])


def clean_env(extra=None):
    env = {
        "PATH": os.environ.get("PATH", "/usr/bin:/bin"),
        "LC_ALL": "C",
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_TERMINAL_PROMPT": "0",
    }
    if extra:
        env.update(extra)
    return env


def run_cmd(words, env=None, timeout=60, cwd=None):
    return subprocess.run(
        words,
        stdin=subprocess.DEVNULL,
        capture_output=True,
        text=True,
        env=clean_env(env),
        timeout=timeout,
        cwd=cwd,
    )


def git_run(repo, *args, check=True, env=None):
    words = ["git", "-C", str(repo), *args] if repo is not None else ["git", *args]
    res = run_cmd(words, env=env)
    if check and res.returncode != 0:
        raise AssertionError(f"git failed ({res.returncode}): {words}\n{res.stderr}")
    return res


def parse_copied(text):
    lines = text.split("\n")
    if lines[-1] != "":
        raise AssertionError(f"missing trailing LF: {text!r}")
    lines.pop()
    if len(lines) != 6 or lines[0] != "landorder copied 1" or lines[5] != "end":
        raise AssertionError(f"bad copied record: {lines!r}")
    fields = {}
    for line, expected in zip(lines[1:5], ("order", "result", "commit", "why")):
        prefix = expected + " "
        if not line.startswith(prefix):
            raise AssertionError(f"expected {prefix!r}, got {line!r}")
        fields[expected] = line[len(prefix):]
    return fields


def build_order(repository, place, name, old_oid, new_oid, key=""):
    return (
        "landorder copy 1\n"
        f"repository {repository}\n"
        f"place {place}\n"
        f"name {name}\n"
        f"old {old_oid}\n"
        f"new {new_oid}\n"
        f"key {key}\n"
        "end\n"
    )


class LandcopyTestBase(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = pathlib.Path(temp.name)
        self.src = self.root / "src"
        self.mirror = self.root / "mirror.git"
        self.public = self.root / "public.git"
        self.state = self.root / "state"
        self.cfg = self.root / "places.toml"
        self.scan_dir = self.root / "scan-tree"
        self.gitleaks_path = self.setup_landscan()

        self.src.mkdir()
        git_run(self.src, "init", "-q", "--initial-branch=latest")
        self.commit_a = self.make_commit(self.src, "a.txt", "alpha\n", "commit A")
        git_run(self.src, "branch", "good", self.commit_a)

        git_run(None, "init", "-q", "--bare", str(self.mirror))
        git_run(None, "init", "-q", "--bare", str(self.public))
        git_run(self.src, "push", "-q", str(self.mirror), f"{self.commit_a}:refs/heads/latest", f"{self.commit_a}:refs/heads/good")
        git_run(self.src, "push", "-q", str(self.public), f"{self.commit_a}:refs/heads/good")

        self.write_config(
            f'[places.mirror]\n'
            f'kind = "second-machine"\n'
            f'address = "{self.mirror}"\n'
            f'names = ["refs/heads/latest", "refs/heads/good", "refs/tags/v*"]\n\n'
            f'[places.public]\n'
            f'kind = "public-copy"\n'
            f'address = "{self.public}"\n'
            f'names = ["refs/heads/good", "refs/tags/v*"]\n'
        )

    def setup_landscan(self):
        real_scan = ROOT / "tools/landscan/landscan"
        real_rules = ROOT / "apps/factory/leaks/leaks.toml"
        self.assertTrue(real_scan.is_file() and real_rules.is_file(), "these tests need tools/landscan and its rules")
        tools_scan = self.scan_dir / "tools" / "landscan"
        rules_file = self.scan_dir / "apps" / "factory" / "leaks" / "leaks.toml"
        tools_scan.mkdir(parents=True)
        rules_file.parent.mkdir(parents=True)
        shutil.copy2(real_scan, tools_scan / "landscan")
        shutil.copy2(ROOT / "tools/landscan/gitleaks.version", tools_scan / "gitleaks.version")
        shutil.copy2(real_rules, rules_file)
        (tools_scan / "landscan").chmod(0o755)
        self.scan_bin = tools_scan / "landscan"
        if REAL_GITLEAKS:
            return pathlib.Path(REAL_GITLEAKS)
        fake = self.scan_dir / "gitleaks"
        fake.write_text(STAND_IN_GITLEAKS, encoding="utf-8")
        fake.chmod(0o755)
        digest = hashlib.sha256(STAND_IN_GITLEAKS.encode("utf-8")).hexdigest()
        (tools_scan / "gitleaks.version").write_text(digest + "\n", encoding="utf-8")
        return fake

    def make_commit(self, repo, filename, content, message):
        path = repo / filename
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")
        git_run(repo, "add", filename)
        git_run(
            repo,
            "-c", "user.name=tester",
            "-c", "user.email=tester@example.invalid",
            "commit", "-q", "-m", message,
            env={
                "GIT_AUTHOR_DATE": "2026-01-01T00:00:00Z",
                "GIT_COMMITTER_DATE": "2026-01-01T00:00:00Z",
            },
        )
        return git_run(repo, "rev-parse", "HEAD").stdout.strip()

    def write_config(self, content):
        self.cfg.write_text(content, encoding="utf-8")

    def write_order(self, content, name="order.txt"):
        path = self.root / name
        if isinstance(content, bytes):
            path.write_bytes(content)
        else:
            path.write_text(content, encoding="utf-8")
        return path

    def run_lc(self, *args, env=None, timeout=60, cwd=None):
        extra = {"LANDSCAN_GITLEAKS": str(self.gitleaks_path)}
        if env:
            extra.update(env)
        return run_cmd([sys.executable, "-I", "-B", str(SCRIPT), *args], env=extra, timeout=timeout, cwd=cwd)

    def queue_order(self, order_text, now=FIXED_TIME):
        res = self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", str(now),
                          str(self.write_order(order_text)))
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        return res.stdout

    def drain(self, now=FIXED_TIME, env=None):
        return self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", str(now),
                           "--scan", str(self.scan_bin), env=env)

    def counts(self, commit, name="refs/heads/good"):
        return self.run_lc("counts", "--config", str(self.cfg), "--state", str(self.state), "--name", name, "--commit", commit).returncode

    def place_state(self, label):
        return json.loads((self.state / "state.json").read_text(encoding="utf-8"))["places"][label]

    def there(self, repo, name="refs/heads/good"):
        return git_run(repo, "rev-parse", name).stdout.strip()

    def install_hook(self, bare_repo, name, body):
        hook = bare_repo / "hooks" / name
        hook.write_text("#!/bin/sh\n" + body, encoding="utf-8")
        hook.chmod(0o755)

    def one_place(self, kind, address, extra=""):
        self.write_config(f'[places.one]\nkind = "{kind}"\naddress = "{address}"\nnames = ["refs/heads/good"]\n{extra}')

    def fake_ssh_env(self, body):
        folder = pathlib.Path(tempfile.mkdtemp(prefix="ssh-", dir=self.root))
        (folder / "ssh").write_text("#!/bin/sh\nfor last; do :; done\n" + body, encoding="utf-8")
        (folder / "ssh").chmod(0o755)
        return {"PATH": str(folder) + os.pathsep + os.environ.get("PATH", "")}

    def foreign_commit(self, target):
        other = self.root / "foreign-writer"
        git_run(None, "clone", "-q", "-b", "good", str(target), str(other))
        foreign = self.make_commit(other, "foreign.txt", "outside\n", "foreign commit")
        git_run(other, "push", "-q", "origin", f"{foreign}:refs/heads/elsewhere")
        return foreign

    def push_order(self, order_text, state=True, scan=None, now=FIXED_TIME, env=None):
        order_file = self.write_order(order_text)
        raw_sha = hashlib.sha256(order_file.read_bytes()).hexdigest()
        args = ["push", "--config", str(self.cfg), "--now", str(now)]
        if state:
            args.extend(["--state", str(self.state)])
        args.extend(["--scan", str(scan or self.scan_bin), str(order_file)])
        res = self.run_lc(*args, env=env)
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        return parse_copied(res.stdout), raw_sha, res.stderr

    def load_module(self):
        loader = importlib.machinery.SourceFileLoader("landcopy_mod", str(SCRIPT))
        spec = importlib.util.spec_from_loader(loader.name, loader)
        mod = importlib.util.module_from_spec(spec)
        loader.exec_module(mod)
        return mod

    def install_counter_hook(self, bare_repo, counter_file, mode="normal"):
        hook = bare_repo / "hooks" / "post-receive"
        if mode == "normal":
            body = (
                "#!/bin/sh\n"
                f"echo push >> '{counter_file}'\n"
            )
        elif mode == "rewrite":
            body = (
                "#!/bin/sh\n"
                f"echo push >> '{counter_file}'\n"
                f"git --git-dir='{bare_repo}' update-ref refs/heads/good {self.commit_a}\n"
            )
        elif mode == "kill_parent":
            body = (
                "#!/bin/sh\n"
                f"echo push >> '{counter_file}'\n"
                f"if [ ! -f '{counter_file}.killed' ]; then\n"
                f"  touch '{counter_file}.killed'\n"
                "  target=$PPID\n"
                "  while [ \"$target\" -gt 1 ]; do\n"
                "    if tr '\\0' ' ' < \"/proc/$target/cmdline\" 2>/dev/null | grep -q 'tools/landcopy/landcopy'; then\n"
                "      kill -9 \"$target\"\n"
                "      exit 0\n"
                "    fi\n"
                "    target=$(awk '{print $4}' \"/proc/$target/stat\" 2>/dev/null)\n"
                "    [ -n \"$target\" ] || break\n"
                "  done\n"
                "fi\n"
            )
        else:
            raise ValueError(mode)
        hook.write_text(body, encoding="utf-8")
        hook.chmod(0o755)


class LandcopyTests(LandcopyTestBase):
    def test_each_landing_arrives(self):
        counter = self.root / "mirror-pushes.log"
        self.install_counter_hook(self.mirror, counter)

        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        reply, sha, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/latest", self.commit_a, commit_b))
        self.assertEqual(reply, {"order": sha, "result": "done", "commit": commit_b, "why": ""})

        reply, sha, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(reply, {"order": sha, "result": "done", "commit": commit_b, "why": ""})

        reply, sha, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(reply, {"order": sha, "result": "done", "commit": commit_b, "why": ""})

        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        reply, sha, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        self.assertEqual(reply["result"], "done")
        reply, sha, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", commit_b, commit_c))
        self.assertEqual(reply["result"], "done")
        reply, sha, _ = self.push_order(build_order(self.src, self.public, "refs/tags/v1.0.0", ZERO, commit_c))
        self.assertEqual(reply["result"], "done")
        self.assertEqual(git_run(self.public, "rev-parse", "refs/tags/v1.0.0").stdout.strip(), commit_c)

        pushes_before = len(counter.read_text(encoding="utf-8").splitlines())
        reply_again, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        self.assertEqual(reply_again["result"], "was-done")
        self.assertEqual(reply_again["commit"], commit_c)
        self.assertEqual(len(counter.read_text(encoding="utf-8").splitlines()), pushes_before)

    def test_a_place_that_is_away_for_an_hour_gets_everything_afterwards(self):
        away = self.root / "mirror-away.git"
        self.mirror.rename(away)

        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "0",
                        str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b)))).returncode,
            0,
        )
        res = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", "0", "--scan", str(self.scan_bin))
        self.assertEqual(res.returncode, 1)
        self.assertIn("not-reached", res.stdout)

        state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(state["places"]["mirror"]["attempts"], 1)
        self.assertEqual(state["places"]["mirror"]["next_retry_at"], 10)

        wait_res = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", "9", "--scan", str(self.scan_bin))
        self.assertEqual(wait_res.returncode, 1)
        self.assertIn("waiting", wait_res.stdout)

        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "10",
                        str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c)))).returncode,
            0,
        )
        pub_reply, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_c))
        self.assertEqual(pub_reply["result"], "done")

        expected = [(10, 2, 30), (30, 3, 70), (70, 4, 150), (150, 5, 310), (310, 6, 630), (630, 7, 1230), (1230, 8, 1830)]
        for now, attempts, next_at in expected:
            step = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", str(now), "--scan", str(self.scan_bin))
            self.assertEqual(step.returncode, 1)
            state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
            self.assertEqual(state["places"]["mirror"]["attempts"], attempts)
            self.assertEqual(state["places"]["mirror"]["next_retry_at"], next_at)

        commit_d = self.make_commit(self.src, "d.txt", "delta\n", "commit D")
        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "2000",
                        str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", commit_c, commit_d)))).returncode,
            0,
        )
        away.rename(self.mirror)
        back = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", "3600", "--scan", str(self.scan_bin))
        self.assertEqual(back.returncode, 0, back.stdout + back.stderr)
        self.assertIn("done", back.stdout)
        self.assertEqual(git_run(self.mirror, "rev-parse", "refs/heads/good").stdout.strip(), commit_d)
        for oid in (commit_b, commit_c, commit_d):
            self.assertEqual(git_run(self.mirror, "cat-file", "-t", oid).stdout.strip(), "commit")
        state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(state["places"]["mirror"]["attempts"], 0)
        self.assertEqual(state["places"]["mirror"]["next_retry_at"], 0)
        self.assertEqual(state["places"]["mirror"]["pending"], {})
        cnt = self.run_lc("counts", "--config", str(self.cfg), "--state", str(self.state), "--name", "refs/heads/good", "--commit", commit_d)
        self.assertEqual(cnt.returncode, 0, cnt.stdout)

    def test_backoff_schedule(self):
        expected = {1: 10, 2: 20, 3: 40, 4: 80, 5: 160, 6: 320, 7: 600, 8: 600, 100: 600, 1000000: 600}
        for attempt, seconds in expected.items():
            res = self.run_lc("backoff", str(attempt))
            self.assertEqual(res.returncode, 0)
            self.assertEqual(res.stdout.strip(), str(seconds))
        for bad in ("0", "-1", "1000001", "abc", "\u0662"):
            self.assertEqual(self.run_lc("backoff", bad).returncode, 1)

    def test_latest_never_goes_to_a_public_copy(self):
        bad_cfg = self.root / "bad-public.toml"
        bad_cfg.write_text(
            f'[places.public]\nkind = "public-copy"\naddress = "{self.public}"\nnames = ["refs/heads/latest", "refs/heads/good"]\n',
            encoding="utf-8",
        )
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        order_file = self.write_order(build_order(self.src, self.public, "refs/heads/latest", ZERO, commit_b))
        res = self.run_lc("push", "--config", str(bad_cfg), str(order_file))
        self.assertEqual(res.returncode, 1)
        self.assertIn("latest", res.stderr)
        self.assertEqual(git_run(self.public, "show-ref", "refs/heads/latest", check=False).returncode, 1)

        wild_cfg = self.root / "wild.toml"
        wild_cfg.write_text(
            f'[places.public]\nkind = "public-copy"\naddress = "{self.public}"\nnames = ["refs/heads/*"]\n',
            encoding="utf-8",
        )
        self.assertEqual(self.run_lc("push", "--config", str(wild_cfg), str(order_file)).returncode, 1)

        reply, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/latest", ZERO, commit_b))
        self.assertEqual(reply["result"], "refused")
        self.assertEqual(reply["commit"], ZERO)
        self.assertEqual(git_run(self.public, "show-ref", "refs/heads/latest", check=False).returncode, 1)
        self.assertEqual(self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), str(order_file)).returncode, 1)

    def test_a_planted_key_does_not_go_out(self):
        planted = made_up_pat("planted-secret-1432")
        self.make_commit(self.src, "leak.txt", f"token = {planted}\n", "add secret")
        commit_clean = self.make_commit(self.src, "leak.txt", "removed\n", "remove secret")

        reply, _, stderr = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_clean))
        self.assertEqual(reply["result"], "refused")
        self.assertIn("secret scan refused", reply["why"])
        self.assertNotIn(planted, json.dumps(reply) + stderr)
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), self.commit_a)
        notice = (self.state / "notices.log").read_text(encoding="utf-8")
        self.assertIn("secret-scan", notice)
        self.assertNotIn(planted, notice)

        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME,
                        str(self.write_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_clean)))).returncode,
            0,
        )
        drain = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(drain.returncode, 1)
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), self.commit_a)

    def test_scan_failure_or_missing_scan_blocks_push(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        order = build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b)

        missing_scan = self.root / "no-such-scan"
        reply, _, _ = self.push_order(order, scan=missing_scan)
        self.assertEqual(reply["result"], "refused")
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), self.commit_a)

        no_flag = self.run_lc(
            "push", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, str(self.write_order(order)),
            env={"LANDSCAN_GITLEAKS": str(self.root / "no-such-gitleaks")},
        )
        self.assertEqual(no_flag.returncode, 0)
        self.assertIn("exit 2", parse_copied(no_flag.stdout)["why"])
        self.assertEqual(self.there(self.public), self.commit_a)

        for code in (2, 137):
            fake_scan = self.root / f"scan-{code}.sh"
            fake_scan.write_text(f"#!/bin/sh\nexit {code}\n", encoding="utf-8")
            fake_scan.chmod(0o755)
            reply, _, _ = self.push_order(order, scan=fake_scan)
            self.assertEqual(reply["result"], "refused")
            self.assertIn(f"exit {code}", reply["why"])
            self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), self.commit_a)

        fresh_pub = self.root / "fresh-pub.git"
        git_run(None, "init", "-q", "--bare", str(fresh_pub))
        fresh_cfg = self.root / "fresh.toml"
        fresh_cfg.write_text(
            f'[places.fresh]\nkind = "public-copy"\naddress = "{fresh_pub}"\nnames = ["refs/heads/good"]\n',
            encoding="utf-8",
        )
        res = self.run_lc(
            "push", "--config", str(fresh_cfg), "--state", str(self.state), "--scan", str(self.scan_bin),
            str(self.write_order(build_order(self.src, fresh_pub, "refs/heads/good", ZERO, commit_b))),
        )
        self.assertEqual(res.returncode, 0)
        self.assertEqual(parse_copied(res.stdout)["result"], "refused")
        self.assertIn("base commit", parse_copied(res.stdout)["why"])
        self.assertEqual(git_run(fresh_pub, "show-ref", "refs/heads/good", check=False).returncode, 1)

    def test_an_offer_never_leaves(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        for forbidden in ("refs/for/latest/offer-1", "refs/change/1", "refs/stack/one", "refs/stacks/two"):
            for kind, target in (("second-machine", self.mirror), ("public-copy", self.public)):
                bad_cfg = self.root / "bad-ref.toml"
                bad_cfg.write_text(
                    f'[places.one]\nkind = "{kind}"\naddress = "{target}"\nnames = ["{forbidden}"]\n',
                    encoding="utf-8",
                )
                order_file = self.write_order(build_order(self.src, target, forbidden, ZERO, commit_b))
                bad_res = self.run_lc("push", "--config", str(bad_cfg), str(order_file))
                self.assertEqual(bad_res.returncode, 1)
                self.assertIn("offers, reviews, and stacks", bad_res.stderr)

        for ref_name in ("refs/for/latest/offer-1", "refs/change/42", "refs/stack/topic", "refs/stacks/topic", "refs/heads/feature"):
            for target in (self.mirror, self.public):
                reply, _, _ = self.push_order(build_order(self.src, target, ref_name, ZERO, commit_b))
                self.assertEqual(reply["result"], "refused")
                self.assertEqual(git_run(target, "show-ref", ref_name, check=False).returncode, 1)
                order_file = self.write_order(build_order(self.src, target, ref_name, ZERO, commit_b))
                self.assertEqual(self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), str(order_file)).returncode, 1)

    def test_a_foreign_commit_there_stops_the_copy(self):
        other = self.root / "other"
        git_run(None, "clone", "-q", "-b", "good", str(self.public), str(other))
        foreign = self.make_commit(other, "foreign.txt", "outside\n", "foreign commit")
        git_run(other, "push", "-q", "origin", f"{foreign}:refs/heads/good")

        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        reply, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(reply["result"], "moved-there")
        self.assertEqual(reply["commit"], foreign)
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), foreign)

        state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertTrue(state["places"]["public"]["stopped"])
        self.assertEqual(state["places"]["public"]["stop_reason"], "foreign-commit")
        self.assertIn("foreign-commit", (self.state / "notices.log").read_text(encoding="utf-8"))

        reply2, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", foreign, commit_b))
        self.assertEqual(reply2["result"], "moved-there")
        self.assertIn("stopped", reply2["why"])
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), foreign)

        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME,
                        str(self.write_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b)))).returncode,
            0,
        )
        drain = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(drain.returncode, 1)
        self.assertIn("stopped", drain.stdout)
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), foreign)

    def test_drain_stops_public_copy_on_known_non_ancestor_commit(self):
        git_run(self.src, "checkout", "-q", "-b", "side", self.commit_a)
        side = self.make_commit(self.src, "side.txt", "side\n", "side commit")
        git_run(self.src, "push", "-q", str(self.public), f"{side}:refs/heads/good")
        git_run(self.src, "checkout", "-q", "latest")
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")

        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME,
                        str(self.write_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b)))).returncode,
            0,
        )
        drain = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(drain.returncode, 1)
        self.assertEqual(git_run(self.public, "rev-parse", "refs/heads/good").stdout.strip(), side)
        state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertTrue(state["places"]["public"]["stopped"])

    def test_a_landing_counts_only_on_a_second_machine(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")

        pub_only = self.root / "pub-only.toml"
        pub_only.write_text(
            f'[places.public]\nkind = "public-copy"\naddress = "{self.public}"\nnames = ["refs/heads/good"]\n',
            encoding="utf-8",
        )
        self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b))
        res_pub_only = self.run_lc("counts", "--config", str(pub_only), "--state", str(self.state), "--name", "refs/heads/good", "--commit", commit_b)
        self.assertEqual(res_pub_only.returncode, 1)
        self.assertIn("not-counted", res_pub_only.stdout)

        res_missing = self.run_lc("counts", "--config", str(self.cfg), "--state", str(self.state), "--name", "refs/heads/good", "--commit", commit_b)
        self.assertEqual(res_missing.returncode, 1)
        self.assertIn("mirror", res_missing.stdout)

        self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        res_counted = self.run_lc("counts", "--config", str(self.cfg), "--state", str(self.state), "--name", "refs/heads/good", "--commit", commit_b)
        self.assertEqual(res_counted.returncode, 0)
        self.assertIn("counted", res_counted.stdout)

        mirror2 = self.root / "mirror2.git"
        git_run(None, "init", "-q", "--bare", str(mirror2))
        git_run(self.src, "push", "-q", str(mirror2), f"{self.commit_a}:refs/heads/good")
        two_cfg = self.root / "two.toml"
        two_cfg.write_text(
            f'[places.m1]\nkind = "second-machine"\naddress = "{self.mirror}"\nnames = ["refs/heads/good"]\n\n'
            f'[places.m2]\nkind = "second-machine"\naddress = "{mirror2}"\nnames = ["refs/heads/good"]\n',
            encoding="utf-8",
        )
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        order_m1 = self.write_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c), "m1.ord")
        order_m2 = self.write_order(build_order(self.src, mirror2, "refs/heads/good", self.commit_a, commit_c), "m2.ord")
        self.assertEqual(self.run_lc("push", "--config", str(two_cfg), "--state", str(self.state), str(order_m1)).returncode, 0)
        half = self.run_lc("counts", "--config", str(two_cfg), "--state", str(self.state), "--name", "refs/heads/good", "--commit", commit_c)
        self.assertEqual(half.returncode, 1)
        self.assertIn("m2", half.stdout)
        self.assertEqual(self.run_lc("push", "--config", str(two_cfg), "--state", str(self.state), str(order_m2)).returncode, 0)
        full = self.run_lc("counts", "--config", str(two_cfg), "--state", str(self.state), "--name", "refs/heads/good", "--commit", commit_c)
        self.assertEqual(full.returncode, 0)

    def test_a_stop_between_push_and_record(self):
        counter = self.root / "stop-pushes.log"
        self.install_counter_hook(self.mirror, counter)
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")

        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME,
                        str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b)))).returncode,
            0,
        )
        git_run(self.src, "push", "-q", str(self.mirror), f"{commit_b}:refs/heads/good")
        pushes_after_sim = len(counter.read_text(encoding="utf-8").splitlines())

        drain = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(drain.returncode, 0, drain.stdout + drain.stderr)
        self.assertIn("was-done", drain.stdout)
        self.assertEqual(len(counter.read_text(encoding="utf-8").splitlines()), pushes_after_sim)
        state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(state["places"]["mirror"]["pending"], {})
        self.assertEqual(state["places"]["mirror"]["last_done"]["refs/heads/good"]["commit"], commit_b)

    def test_sigkill_after_push_sends_nothing_twice(self):
        counter = self.root / "kill-pushes.log"
        self.install_counter_hook(self.mirror, counter, mode="kill_parent")
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")

        self.assertEqual(
            self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME,
                        str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b)))).returncode,
            0,
        )
        first = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertNotEqual(first.returncode, 0)
        self.assertEqual(len(counter.read_text(encoding="utf-8").splitlines()), 1)
        state_mid = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertIn("refs/heads/good", state_mid["places"]["mirror"]["pending"])

        second = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(second.returncode, 0, second.stdout + second.stderr)
        self.assertIn("was-done", second.stdout)
        self.assertEqual(len(counter.read_text(encoding="utf-8").splitlines()), 1)
        state_after = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(state_after["places"]["mirror"]["pending"], {})
        self.assertEqual(state_after["places"]["mirror"]["last_done"]["refs/heads/good"]["commit"], commit_b)

    def test_key_path_and_content_never_appear_in_output_or_argv(self):
        key_content = "FAKE_PRIVATE_KEY_BODY_987654321"
        key_path = self.root / "unique_key_path_marker_4321"
        key_path.write_text(f"-----BEGIN FAKE KEY-----\n{key_content}\n-----END FAKE KEY-----\n", encoding="utf-8")
        key_path.chmod(0o600)

        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        reply, _, stderr = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key=str(key_path)))
        self.assertEqual(reply["result"], "done")

        planted = made_up_pat("secret-with-key")
        commit_leak = self.make_commit(self.src, "s.txt", planted + "\n", "leak")
        leak_reply, _, leak_err = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_leak, key=str(key_path)))
        self.assertEqual(leak_reply["result"], "refused")

        blobs = [json.dumps(reply), stderr, json.dumps(leak_reply), leak_err]
        for filename in ("state.json", "notices.log"):
            path = self.state / filename
            if path.exists():
                blobs.append(path.read_text(encoding="utf-8"))
        combined = "\n".join(blobs)
        self.assertNotIn(str(key_path), combined)
        self.assertNotIn(key_content, combined)

        ssh_log = self.root / "ssh-call.json"
        fake_bin = self.root / "fake-ssh-bin"
        fake_bin.mkdir()
        fake_ssh = fake_bin / "ssh"
        fake_ssh.write_text(
            "#!/usr/bin/env python3\n"
            "import json, os, pathlib, stat, sys\n"
            f"log = pathlib.Path({str(ssh_log)!r})\n"
            "cfg_text = ''\n"
            "cfg_mode = 0\n"
            "if '-F' in sys.argv:\n"
            "    idx = sys.argv.index('-F') + 1\n"
            "    cfg = pathlib.Path(sys.argv[idx])\n"
            "    cfg_text = cfg.read_text()\n"
            "    cfg_mode = stat.S_IMODE(cfg.stat().st_mode)\n"
            "log.write_text(json.dumps({'argv': sys.argv, 'env': dict(os.environ), 'cfg': cfg_text, 'mode': cfg_mode}))\n"
            "sys.stderr.write('Permission denied (publickey)\\n')\n"
            "sys.exit(255)\n",
            encoding="utf-8",
        )
        fake_ssh.chmod(0o755)
        ssh_url = "ssh://git@copy.example.invalid/repo.git"
        ssh_cfg = self.root / "ssh-place.toml"
        ssh_cfg.write_text(
            f'[places.remote]\nkind = "second-machine"\naddress = "{ssh_url}"\nnames = ["refs/heads/good"]\nkey = "{key_path}"\n',
            encoding="utf-8",
        )
        tmp_dir = self.root / "lc-tmp"
        tmp_dir.mkdir()
        res = self.run_lc(
            "push", "--config", str(ssh_cfg), "--state", str(self.state),
            str(self.write_order(build_order(self.src, ssh_url, "refs/heads/good", self.commit_a, commit_b, key=str(key_path)))),
            env={"PATH": str(fake_bin) + os.pathsep + os.environ.get("PATH", ""), "TMPDIR": str(tmp_dir)},
        )
        self.assertEqual(res.returncode, 0)
        ssh_reply = parse_copied(res.stdout)
        self.assertEqual(ssh_reply["result"], "refused-there")
        self.assertNotIn(str(key_path), res.stdout + res.stderr)
        self.assertNotIn(key_content, res.stdout + res.stderr)

        seen = json.loads(ssh_log.read_text(encoding="utf-8"))
        self.assertNotIn(str(key_path), " ".join(seen["argv"]))
        self.assertNotIn(key_content, " ".join(seen["argv"]))
        self.assertNotIn(str(key_path), json.dumps(seen["env"]))
        self.assertNotIn(key_content, json.dumps(seen["env"]))
        self.assertEqual(seen["mode"], 0o600)
        self.assertEqual(seen["cfg"], f'IdentityFile "{key_path}"\nIdentitiesOnly yes\nBatchMode yes\n')
        self.assertEqual(list(tmp_dir.iterdir()), [])

        fake_git_bin = self.root / "fake-git-bin"
        fake_git_bin.mkdir()
        fake_git = fake_git_bin / "git"
        fake_git.write_text(
            "#!/bin/sh\n"
            f"if [ \"$1\" = '-C' ]; then shift 2; fi\n"
            f"if [ \"$1\" = 'cat-file' ]; then echo commit; exit 0; fi\n"
            f"echo 'failed with {key_path} and {key_content}' >&2\n"
            "exit 128\n",
            encoding="utf-8",
        )
        fake_git.chmod(0o755)
        scrub_res = self.run_lc(
            "push", "--config", str(self.cfg),
            str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key=str(key_path)))),
            env={"PATH": str(fake_git_bin) + os.pathsep + os.environ.get("PATH", "")},
        )
        self.assertEqual(scrub_res.returncode, 0)
        self.assertNotIn(str(key_path), scrub_res.stdout + scrub_res.stderr)
        self.assertNotIn(key_content, scrub_res.stdout + scrub_res.stderr)

        missing_key = self.root / "absent_key_marker_5555"
        miss_reply, _, miss_err = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key=str(missing_key)))
        self.assertEqual(miss_reply["result"], "refused")
        self.assertNotIn(str(missing_key), json.dumps(miss_reply) + miss_err)

        bad_key_reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key='/tmp/bad"key'))
        self.assertEqual(bad_key_reply["result"], "refused")
        self.assertNotIn('bad"key', json.dumps(bad_key_reply))

    def test_never_uses_force_or_plus_refspec(self):
        real_git = shutil.which("git")
        git_log = self.root / "git-argv.log"
        wrap_bin = self.root / "wrap-bin"
        wrap_bin.mkdir()
        wrapper = wrap_bin / "git"
        wrapper.write_text(
            "#!/usr/bin/env python3\n"
            "import json, os, sys\n"
            f"with open({str(git_log)!r}, 'a', encoding='utf-8') as f:\n"
            "    f.write(json.dumps(sys.argv[1:]) + '\\n')\n"
            f"os.execv({real_git!r}, [{real_git!r}, *sys.argv[1:]])\n",
            encoding="utf-8",
        )
        wrapper.chmod(0o755)
        env = {"PATH": str(wrap_bin) + os.pathsep + os.environ.get("PATH", "")}

        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b), env=env)
        self.assertEqual(reply["result"], "done")
        reply_pub, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b), env=env)
        self.assertEqual(reply_pub["result"], "done")

        push_calls = [json.loads(line) for line in git_log.read_text(encoding="utf-8").splitlines() if "push" in json.loads(line)]
        self.assertEqual(len(push_calls), 2)
        for argv in push_calls:
            for forbidden in ("--force", "-f", "--force-with-lease", "--mirror", "--all", "--tags", "--delete"):
                self.assertNotIn(forbidden, argv)
            self.assertIn("--no-follow-tags", argv)
            self.assertIn("--porcelain", argv)
            self.assertIn("--", argv)
            refspec = argv[-1]
            self.assertFalse(refspec.startswith("+"), f"plus refspec forbidden: {refspec}")

    def test_place_kind_comes_from_config(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        injected = (
            "landorder copy 1\n"
            f"repository {self.src}\n"
            f"place {self.public}\n"
            "kind second-machine\n"
            "name refs/heads/latest\n"
            f"old {ZERO}\n"
            f"new {commit_b}\n"
            "key \n"
            "end\n"
        )
        reply, _, _ = self.push_order(injected)
        self.assertEqual(reply["result"], "refused")
        self.assertEqual(git_run(self.public, "show-ref", "refs/heads/latest", check=False).returncode, 1)

    def test_order_format_and_limits(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        exact_262144 = b"landorder copy 1\n" + (b"x" * (262144 - len(b"landorder copy 1\n")))
        res_exact = self.run_lc("push", "--config", str(self.cfg), str(self.write_order(exact_262144, "exact.ord")))
        self.assertEqual(res_exact.returncode, 0)
        parsed_exact = parse_copied(res_exact.stdout)
        self.assertEqual(parsed_exact["result"], "refused")
        self.assertEqual(parsed_exact["order"], hashlib.sha256(exact_262144).hexdigest())

        over_262145 = exact_262144 + b"x"
        res_over = self.run_lc("push", "--config", str(self.cfg), str(self.write_order(over_262145, "over.ord")))
        self.assertEqual(res_over.returncode, 1)

        bad_orders = [
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b)[:-1],
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b) + "extra\n",
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a.upper(), commit_b),
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, ZERO),
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, "f" * 40),
            build_order(self.src, self.root / "unknown.git", "refs/heads/good", self.commit_a, commit_b),
            build_order("r" * 1025, self.mirror, "refs/heads/good", self.commit_a, commit_b),
            build_order(self.src, "p" * 1025, "refs/heads/good", self.commit_a, commit_b),
            build_order(self.src, self.mirror, "refs/tags/" + ("a" * 246), ZERO, commit_b),
            build_order(self.src, self.mirror, "refs/tags/v1/.y", ZERO, commit_b),
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key="k" * 1025),
            build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b).replace("\n", "\r\n"),
            "",
        ]
        for index, text in enumerate(bad_orders):
            with self.subTest(index=index):
                reply, sha, _ = self.push_order(text)
                self.assertEqual(reply["result"], "refused")
                self.assertEqual(reply["order"], sha)
                self.assertEqual(reply["commit"], ZERO)

        max_tag = "refs/tags/v" + ("a" * 244)
        self.assertEqual(len(max_tag), 255)
        max_reply, _, max_err = self.push_order(build_order(self.src, self.mirror, max_tag, ZERO, commit_b, key="/" + "k" * 1023))
        self.assertEqual(max_reply["result"], "refused")
        self.assertIn("key file", max_reply["why"])
        self.assertNotIn("k" * 100, json.dumps(max_reply) + max_err)

        self.state.mkdir(parents=True, exist_ok=True)
        lock_file = self.state / "landcopy.lock"
        with open(lock_file, "a+") as fh:
            fcntl.flock(fh.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            locked = self.run_lc(
                "push", "--config", str(self.cfg), "--state", str(self.state),
                str(self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))),
            )
            self.assertEqual(locked.returncode, 3)

        status = self.run_lc("status", "--config", str(self.cfg), "--state", str(self.state))
        self.assertEqual(status.returncode, 0)
        self.assertIn("mirror\tsecond-machine\topen", status.stdout)
        self.assertIn("public\tpublic-copy\topen", status.stdout)

    def test_config_validation_and_limits(self):
        order_file = self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, self.commit_a))
        bad_configs = [
            "not = [toml",
            'other = 1\n[places.a]\nkind = "second-machine"\naddress = "x"\nnames = ["refs/heads/good"]\n',
            '[places.a]\nkind = "unknown"\naddress = "x"\nnames = ["refs/heads/good"]\n',
            '[places.a]\nkind = "second-machine"\naddress = "-bad"\nnames = ["refs/heads/good"]\n',
            '[places.a]\nkind = "second-machine"\naddress = "x"\nnames = []\n',
            '[places.a]\nkind = "second-machine"\naddress = "x"\nnames = ["refs/heads/good", "refs/heads/good"]\n',
            '[places.a]\nkind = "second-machine"\naddress = "same"\nnames = ["refs/heads/good"]\n'
            '[places.b]\nkind = "public-copy"\naddress = "same"\nnames = ["refs/heads/good"]\n',
            '[places.a]\nkind = "second-machine"\naddress = "x"\nnames = ["refs/tags/v..1"]\n',
            '[places.a]\nkind = "second-machine"\naddress = "x"\nnames = ["refs/tags/a.lock"]\n',
            '[places.a]\nkind = "second-machine"\naddress = "x"\nextra = true\nnames = ["refs/heads/good"]\n',
            '[places."-bad"]\nkind = "second-machine"\naddress = "x"\nnames = ["refs/heads/good"]\n',
            '[places."bad label"]\nkind = "second-machine"\naddress = "x"\nnames = ["refs/heads/good"]\n',
        ]
        for index, content in enumerate(bad_configs):
            with self.subTest(index=index):
                cfg = self.root / f"bad-{index}.toml"
                cfg.write_text(content, encoding="utf-8")
                self.assertEqual(self.run_lc("push", "--config", str(cfg), str(order_file)).returncode, 1)

        places_32 = "\n".join(
            f'[places.p{i}]\nkind = "second-machine"\naddress = "/tmp/p{i}"\nnames = ["refs/heads/good"]\n'
            for i in range(32)
        )
        cfg_32 = self.root / "p32.toml"
        cfg_32.write_text(places_32, encoding="utf-8")
        self.assertEqual(self.run_lc("status", "--config", str(cfg_32), "--state", str(self.state)).returncode, 0)

        cfg_33 = self.root / "p33.toml"
        cfg_33.write_text(places_32 + '\n[places.p32]\nkind = "second-machine"\naddress = "/tmp/p32"\nnames = ["refs/heads/good"]\n', encoding="utf-8")
        self.assertEqual(self.run_lc("status", "--config", str(cfg_33), "--state", str(self.state)).returncode, 1)

        names_64 = "[" + ", ".join(f'"refs/tags/v{i}"' for i in range(64)) + "]"
        cfg_64 = self.root / "n64.toml"
        cfg_64.write_text(f'[places.a]\nkind = "public-copy"\naddress = "/tmp/a"\nnames = {names_64}\n', encoding="utf-8")
        self.assertEqual(self.run_lc("status", "--config", str(cfg_64), "--state", str(self.state)).returncode, 0)

        names_65 = "[" + ", ".join(f'"refs/tags/v{i}"' for i in range(65)) + "]"
        cfg_65 = self.root / "n65.toml"
        cfg_65.write_text(f'[places.a]\nkind = "public-copy"\naddress = "/tmp/a"\nnames = {names_65}\n', encoding="utf-8")
        self.assertEqual(self.run_lc("status", "--config", str(cfg_65), "--state", str(self.state)).returncode, 1)

        ok_epoch = self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "4102444800", str(order_file))
        self.assertEqual(ok_epoch.returncode, 0)
        bad_epoch = self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "4102444801", str(order_file))
        self.assertEqual(bad_epoch.returncode, 1)
        neg_epoch = self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "-1", str(order_file))
        self.assertEqual(neg_epoch.returncode, 1)

        over_cfg = self.root / "over.toml"
        over_cfg.write_text("#" * 65537, encoding="utf-8")
        self.assertEqual(self.run_lc("status", "--config", str(over_cfg), "--state", str(self.state)).returncode, 1)

    def test_refusals_and_read_back_results(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")

        miss_reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/tags/v9", commit_b, commit_b))
        self.assertEqual(miss_reply["result"], "moved-there")
        self.assertEqual(miss_reply["commit"], ZERO)

        pre_hook = self.mirror / "hooks" / "pre-receive"
        pre_hook.write_text("#!/bin/sh\necho 'denied by rule' >&2\nexit 1\n", encoding="utf-8")
        pre_hook.chmod(0o755)
        refused_reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(refused_reply["result"], "refused-there")
        pre_hook.unlink()

        counter = self.root / "rw.log"
        self.install_counter_hook(self.mirror, counter, mode="rewrite")
        rw_reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(rw_reply["result"], "moved-there")
        self.assertEqual(rw_reply["commit"], self.commit_a)

        self.assertEqual(self.run_lc().returncode, 2)

    def test_drain_rejects_unverified_order_old_scan_base(self):
        planted = made_up_pat("unverified-old-1432")
        empty_pub = self.root / "empty-pub.git"
        git_run(None, "init", "-q", "--bare", str(empty_pub))
        empty_cfg = self.root / "empty-pub.toml"
        empty_cfg.write_text(
            f'[places.public]\nkind = "public-copy"\naddress = "{empty_pub}"\nnames = ["refs/heads/good", "refs/tags/v*"]\n',
            encoding="utf-8",
        )
        commit_b = self.make_commit(self.src, "leak.txt", f"token = {planted}\n", "add secret")
        commit_c = self.make_commit(self.src, "clean.txt", "clean\n", "clean commit")

        ord_empty = self.write_order(build_order(self.src, empty_pub, "refs/heads/good", commit_b, commit_c), "old-empty.ord")
        self.assertEqual(self.run_lc("queue", "--config", str(empty_cfg), "--state", str(self.state), "--now", FIXED_TIME, str(ord_empty)).returncode, 0)
        dr_empty = self.run_lc("drain", "--config", str(empty_cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(dr_empty.returncode, 1)
        self.assertNotEqual(git_run(empty_pub, "cat-file", "-t", commit_b, check=False).returncode, 0)
        self.assertNotIn(planted, git_run(empty_pub, "show", f"{commit_b}:leak.txt", check=False).stdout)
        self.assertIn("scan-no-base", (self.state / "notices.log").read_text(encoding="utf-8"))

        state_tag = self.root / "state-tag"
        ord_tag = self.write_order(build_order(self.src, self.public, "refs/tags/v1.0.0", commit_b, commit_c), "old-tag.ord")
        self.assertEqual(self.run_lc("queue", "--config", str(self.cfg), "--state", str(state_tag), "--now", FIXED_TIME, str(ord_tag)).returncode, 0)
        dr_tag = self.run_lc("drain", "--config", str(self.cfg), "--state", str(state_tag), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(dr_tag.returncode, 1)
        self.assertNotEqual(git_run(self.public, "cat-file", "-t", commit_b, check=False).returncode, 0)
        self.assertEqual(git_run(self.public, "show-ref", "refs/tags/v1.0.0", check=False).returncode, 1)
        self.assertIn("secret-scan", (state_tag / "notices.log").read_text(encoding="utf-8"))

        state_eq = self.root / "state-eq"
        ord_eq = self.write_order(build_order(self.src, empty_pub, "refs/heads/good", commit_c, commit_c), "old-eq.ord")
        self.assertEqual(self.run_lc("queue", "--config", str(empty_cfg), "--state", str(state_eq), "--now", FIXED_TIME, str(ord_eq)).returncode, 0)
        dr_eq = self.run_lc("drain", "--config", str(empty_cfg), "--state", str(state_eq), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(dr_eq.returncode, 1)
        self.assertNotEqual(git_run(empty_pub, "cat-file", "-t", commit_c, check=False).returncode, 0)

        mod = self.load_module()
        self.assertIsNone(mod.choose_scan_base(str(self.src), {"refs/heads/good": commit_c}, commit_c, self.commit_a, commit_c))
        self.assertIsNone(mod.choose_scan_base(str(self.src), {}, None, commit_b, commit_c))
        self.assertEqual(
            mod.choose_scan_base(str(self.src), {"refs/heads/good": self.commit_a}, None, commit_b, commit_c),
            self.commit_a,
        )
        self.assertEqual(
            mod.choose_scan_base(str(self.src), {"refs/heads/good": self.commit_a, "refs/tags/v0.1": commit_b}, None, commit_b, commit_c),
            commit_b,
        )

    def test_an_older_push_keeps_the_newer_pending_order(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")

        ord_c = self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_c), "pend-c.ord")
        self.assertEqual(self.run_lc("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, str(ord_c)).returncode, 0)

        reply_b, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(reply_b["result"], "done")
        mid_state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(mid_state["places"]["mirror"]["pending"]["refs/heads/good"]["new"], commit_c)
        self.assertEqual(mid_state["places"]["mirror"]["last_done"]["refs/heads/good"]["commit"], commit_b)

        dr = self.run_lc("drain", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, "--scan", str(self.scan_bin))
        self.assertEqual(dr.returncode, 0, dr.stdout + dr.stderr)
        self.assertEqual(git_run(self.mirror, "rev-parse", "refs/heads/good").stdout.strip(), commit_c)
        after_state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(after_state["places"]["mirror"]["pending"], {})
        self.assertEqual(after_state["places"]["mirror"]["last_done"]["refs/heads/good"]["commit"], commit_c)

    def test_push_stops_public_copy_even_when_order_old_equals_foreign_commit(self):
        other = self.root / "other-foreign"
        git_run(None, "clone", "-q", "-b", "good", str(self.public), str(other))
        foreign = self.make_commit(other, "f.txt", "outside\n", "foreign commit")
        git_run(other, "push", "-q", "origin", f"{foreign}:refs/heads/good")

        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        reply, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", foreign, commit_b))
        self.assertEqual(reply["result"], "moved-there")
        self.assertEqual(reply["commit"], foreign)
        self.assertIn("foreign commit", reply["why"])
        state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertTrue(state["places"]["public"]["stopped"])
        self.assertEqual(state["places"]["public"]["stop_reason"], "foreign-commit")
        self.assertIn("foreign-commit", (self.state / "notices.log").read_text(encoding="utf-8"))

    def test_push_race_foreign_tag_and_nff_branch_stop_public_copy(self):
        real_git = shutil.which("git")
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")

        other = self.root / "other-tag-race"
        git_run(None, "clone", "-q", "-b", "good", str(self.public), str(other))
        foreign_tag = self.make_commit(other, "f.txt", "foreign tag\n", "foreign tag commit")

        tag_bin = self.root / "tag-race-bin"
        tag_bin.mkdir()
        tag_wrapper = tag_bin / "git"
        tag_wrapper.write_text(
            "#!/usr/bin/env python3\n"
            "import os, subprocess, sys\n"
            f"real = {real_git!r}\n"
            "args = sys.argv[1:]\n"
            "if 'push' in args:\n"
            f"    subprocess.run([real, '-C', {str(other)!r}, 'push', '-q', 'origin', '{foreign_tag}:refs/tags/v1'], check=True)\n"
            "    idx = args.index('push')\n"
            "    args = args[:idx] + ['-c', 'advice.pushUpdateRejected=false'] + args[idx:]\n"
            "os.execv(real, [real, *args])\n",
            encoding="utf-8",
        )
        tag_wrapper.chmod(0o755)
        tag_env = {"PATH": str(tag_bin) + os.pathsep + os.environ.get("PATH", "")}
        tag_reply, _, _ = self.push_order(
            build_order(self.src, self.public, "refs/tags/v1", ZERO, commit_b),
            env=tag_env,
        )
        self.assertEqual(tag_reply["result"], "moved-there")
        self.assertEqual(tag_reply["commit"], foreign_tag)
        tag_state = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertTrue(tag_state["places"]["public"]["stopped"])
        self.assertEqual(tag_state["places"]["public"]["stop_reason"], "foreign-commit")
        tag_notices = (self.state / "notices.log").read_text(encoding="utf-8")
        self.assertIn("foreign-commit", tag_notices)
        self.assertIn("refs/tags/v1", tag_notices)

        pub_nff = self.root / "public-nff.git"
        git_run(None, "init", "-q", "--bare", str(pub_nff))
        git_run(self.src, "push", "-q", str(pub_nff), f"{self.commit_a}:refs/heads/good")
        git_run(self.src, "checkout", "-q", "-b", "alt", self.commit_a)
        alt_commit = self.make_commit(self.src, "alt.txt", "alt\n", "alt commit")
        git_run(self.src, "checkout", "-q", "latest")

        nff_bin = self.root / "nff-race-bin"
        nff_bin.mkdir()
        nff_wrapper = nff_bin / "git"
        nff_wrapper.write_text(
            "#!/usr/bin/env python3\n"
            "import os, subprocess, sys\n"
            f"real = {real_git!r}\n"
            "args = sys.argv[1:]\n"
            "if 'push' in args:\n"
            f"    subprocess.run([real, '-C', {str(self.src)!r}, 'push', '-q', {str(pub_nff)!r}, '{commit_b}:refs/heads/good'], check=True)\n"
            "os.execv(real, [real, *args])\n",
            encoding="utf-8",
        )
        nff_wrapper.chmod(0o755)
        nff_cfg = self.root / "nff.toml"
        nff_cfg.write_text(
            f'[places.pub]\nkind = "public-copy"\naddress = "{pub_nff}"\nnames = ["refs/heads/good"]\n',
            encoding="utf-8",
        )
        nff_state_dir = self.root / "nff-state"
        nff_order = self.write_order(build_order(self.src, pub_nff, "refs/heads/good", self.commit_a, alt_commit), "nff.ord")
        nff_res = self.run_lc(
            "push", "--config", str(nff_cfg), "--state", str(nff_state_dir), "--now", FIXED_TIME,
            "--scan", str(self.scan_bin), str(nff_order),
            env={"PATH": str(nff_bin) + os.pathsep + os.environ.get("PATH", "")},
        )
        self.assertEqual(nff_res.returncode, 0, nff_res.stdout + nff_res.stderr)
        nff_reply = parse_copied(nff_res.stdout)
        self.assertEqual(nff_reply["result"], "moved-there")
        self.assertEqual(nff_reply["commit"], commit_b)
        nff_state = json.loads((nff_state_dir / "state.json").read_text(encoding="utf-8"))
        self.assertTrue(nff_state["places"]["pub"]["stopped"])
        self.assertEqual(nff_state["places"]["pub"]["stop_reason"], "foreign-commit")
        nff_notices = (nff_state_dir / "notices.log").read_text(encoding="utf-8")
        self.assertIn("foreign-commit", nff_notices)
        self.assertIn("refs/heads/good", nff_notices)

    def test_a_foreign_commit_during_the_push_stops_the_public_copy(self):
        foreign = self.foreign_commit(self.public)
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.install_hook(self.public, "update", f"git update-ref refs/heads/good {foreign} {self.commit_a}\nexit 0\n")
        reply, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual((reply["result"], reply["commit"]), ("moved-there", foreign))
        self.assertEqual(self.there(self.public), foreign)
        self.assertTrue(self.place_state("public")["stopped"])
        self.assertIn("foreign-commit", (self.state / "notices.log").read_text(encoding="utf-8"))

    def test_a_foreign_commit_right_after_the_push_stops_the_public_copy(self):
        foreign = self.foreign_commit(self.public)
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.install_hook(self.public, "post-receive", f"git update-ref refs/heads/good {foreign}\n")
        reply, _, _ = self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual((reply["result"], reply["commit"]), ("moved-there", foreign))
        self.assertTrue(self.place_state("public")["stopped"])

    def test_a_failed_push_is_judged_by_what_stands_there(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        git_run(self.src, "push", "-q", str(self.mirror), f"{commit_b}:refs/heads/elsewhere")
        self.install_hook(self.mirror, "update", f"git update-ref refs/heads/good {commit_b} {self.commit_a}\nexit 0\n")
        order = build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b)
        reply, _, _ = self.push_order(order)
        self.assertEqual((reply["result"], reply["commit"]), ("was-done", commit_b))
        self.assertEqual(self.counts(commit_b), 0)

        foreign = self.foreign_commit(self.mirror)
        git_run(self.mirror, "update-ref", "refs/heads/good", self.commit_a)
        self.install_hook(self.mirror, "update", f"git update-ref refs/heads/good {foreign} {self.commit_a}\nexit 0\n")
        reply, _, _ = self.push_order(order)
        self.assertEqual((reply["result"], reply["commit"]), ("moved-there", foreign))
        self.assertFalse(self.place_state("mirror")["stopped"])

    def test_a_place_that_goes_away_during_the_push_is_not_reached(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.install_hook(self.mirror, "pre-receive", "echo 'Permission denied (publickey).' >&2\nsleep 0.2\nkill -9 $PPID\nsleep 0.2\n")
        start = int(FIXED_TIME)
        for now, attempts, wait in ((start, 1, 10), (start + 10, 2, 20)):
            res = self.drain(now)
            self.assertEqual(res.returncode, 1)
            self.assertIn("not-reached", res.stdout)
            state = self.place_state("mirror")
            self.assertEqual((state["attempts"], state["next_retry_at"]), (attempts, now + wait))
            self.assertEqual(state["pending"]["refs/heads/good"]["new"], commit_b)
        (self.mirror / "hooks" / "pre-receive").unlink()
        self.assertEqual(self.drain(start + 30).returncode, 0)
        self.assertEqual(self.there(self.mirror), commit_b)

    def test_a_push_without_an_answer_of_the_place_is_not_reached(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        order = build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b)
        real_git = shutil.which("git")
        folder = self.root / "no-report"
        folder.mkdir()
        (folder / "git").write_text(
            "#!/bin/sh\n"
            f"case \"$*\" in *' push '*) printf '!\\tx:refs/heads/good\\t[remote failure] (remote failed to report status)\\n'; exit 1;; esac\n"
            f"exec {real_git} \"$@\"\n",
            encoding="utf-8",
        )
        (folder / "git").chmod(0o755)
        reply, _, _ = self.push_order(order, env={"PATH": str(folder) + os.pathsep + os.environ.get("PATH", "")})
        self.assertEqual(reply["result"], "not-reached")
        self.assertEqual(self.place_state("mirror")["attempts"], 1)

        mod = self.load_module()
        run_git = mod.run_git
        mod.run_git = lambda words, **options: None if words[0] == "push" else run_git(words, **options)
        timed_out = io.StringIO()
        with contextlib.redirect_stdout(timed_out):
            mod.main(["push", "--config", str(self.cfg), "--state", str(self.state), "--now", FIXED_TIME, str(self.write_order(order))])
        self.assertEqual(parse_copied(timed_out.getvalue())["result"], "not-reached")
        self.assertEqual(self.place_state("mirror")["attempts"], 2)

    def test_words_in_the_address_decide_nothing(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        for number, words in enumerate(("already exists", "fetch first", "early eof", "Permission denied (publickey).")):
            with self.subTest(words=words):
                self.state = self.root / f"state-{number}"
                folder = self.root / words
                folder.mkdir()
                target = folder / "place.git"
                shutil.copytree(self.mirror, target)
                self.install_hook(target, "pre-receive", "exit 1\n")
                self.one_place("second-machine", target)
                order = build_order(self.src, target, "refs/heads/good", self.commit_a, commit_b)
                reply, _, _ = self.push_order(order)
                self.assertEqual((reply["result"], reply["commit"]), ("refused-there", self.commit_a))
                self.assertEqual(self.place_state("one")["attempts"], 0)
                shutil.rmtree(target)
                reply, _, _ = self.push_order(order)
                self.assertEqual(reply["result"], "not-reached")
                self.assertEqual(self.place_state("one")["attempts"], 1)

    def test_a_refused_login_is_told_from_a_place_that_is_away(self):
        url = "ssh://git@copy.example.invalid" + str(self.mirror)
        self.one_place("second-machine", url)
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        order = build_order(self.src, url, "refs/heads/good", self.commit_a, commit_b)
        read_only = "ERROR: The key you are authenticating with has been marked as read only."
        for line, result in (
            ("git@copy.example.invalid: Permission denied (publickey).", "refused-there"),
            ("Host key verification failed.", "refused-there"),
            ("fatal: Authentication failed for 'https://copy.example.invalid/one.git/'", "refused-there"),
            ("fatal: could not read Username for 'https://copy.example.invalid': terminal prompts disabled", "refused-there"),
            ("fatal: unable to access 'https://copy.example.invalid/': The requested URL returned error: 403", "refused-there"),
            ("fatal: unable to access 'https://copy.example.invalid/': The requested URL returned error: 503", "not-reached"),
            ("ERROR: Permission to made/up.git denied to deploy key", "refused-there"),
            (read_only, "refused-there"),
            ("ssh: connect to host copy.example.invalid port 22: Connection refused", "not-reached"),
            ("a line that nobody knows", "not-reached"),
        ):
            with self.subTest(line=line):
                quoted = shlex.quote(line)
                reply, _, _ = self.push_order(order, env=self.fake_ssh_env(f"echo {quoted} >&2\nexit 255\n"))
                self.assertEqual(reply["result"], result)
        only_read = f"case \"$last\" in *receive-pack*) echo '{read_only}' >&2; exit 1;; esac\nexec sh -c \"$last\"\n"
        reply, _, _ = self.push_order(order, env=self.fake_ssh_env(only_read))
        self.assertEqual((reply["result"], reply["commit"]), ("refused-there", self.commit_a))
        reply, _, _ = self.push_order(order, env=self.fake_ssh_env("exec sh -c \"$last\"\n"))
        self.assertEqual(reply["result"], "done")

    def test_what_is_between_counts_with_the_newest_commit(self):
        away = self.root / "mirror-away.git"
        self.mirror.rename(away)
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(self.drain().returncode, 1)
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        self.assertEqual(self.counts(commit_b), 1)
        away.rename(self.mirror)
        self.assertEqual(self.drain(int(FIXED_TIME) + 10).returncode, 0)
        commit_d = self.make_commit(self.src, "d.txt", "delta\n", "commit D")
        self.assertEqual([self.counts(oid) for oid in (commit_b, commit_c, commit_d, "f" * 40)], [0, 0, 1, 1])

        self.push_order(build_order(self.src, self.mirror, "refs/tags/v1", ZERO, commit_c))
        self.assertEqual([self.counts(oid, "refs/tags/v1") for oid in (commit_b, commit_c)], [1, 0])

        git_run(self.mirror, "update-ref", "refs/heads/good", commit_b)
        self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual([self.counts(oid) for oid in (commit_b, commit_c)], [0, 1])

    def test_what_is_gone_there_counts_no_more(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        good = "refs/heads/good"
        foreign = self.foreign_commit(self.mirror)
        git_run(self.src, "push", "-q", str(self.mirror), f"{commit_b}:refs/heads/objects")
        for case, words, seen in (
            ("wound back", ("update-ref", good, self.commit_a), self.commit_a),
            ("foreign", ("update-ref", good, foreign), foreign),
            ("deleted", ("update-ref", "-d", good), ZERO),
        ):
            with self.subTest(case=case):
                git_run(self.mirror, "update-ref", good, commit_b)
                self.push_order(build_order(self.src, self.mirror, good, self.commit_a, commit_b))
                self.assertEqual(self.counts(commit_b), 0)
                git_run(self.mirror, *words)
                self.assertEqual(self.counts(commit_b), 0)
                reply, _, _ = self.push_order(build_order(self.src, self.mirror, good, commit_b, commit_c))
                self.assertEqual((reply["result"], reply["commit"]), ("moved-there", seen))
                self.assertEqual(self.counts(commit_b), 1)

        git_run(self.mirror, "update-ref", good, commit_b)
        self.push_order(build_order(self.src, self.mirror, good, self.commit_a, commit_b))
        git_run(self.mirror, "update-ref", "-d", good)
        self.push_order(build_order(self.src, self.mirror, "refs/tags/v1", ZERO, commit_b))
        self.assertEqual([self.counts(commit_b), self.counts(commit_b, "refs/tags/v1")], [1, 0])

    def test_what_is_gone_right_after_the_push_counts_no_more(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.install_counter_hook(self.mirror, self.root / "pushes.log", mode="rewrite")
        reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        self.assertEqual((reply["result"], reply["commit"]), ("moved-there", self.commit_a))
        self.assertEqual(self.counts(commit_b), 1)

    def test_a_place_that_was_not_read_keeps_what_counts(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.mirror.rename(self.root / "mirror-away.git")
        reply, _, _ = self.push_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        self.assertEqual(reply["result"], "not-reached")
        self.assertEqual([self.counts(commit_b), self.counts(commit_c)], [0, 1])

    def test_a_stop_lasts_until_a_person_clears_it(self):
        good = "refs/heads/good"
        foreign = self.foreign_commit(self.public)
        git_run(self.public, "update-ref", good, foreign)
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        order = build_order(self.src, self.public, good, self.commit_a, commit_b)
        self.assertEqual(self.push_order(order)[0]["why"], "foreign commit stopped the copy")
        git_run(self.public, "update-ref", good, self.commit_a)

        reply, _, _ = self.push_order(order)
        self.assertEqual(
            (reply["result"], reply["commit"], reply["why"]), ("moved-there", ZERO, "place is stopped: foreign commit")
        )
        self.assertEqual(self.there(self.public), self.commit_a)
        self.queue_order(order)
        drained = self.drain()
        self.assertEqual((drained.returncode, drained.stdout), (1, "landcopy: stopped\tpublic\tforeign-commit\n"))
        self.assertEqual(self.there(self.public), self.commit_a)
        self.assertEqual(self.place_state("public")["pending"][good]["new"], commit_b)

    def hanging_drain(self, bare_repo):
        """A drain that hangs in the push to `bare_repo` until the returned function lets it go on."""
        began, go_on = self.root / "began", self.root / "go-on"
        self.install_hook(bare_repo, "pre-receive", (
            f"touch '{began}'\nturns=0\n"
            f"while [ ! -e '{go_on}' ] && [ $turns -lt 400 ]; do sleep 0.1; turns=$((turns + 1)); done\n"
        ))
        words = [sys.executable, "-I", "-B", str(SCRIPT), "drain", "--config", str(self.cfg), "--state", str(self.state),
                 "--now", FIXED_TIME, "--scan", str(self.scan_bin)]
        drain = subprocess.Popen(words, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                 env=clean_env({"LANDSCAN_GITLEAKS": str(self.gitleaks_path)}))

        def finish():
            go_on.touch()
            out, err = drain.communicate(timeout=60)
            return drain.returncode, out, err

        self.addCleanup(lambda: drain.returncode is None and finish())
        last_look = time.monotonic() + 30
        while not began.exists():
            self.assertLess(time.monotonic(), last_look, "the drain never came to the push")
            time.sleep(0.02)
        return drain, finish

    def test_a_public_copy_that_hangs_holds_nothing_up(self):
        good = "refs/heads/good"
        self.write_config(
            f'[places.public]\nkind = "public-copy"\naddress = "{self.public}"\nnames = ["{good}"]\n'
            f'[places.mirror]\nkind = "second-machine"\naddress = "{self.mirror}"\nnames = ["{good}"]\n'
        )
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        for target in (self.public, self.mirror):
            self.queue_order(build_order(self.src, target, good, self.commit_a, commit_b))
        drain, finish = self.hanging_drain(self.public)
        self.assertEqual(self.there(self.mirror), commit_b)
        self.assertEqual(self.counts(commit_b), 0)
        self.assertEqual(drain.stdout.readline(), f"landcopy: done\tmirror\t{good}\t{commit_b}\t\n")

        for target in (self.public, self.mirror):
            self.queue_order(build_order(self.src, target, good, commit_b, commit_c))
        second = self.drain()
        self.assertEqual(
            (second.returncode, second.stdout), (1, f"landcopy: done\tmirror\t{good}\t{commit_c}\t\nlandcopy: busy\tpublic\n")
        )
        self.assertEqual(self.counts(commit_c), 0)
        order_file = self.write_order(build_order(self.src, self.public, good, commit_b, commit_c))
        pushed = self.run_lc("push", "--config", str(self.cfg), "--state", str(self.state), str(order_file))
        self.assertEqual((pushed.returncode, pushed.stdout), (3, ""))
        self.assertIn("another landcopy is at this place", pushed.stderr)
        self.assertIsNone(drain.poll())

        code, out, err = finish()
        self.assertEqual((code, out), (0, f"landcopy: done\tpublic\t{good}\t{commit_b}\t\n"), err)
        self.assertEqual(self.place_state("public")["pending"][good]["new"], commit_c)
        self.assertEqual(self.counts(commit_c), 0)
        self.assertEqual(self.drain().returncode, 0)
        self.assertEqual(self.there(self.public), commit_c)
        self.assertEqual(self.place_state("public")["pending"], {})

    def move_place(self, old_address, name):
        """The settings give the place of `old_address` a new one: a copy of what stands there now."""
        moved = self.root / name
        git_run(None, "clone", "-q", "--bare", str(old_address), str(moved))
        self.write_config(self.cfg.read_text(encoding="utf-8").replace(str(old_address), str(moved)))
        return moved

    def test_an_order_for_a_new_address_outlives_the_copy_to_the_old_one(self):
        good = "refs/heads/good"
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.queue_order(build_order(self.src, self.mirror, good, self.commit_a, commit_b))
        _, finish = self.hanging_drain(self.mirror)
        moved = self.move_place(self.mirror, "moved.git")
        self.queue_order(build_order(self.src, moved, good, self.commit_a, commit_b))
        self.assertEqual(finish()[0], 0)
        self.assertEqual(self.place_state("mirror")["pending"][good]["new"], commit_b)
        self.assertEqual(self.counts(commit_b), 1)
        self.assertEqual(self.drain().returncode, 0)
        self.assertEqual(self.there(moved), commit_b)
        self.assertEqual(self.counts(commit_b), 0)

    def test_an_order_for_a_new_address_is_not_sent_to_the_old_one(self):
        good, latest = "refs/heads/good", "refs/heads/latest"
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        git_run(self.mirror, "update-ref", latest, self.commit_a)
        for name in (good, latest):
            self.queue_order(build_order(self.src, self.mirror, name, self.commit_a, commit_b))
        _, finish = self.hanging_drain(self.mirror)
        moved = self.move_place(self.mirror, "moved.git")
        self.queue_order(build_order(self.src, moved, latest, self.commit_a, commit_c))
        code, out, err = finish()
        self.assertEqual((code, out), (1, f"landcopy: done\tmirror\t{good}\t{commit_b}\t\nlandcopy: new-address\tmirror\n"), err)
        self.assertEqual(self.there(self.mirror, latest), self.commit_a)
        self.assertEqual(self.drain().returncode, 0)
        self.assertEqual([self.there(moved, good), self.there(moved, latest)], [commit_b, commit_c])
        self.assertEqual(self.counts(commit_c, latest), 0)

    def test_a_push_to_a_new_address_is_recorded(self):
        good = "refs/heads/good"
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        for target in (self.mirror, self.public):
            self.push_order(build_order(self.src, target, good, self.commit_a, commit_b))
        moved = self.move_place(self.mirror, "moved.git")
        self.assertEqual(self.counts(commit_b), 1)
        self.push_order(build_order(self.src, moved, good, self.commit_a, commit_b))
        self.assertEqual(self.counts(commit_b), 0)
        open_copy = self.move_place(self.public, "open.git")
        git_run(open_copy, "update-ref", good, self.foreign_commit(open_copy))
        reply, _, _ = self.push_order(build_order(self.src, open_copy, good, self.commit_a, commit_b))
        self.assertEqual(reply["why"], "foreign commit stopped the copy")
        self.assertTrue(self.place_state("public")["stopped"])

    def test_a_short_change_of_the_state_is_waited_for(self):
        self.state.mkdir()
        with open(self.state / "landcopy.lock", "a+") as stream:
            fcntl.flock(stream.fileno(), fcntl.LOCK_EX)
            release = threading.Timer(1.0, fcntl.flock, (stream.fileno(), fcntl.LOCK_UN))
            release.start()
            self.addCleanup(release.join)
            self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, self.commit_a))
            release.join()

    def test_another_address_under_the_same_label_starts_anew(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.push_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(self.counts(commit_b), 0)
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        empty = self.root / "empty.git"
        git_run(None, "init", "-q", "--bare", str(empty))
        self.write_config(self.cfg.read_text(encoding="utf-8").replace(str(self.mirror), str(empty)))
        self.assertEqual(self.counts(commit_b), 1)
        self.assertEqual(self.drain().returncode, 0)
        self.assertEqual(self.there(empty), commit_c)
        self.assertEqual(self.counts(commit_b), 0)

    def test_a_late_order_neither_stops_nor_winds_back(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        commit_d = self.make_commit(self.src, "d.txt", "delta\n", "commit D")
        for label, target in (("public", self.public), ("mirror", self.mirror)):
            with self.subTest(label=label):
                late = build_order(self.src, target, "refs/heads/good", self.commit_a, commit_b)
                self.push_order(build_order(self.src, target, "refs/heads/good", self.commit_a, commit_c))
                reply, _, _ = self.push_order(late)
                self.assertEqual((reply["result"], reply["commit"]), ("was-done", commit_c))
                self.assertEqual(reply["why"], "the place is further on")
                self.queue_order(late)
                drained = self.drain()
                self.assertEqual(drained.returncode, 0)
                self.assertIn("further on", drained.stdout)
                self.assertEqual(self.place_state(label)["pending"], {})
                self.assertFalse(self.place_state(label)["stopped"])
                self.assertEqual(self.there(target), commit_c)
                reply, _, _ = self.push_order(build_order(self.src, target, "refs/heads/good", commit_c, commit_d))
                self.assertEqual(reply["result"], "done")
        self.assertFalse((self.state / "notices.log").exists())

    def test_a_release_mark_never_moves(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        commit_d = self.make_commit(self.src, "d.txt", "delta\n", "commit D")
        self.push_order(build_order(self.src, self.public, "refs/heads/good", self.commit_a, commit_b))
        self.push_order(build_order(self.src, self.public, "refs/tags/v1", ZERO, commit_c))
        back, _, _ = self.push_order(build_order(self.src, self.public, "refs/tags/v1", commit_c, commit_b))
        self.assertEqual((back["result"], back["commit"]), ("moved-there", commit_c))
        onward, _, _ = self.push_order(build_order(self.src, self.public, "refs/tags/v1", commit_c, commit_d))
        self.assertEqual((onward["result"], onward["commit"]), ("refused-there", commit_c))
        self.assertIn("without force", onward["why"])
        self.assertEqual(self.there(self.public, "refs/tags/v1"), commit_c)
        self.assertFalse(self.place_state("public")["stopped"])

    def test_a_late_order_does_not_replace_a_newer_one(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        commit_c = self.make_commit(self.src, "c.txt", "gamma\n", "commit C")
        self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", commit_b, commit_c))
        said = self.queue_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b))
        self.assertEqual(said, f"landcopy: kept\tmirror\trefs/heads/good\t{commit_c}\n")
        self.assertEqual(self.drain().returncode, 0)
        self.assertEqual(self.there(self.mirror), commit_c)

    def test_a_key_that_is_no_file_is_refused_at_once(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        pipe = self.root / "pipe-key"
        os.mkfifo(pipe)
        for key in (pipe, self.root):
            order_file = self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key=str(key)))
            res = self.run_lc("push", "--config", str(self.cfg), str(order_file), timeout=20)
            self.assertEqual(parse_copied(res.stdout)["result"], "refused")
            self.assertIn("key file", parse_copied(res.stdout)["why"])
        self.assertEqual(self.there(self.mirror), self.commit_a)

    def test_a_relative_key_path_is_refused(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        (self.root / "rel.key").write_text("made up\n", encoding="utf-8")
        order_file = self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, commit_b, key="rel.key"))
        res = self.run_lc("push", "--config", str(self.cfg), str(order_file), cwd=self.root)
        self.assertEqual(parse_copied(res.stdout)["result"], "refused")
        self.assertIn("absolute", parse_copied(res.stdout)["why"])
        self.assertNotIn("rel.key", res.stdout + res.stderr)
        self.one_place("second-machine", self.mirror, 'key = "rel.key"\n')
        res = self.run_lc("status", "--config", str(self.cfg), "--state", str(self.state), cwd=self.root)
        self.assertEqual(res.returncode, 1)
        self.assertIn("absolute", res.stderr)
        self.assertNotIn("rel.key", res.stdout + res.stderr)

    def test_a_relative_address_is_one_place_for_reading_and_pushing(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        self.one_place("second-machine", "../mirror.git")
        order_file = self.write_order(build_order(self.src, "../mirror.git", "refs/heads/good", self.commit_a, commit_b))
        res = self.run_lc("push", "--config", str(self.cfg), str(order_file), cwd=self.root)
        self.assertEqual(parse_copied(res.stdout)["result"], "done")

    def test_a_queued_order_leaves_no_trace_of_a_key(self):
        commit_b = self.make_commit(self.src, "b.txt", "beta\n", "commit B")
        marks = []
        keys = {}
        for name in ("order", "place"):
            keys[name] = self.root / f"path_marker_{name}"
            keys[name].write_text(f"content_marker_{name}\n", encoding="utf-8")
            marks += [f"path_marker_{name}", f"content_marker_{name}"]
        url = "ssh://git@copy.example.invalid" + str(self.mirror)
        self.one_place("second-machine", url, f'key = "{keys["place"]}"\n')
        written = self.queue_order(build_order(self.src, url, "refs/heads/good", self.commit_a, commit_b, key=str(keys["order"])))
        tells = "cat \"$2\" >&2\n"
        runs = "exec sh -c \"$last\"\n"
        for body, now, result in (
            (tells + "echo 'Permission denied (publickey).' >&2\nexit 255\n", 0, "refused-there"),
            (tells + "exit 255\n", 0, "not-reached"),
            (f"case \"$last\" in *receive-pack*) {tells} exit 255;; esac\n" + runs, 10, "not-reached"),
            (runs, 30, "done"),
        ):
            res = self.drain(now, env=self.fake_ssh_env(body))
            self.assertTrue(res.stdout.startswith(f"landcopy: {result}\t"), res.stdout + res.stderr)
            files = [path.read_text(encoding="utf-8") for path in sorted(self.state.rglob("*")) if path.is_file()]
            self.assertGreaterEqual(len(files), 2)
            written += res.stdout + res.stderr + "".join(files)
        self.assertEqual(self.there(self.mirror), commit_b)
        for mark in marks:
            self.assertNotIn(mark, written)

    def test_values_that_are_no_number_or_name_are_refused_by_name(self):
        nested = self.root / "nested.toml"
        nested.write_text('[places.a]\nkind = "second-machine"\naddress = "x"\nnames = [["a"]]\n', encoding="utf-8")
        order_file = self.write_order(build_order(self.src, self.mirror, "refs/heads/good", self.commit_a, self.commit_a))
        for words in (
            ("status", "--config", str(nested), "--state", str(self.state)),
            ("backoff", "9" * 5000),
            ("queue", "--config", str(self.cfg), "--state", str(self.state), "--now", "9" * 5000, str(order_file)),
        ):
            res = self.run_lc(*words)
            self.assertEqual(res.returncode, 1)
            self.assertTrue(res.stderr.startswith("landcopy: "), res.stderr[:200])
            self.assertNotIn("Traceback", res.stderr)


if __name__ == "__main__":
    unittest.main()
