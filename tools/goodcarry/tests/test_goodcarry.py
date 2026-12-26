"""Tests for tools/goodcarry/goodcarry against real git repositories.

Uses stand-in whatships and host programs in a temporary folder, with no network,
invented names and emails, and no leftover directories.
"""

import fcntl
import json
import os
import pathlib
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "goodcarry"

DONE = 0
FAILED = 1
USAGE = 2
STOP = 3
LOCKED = 4
SIGNAL_BASE = 128

CARRIED_LIMIT = 65536
LANDINGS_LIMIT = 4096

DIGEST_A = "a" * 64
DIGEST_B = "b" * 64

IDENTITY = {
    "GIT_AUTHOR_NAME": "Test Author",
    "GIT_AUTHOR_EMAIL": "author@example.invalid",
    "GIT_COMMITTER_NAME": "Test Committer",
    "GIT_COMMITTER_EMAIL": "committer@example.invalid",
}

STANDIN_HOST = r"""#!/usr/bin/env python3
import argparse
import json
import os
import pathlib
import signal
import sys

DB_PATH = pathlib.Path(os.environ["GC_HOST_DB"])
LOG_PATH = pathlib.Path(os.environ["GC_HOST_LOG"])
MODE_PATH = pathlib.Path(os.environ["GC_HOST_MODE"])


def load_db():
    if not DB_PATH.is_file():
        return {"next_id": 1, "requests": []}
    return json.loads(DB_PATH.read_text(encoding="utf-8"))


def save_db(db):
    tmp = DB_PATH.with_suffix(".tmp")
    tmp.write_text(json.dumps(db, indent=2) + "\n", encoding="utf-8")
    tmp.replace(DB_PATH)


def read_mode():
    if not MODE_PATH.is_file():
        return {}
    return json.loads(MODE_PATH.read_text(encoding="utf-8"))


def log_call(entry):
    with LOG_PATH.open("a", encoding="utf-8") as stream:
        stream.write(json.dumps(entry) + "\n")


parser = argparse.ArgumentParser()
sub = parser.add_subparsers(dest="cmd", required=True)

p_list = sub.add_parser("list")
p_list.add_argument("--repo", required=True)
p_list.add_argument("--base", required=True)
p_list.add_argument("--head", required=True)
p_list.add_argument("--app", required=True)

p_create = sub.add_parser("create")
p_create.add_argument("--repo", required=True)
p_create.add_argument("--base", required=True)
p_create.add_argument("--head", required=True)
p_create.add_argument("--good", required=True)
p_create.add_argument("--app", required=True)
p_create.add_argument("--title", required=True)

p_update = sub.add_parser("update")
p_update.add_argument("--repo", required=True)
p_update.add_argument("--id", required=True)
p_update.add_argument("--base", required=True)
p_update.add_argument("--head", required=True)
p_update.add_argument("--good", required=True)
p_update.add_argument("--app", required=True)
p_update.add_argument("--title", required=True)

args = parser.parse_args()
mode = read_mode()
db = load_db()

if args.cmd == "list":
    log_call({"cmd": "list", "base": args.base, "head": args.head, "app": args.app})
    if mode.get("list_fail"):
        sys.stderr.write("host list unavailable\n")
        sys.exit(1)
    if mode.get("list_bad_json"):
        sys.stdout.write("{not json")
        sys.exit(0)
    if "list_override" in mode:
        sys.stdout.write(json.dumps(mode["list_override"]))
        sys.exit(0)
    sys.stdout.write(json.dumps(db["requests"]))
    sys.exit(0)

body = sys.stdin.read()

if args.cmd == "create":
    req_id = f"req-{db['next_id']}"
    db["next_id"] += 1
    record = {
        "id": req_id,
        "head": args.good,
        "base": args.base,
        "app": args.app,
        "title": args.title,
        "body": body,
    }
    db["requests"].append(record)
    save_db(db)
    log_call({"cmd": "create", "base": args.base, "head": args.head, "app": args.app, "id": req_id, "good": args.good, "title": args.title, "body": body})
    if mode.get("kill_parent_on_create"):
        os.kill(os.getppid(), signal.SIGKILL)
        sys.exit(1)
    if mode.get("fail_after_create"):
        sys.stderr.write("connection lost after create\n")
        sys.exit(1)
    if mode.get("bad_json_after_create"):
        sys.stdout.write('{"id": "req-1", "id": "req-1"}')
        sys.exit(0)
    sys.stdout.write(json.dumps({"id": req_id}))
    sys.exit(0)

if args.cmd == "update":
    found = None
    for item in db["requests"]:
        if item["id"] == args.id:
            item["head"] = args.good
            item["title"] = args.title
            item["body"] = body
            found = item
            break
    save_db(db)
    log_call({"cmd": "update", "base": args.base, "head": args.head, "app": args.app, "id": args.id, "good": args.good, "title": args.title, "body": body})
    if found is None:
        sys.stderr.write("unknown request id\n")
        sys.exit(1)
    if mode.get("update_wrong_id"):
        sys.stdout.write(json.dumps({"id": "req-wrong"}))
        sys.exit(0)
    sys.stdout.write(json.dumps({"id": args.id}))
    sys.exit(0)
"""

STANDIN_WHATSHIPS = r"""#!/usr/bin/env python3
import os
import pathlib
import sys
import time

LOG_PATH = pathlib.Path(os.environ["GC_WS_LOG"])
RESP_PATH = pathlib.Path(os.environ["GC_WS_RESP"])

with LOG_PATH.open("a", encoding="utf-8") as stream:
    stream.write(" ".join(sys.argv[1:]) + "\n")

if os.environ.get("GC_WS_SLEEP"):
    time.sleep(float(os.environ["GC_WS_SLEEP"]))

lines = RESP_PATH.read_text(encoding="utf-8")
code = int(os.environ.get("GC_WS_CODE", "0"))
sys.stdout.write(lines)
sys.exit(code)
"""

SLOW_WHATSHIPS = r"""#!/usr/bin/env python3
import os
import pathlib
import signal
import subprocess
import sys
import tempfile

LOG_PATH = pathlib.Path(os.environ["GC_WS_LOG"])
if os.environ.get("GC_WS_STUBBORN"):
    signal.signal(signal.SIGINT, signal.SIG_IGN)


def log(text):
    with LOG_PATH.open("a", encoding="utf-8") as stream:
        stream.write(text + "\n")


with tempfile.TemporaryDirectory(prefix="whatships-") as work:
    (pathlib.Path(work) / "tree").mkdir()
    child = subprocess.Popen(["sleep", "600"])
    log(f"started {os.getpid()} {child.pid}")
    try:
        child.wait()
    finally:
        log("cleaned")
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


def git_run(repo, *args, check=True):
    env = clean_env(IDENTITY)
    cmd = ["git", "-C", str(repo), *args] if repo is not None else ["git", *args]
    res = subprocess.run(cmd, env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=60)
    if check and res.returncode != 0:
        raise AssertionError(f"git failed ({res.returncode}): {cmd}\n{res.stderr}")
    return res


def landing_message(subject, landing, place=1, total=1, changes=("10.1",), takes_back=None, breaks=()):
    lines = [subject, "", f"Landing: {landing} {place}/{total}"]
    for change in changes:
        lines.append(f"Landing-change: {change}")
    qhex = f"{landing:064x}"
    lines.append(f"Landing-question: sha256:{qhex}")
    if takes_back is not None:
        lines.append(f"Landing-takes-back: {takes_back}")
    for path in breaks:
        lines.append(f"Landing-breaks: {path}")
    return "\n".join(lines) + "\n"


class GoodcarryCase(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="goodcarry-test-")
        self.root = pathlib.Path(self.tmp.name)
        self.trees = {}
        self.repo = self.root / "repo"
        self.state = self.root / "state"
        self.repo.mkdir()
        self.state.mkdir()

        git_run(self.repo, "init", "--initial-branch=good")
        git_run(self.repo, "config", "user.name", "Test Author")
        git_run(self.repo, "config", "user.email", "author@example.invalid")

        self.base_commit = self.commit_file("app.txt", "v0\n", landing_message("base", 100, changes=("100.1",)))
        git_run(self.repo, "branch", "delivery", self.base_commit)

        self.host_db = self.root / "host_db.json"
        self.host_log = self.root / "host_log.jsonl"
        self.host_mode = self.root / "host_mode.json"
        self.host_script = self.root / "standin_host"
        self.host_script.write_text(STANDIN_HOST, encoding="utf-8")
        self.host_script.chmod(0o755)

        self.ws_log = self.root / "ws_log.txt"
        self.ws_resp = self.root / "ws_resp.txt"
        self.ws_script = self.root / "standin_whatships"
        self.ws_script.write_text(STANDIN_WHATSHIPS, encoding="utf-8")
        self.ws_script.chmod(0o755)

        self.set_whatships(f"app=demo program=changed systems=core\nship 1 demo changed core {DIGEST_A} {DIGEST_B} 1\n")

    def tearDown(self):
        self.tmp.cleanup()

    def set_whatships(self, text):
        self.ws_resp.write_text(text, encoding="utf-8")

    def set_host_mode(self, mode):
        self.host_mode.write_text(json.dumps(mode), encoding="utf-8")

    def host_calls(self):
        if not self.host_log.is_file():
            return []
        return [json.loads(line) for line in self.host_log.read_text(encoding="utf-8").splitlines() if line.strip()]

    def ws_calls(self):
        if not self.ws_log.is_file():
            return []
        return [line for line in self.ws_log.read_text(encoding="utf-8").splitlines() if line.strip()]

    def commit_file(self, name, content, message):
        path = self.repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")
        git_run(self.repo, "add", name)
        git_run(self.repo, "commit", "-m", message)
        return git_run(self.repo, "rev-parse", "HEAD").stdout.strip()

    def make_commit_on_ref(self, ref, filename, content, message, parents):
        env = clean_env(IDENTITY)
        blob_res = subprocess.run(
            ["git", "-C", str(self.repo), "hash-object", "-w", "--stdin"],
            env=env,
            input=content,
            capture_output=True,
            text=True,
            check=True,
        )
        blob_id = blob_res.stdout.strip()
        base_tree = git_run(self.repo, "rev-parse", f"{parents[0]}^{{tree}}").stdout.strip()
        if "/" in filename:
            raise AssertionError("nested filenames not needed in helper")
        idx_file = self.root / "tmp.index"
        idx_env = dict(env)
        idx_env["GIT_INDEX_FILE"] = str(idx_file)
        subprocess.run(["git", "-C", str(self.repo), "read-tree", base_tree], env=idx_env, check=True)
        subprocess.run(
            ["git", "-C", str(self.repo), "update-index", "--add", "--cacheinfo", f"100644,{blob_id},{filename}"],
            env=idx_env,
            check=True,
        )
        tree_id = subprocess.run(
            ["git", "-C", str(self.repo), "write-tree"],
            env=idx_env,
            capture_output=True,
            text=True,
            check=True,
        ).stdout.strip()
        if idx_file.exists():
            idx_file.unlink()
        args = ["commit-tree", tree_id]
        for parent in parents:
            args.extend(["-p", parent])
        args.extend(["-m", message])
        commit_id = git_run(self.repo, *args).stdout.strip()
        git_run(self.repo, "update-ref", ref, commit_id)
        return commit_id

    def make_merge_commit_with_tree(self, ref, tree_source, message, parents):
        tree_id = git_run(self.repo, "rev-parse", f"{tree_source}^{{tree}}").stdout.strip()
        args = ["commit-tree", tree_id]
        for parent in parents:
            args.extend(["-p", parent])
        args.extend(["-m", message])
        commit_id = git_run(self.repo, *args).stdout.strip()
        git_run(self.repo, "update-ref", ref, commit_id)
        return commit_id

    def run_gc(self, good="good", branch="delivery", app="demo", state=None, extra_env=None, ws=None, host=None, extra_args=(), script=SCRIPT):
        env = clean_env({
            "GC_HOST_DB": str(self.host_db),
            "GC_HOST_LOG": str(self.host_log),
            "GC_HOST_MODE": str(self.host_mode),
            "GC_WS_LOG": str(self.ws_log),
            "GC_WS_RESP": str(self.ws_resp),
        })
        if extra_env:
            env.update(extra_env)
        cmd = [
            sys.executable, "-I", "-B", str(script),
            str(self.repo), good, branch, app,
            "--host", str(host or self.host_script),
        ]
        if ws is not False:
            cmd.extend(["--whatships", str(ws or self.ws_script)])
        if state is not False:
            cmd.extend(["--state", str(state or self.state)])
        cmd.extend(extra_args)
        return subprocess.run(cmd, env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=60)

    def test_an_unchanged_program_asks_for_nothing(self):
        newest = self.commit_file("notes.txt", "doc\n", landing_message("docs only", 101, changes=("101.1",)))
        self.set_whatships(
            f"app=demo program=same systems=-\nnothing will be restarted\nship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n"
        )
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("unchanged", res.stdout)
        self.assertEqual(self.host_calls(), [])
        self.assertEqual(self.ws_calls(), [f"--root {self.repo} {self.base_commit} {newest}"])

    def test_the_request_brings_good_to_the_branch(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 111))
        self.assertIn("created id=req-1", self.run_gc().stdout)
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 112))
        self.assertIn("updated id=req-1", self.run_gc().stdout)
        calls = self.host_calls()
        self.assertEqual([call["cmd"] for call in calls], ["list", "create", "list", "update"])
        for call in calls:
            self.assertEqual((call["base"], call["head"], call["app"]), ("refs/heads/delivery", "refs/heads/good", "demo"), call["cmd"])

    def test_ten_goods_and_one_request(self):
        last_good = self.base_commit
        for idx in range(1, 11):
            last_good = self.commit_file(
                "app.txt",
                f"v{idx}\n",
                landing_message(f"change {idx}", 200 + idx, changes=(f"{idx}.1",)),
            )
            res = self.run_gc()
            self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
            if idx == 1:
                self.assertIn("created id=req-1", res.stdout)
            else:
                self.assertIn("updated id=req-1", res.stdout)

        calls = self.host_calls()
        creates = [c for c in calls if c["cmd"] == "create"]
        updates = [c for c in calls if c["cmd"] == "update"]
        self.assertEqual(len(creates), 1)
        self.assertEqual(len(updates), 9)
        self.assertTrue(all(c["id"] == "req-1" for c in updates))
        final_body = updates[-1]["body"]
        for idx in range(1, 11):
            self.assertIn(f"Landing {200 + idx} ", final_body)
            self.assertIn(f"change {idx}", final_body)
        db = json.loads(self.host_db.read_text(encoding="utf-8"))
        self.assertEqual(len(db["requests"]), 1)
        self.assertEqual(db["requests"][0]["head"], last_good)

    def test_a_commit_on_the_branch_that_was_never_good_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 301))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.assertIn("created id=req-1", res1.stdout)

        # rogue commit X pushed directly onto delivery (never good)
        rogue = self.make_commit_on_ref("refs/heads/delivery", "rogue.txt", "oops\n", "rogue commit", [self.base_commit])
        # Then request req-1 is merged on top of X so the newest commit M has tree(M) == tree(g1)
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take req-1", [rogue, g1])
        # Move good forward to g2
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 302))

        calls_before = len(self.host_calls())
        ws_before = len(self.ws_calls())
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("never_good_commit", res2.stdout)
        self.assertIn(rogue[:12], res2.stdout)
        self.assertEqual(len(self.host_calls()), calls_before)
        self.assertEqual(len(self.ws_calls()), ws_before)

    def test_reverted_never_good_commit_on_branch_stops_it(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 311))
        rogue = self.make_commit_on_ref("refs/heads/delivery", "rogue.txt", "bad\n", "bad", [self.base_commit])
        self.make_merge_commit_with_tree("refs/heads/delivery", self.base_commit, "revert bad", [rogue])
        res = self.run_gc()
        self.assertEqual(res.returncode, STOP, res.stdout + res.stderr)
        self.assertIn("never_good_commit", res.stdout)
        self.assertEqual(self.host_calls(), [])

    def test_another_tree_after_the_request_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 401))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.assertIn("created id=req-1", res1.stdout)

        # Request taken, but resulting tree differs from g1
        self.make_commit_on_ref("refs/heads/delivery", "app.txt", "v1-altered\n", "altered take", [self.base_commit, g1])
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 402))

        calls_after_1 = len(self.host_calls())
        ws_after_1 = len(self.ws_calls())
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("tree_mismatch", res2.stdout)
        self.assertEqual(len(self.host_calls()), calls_after_1)
        self.assertEqual(len(self.ws_calls()), ws_after_1)

        # Subsequent call stays stopped until a person looks and removes state.json
        res3 = self.run_gc()
        self.assertEqual(res3.returncode, STOP, res3.stdout + res3.stderr)
        self.assertIn("previous_stop", res3.stdout)
        self.assertEqual(len(self.host_calls()), calls_after_1)
        self.assertEqual(len(self.ws_calls()), ws_after_1)

    def test_a_stop_between_asking_and_noting(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 501))
        self.set_host_mode({"kill_parent_on_create": True})
        res1 = self.run_gc()
        self.assertNotEqual(res1.returncode, DONE)

        # Pending state was saved before create ran
        saved = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(saved["status"], "pending")
        self.assertEqual(saved["request_good"], g1)
        self.assertIsNone(saved["request_id"])

        # Next run sees the open request via host list and makes NO second create
        self.set_host_mode({})
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("current id=req-1", res2.stdout)

        creates = [c for c in self.host_calls() if c["cmd"] == "create"]
        self.assertEqual(len(creates), 1)
        saved2 = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(saved2["status"], "open")
        self.assertEqual(saved2["request_id"], "req-1")

    def test_stop_after_create_when_host_fails_or_state_deleted(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 511))
        self.set_host_mode({"fail_after_create": True})
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, FAILED, res1.stdout + res1.stderr)

        # Even if state.json is completely missing, host list prevents a second request
        (self.state / "state.json").unlink()
        self.set_host_mode({})
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 512))
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("updated id=req-1", res2.stdout)
        creates = [c for c in self.host_calls() if c["cmd"] == "create"]
        self.assertEqual(len(creates), 1)

    def test_whatships_non_zero_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 601))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n")
        res = self.run_gc(extra_env={"GC_WS_CODE": "3"})
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_empty_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 602))
        self.set_whatships("")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        self.assertIn("whatships returned empty output", create["body"])

    def test_whatships_unknown_ship_row_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 603))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\nship 1 other weird\n")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_wrong_version_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 604))
        self.set_whatships(f"ship 2 demo same - {DIGEST_A} {DIGEST_A} 0\n")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_mismatched_digests_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 605))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_B} 0\n")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_missing_app_row_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 606))
        self.set_whatships(f"ship 1 other same - {DIGEST_A} {DIGEST_A} 0\n")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_duplicate_app_row_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 607))
        self.set_whatships(
            f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n"
            f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n"
        )
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_ignores_human_lines_reads_ship_1_only(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 608))
        # Human line says same, but there is no ship 1 row -> counts as changed
        self.set_whatships("app=demo program=same systems=-\nnothing will be restarted\n")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_whatships_missing_program_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 609))
        missing = self.root / "no-such-whatships"
        res = self.run_gc(ws=missing)
        self.assertEqual(res.returncode, FAILED)
        # Non-existent explicit --whatships is refused (usage/error);
        # executable failing to exec counts as changed:
        bad_exec = self.root / "bad-whatships"
        bad_exec.write_text("#!/no/such/interpreter\n", encoding="utf-8")
        bad_exec.chmod(0o755)
        res2 = self.run_gc(ws=bad_exec)
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("created id=req-1", res2.stdout)

    def test_whatships_oversized_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 610))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n" + ("x" * (2 * 1024 * 1024)))
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_two_calls_at_once_second_does_nothing(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 701))
        lock_file = self.state / "goodcarry.lock"
        fd = os.open(lock_file, os.O_CREAT | os.O_RDWR, 0o600)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            res = self.run_gc()
            self.assertEqual(res.returncode, LOCKED, res.stdout + res.stderr)
            self.assertIn("locked", res.stdout)
            self.assertEqual(self.ws_calls(), [])
            self.assertEqual(self.host_calls(), [])
        finally:
            os.close(fd)

        # Also test two real processes racing via sleep in whatships
        proc1 = subprocess.Popen(
            [
                sys.executable, "-I", "-B", str(SCRIPT),
                str(self.repo), "good", "delivery", "demo",
                "--host", str(self.host_script),
                "--whatships", str(self.ws_script),
                "--state", str(self.state),
            ],
            env=clean_env({
                "GC_HOST_DB": str(self.host_db),
                "GC_HOST_LOG": str(self.host_log),
                "GC_HOST_MODE": str(self.host_mode),
                "GC_WS_LOG": str(self.ws_log),
                "GC_WS_RESP": str(self.ws_resp),
                "GC_WS_SLEEP": "0.6",
            }),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        time.sleep(0.2)
        res2 = self.run_gc()
        out1, err1 = proc1.communicate(timeout=30)
        self.assertEqual(proc1.returncode, DONE, out1 + err1)
        self.assertEqual(res2.returncode, LOCKED, res2.stdout + res2.stderr)
        creates = [c for c in self.host_calls() if c["cmd"] == "create"]
        self.assertEqual(len(creates), 1)

    def test_two_open_requests_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 801))
        self.set_host_mode({
            "list_override": [
                {"id": "req-1", "head": g1, "body": "a"},
                {"id": "req-2", "head": g1, "body": "b"},
            ]
        })
        res = self.run_gc()
        self.assertEqual(res.returncode, STOP, res.stdout + res.stderr)
        self.assertIn("multiple_open_requests", res.stdout)
        creates = [c for c in self.host_calls() if c["cmd"] == "create"]
        self.assertEqual(len(creates), 0)

    def test_valid_merge_take_advances_cleanly(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 811))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        merge1 = self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take req-1", [self.base_commit, g1])
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")

        g2 = self.commit_file("app.txt", "v2\n", landing_message("good 2", 812))
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("created id=req-2", res2.stdout)

        # The first merge stays outside of good for ever and is judged again from git
        self.make_merge_commit_with_tree("refs/heads/delivery", g2, "take req-2", [merge1, g2])
        self.host_db.write_text(json.dumps({"next_id": 3, "requests": []}), encoding="utf-8")
        self.commit_file("app.txt", "v3\n", landing_message("good 3", 813))
        res3 = self.run_gc()
        self.assertEqual(res3.returncode, DONE, res3.stdout + res3.stderr)
        self.assertIn("created id=req-3", res3.stdout)

    def test_fast_forward_take_advances_cleanly(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 821))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        git_run(self.repo, "update-ref", "refs/heads/delivery", g1)
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")
        # Same commit -> unchanged without calling whatships or host
        ws_before = len(self.ws_calls())
        host_before = len(self.host_calls())
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("unchanged", res2.stdout)
        self.assertEqual(len(self.ws_calls()), ws_before)
        self.assertEqual(len(self.host_calls()), host_before)

    def test_multi_commit_landing_deduplicated(self):
        self.commit_file(
            "a.txt", "1\n",
            landing_message("step one", 901, place=1, total=2, changes=("11.1",), breaks=("lib/a",)),
        )
        self.commit_file(
            "b.txt", "2\n",
            landing_message("step two", 901, place=2, total=2, changes=("11.1", "12.2"), takes_back=850, breaks=("lib/b",)),
        )
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        self.assertEqual(create["body"].count("- Landing 901 "), 1)
        self.assertIn("11.1", create["body"])
        self.assertIn("12.2", create["body"])
        self.assertIn("takes back: 850", create["body"])
        self.assertIn("lib/a", create["body"])
        self.assertIn("lib/b", create["body"])
        self.assertIn("step two", create["body"])

    def test_commit_without_landing_line_is_named(self):
        c1 = self.commit_file("plain.txt", "hi\n", "plain commit message\n")
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        self.assertIn(c1[:12], create["body"])
        self.assertIn("no landing line", create["body"])
        self.assertIn("plain commit message", create["body"])

    def test_request_body_sanitizes_control_chars(self):
        self.commit_file("ctrl.txt", "x\n", landing_message("sub\twith\x07ctrl", 921, breaks=("lib/a\tb",)))
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        self.assertNotIn("\t", create["body"])
        self.assertNotIn("\x07", create["body"])
        self.assertIn("sub?with?ctrl", create["body"])

    def test_corrupt_state_refused(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 931))
        dup_state = (
            '{"version": 1, "status": "idle", "stopped": true, "stopped": false, '
            '"stop_reason": "", "request_id": null, "request_base": null, '
            '"request_good": null, "request_tree": null}'
        )
        (self.state / "state.json").write_text(dup_state, encoding="utf-8")
        res = self.run_gc()
        self.assertEqual(res.returncode, FAILED, res.stdout + res.stderr)
        self.assertIn("duplicate JSON key", res.stderr)
        self.assertEqual(self.host_calls(), [])

    def test_host_list_failure_makes_no_request(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 941))
        self.set_host_mode({"list_fail": True})
        res = self.run_gc()
        self.assertEqual(res.returncode, FAILED, res.stdout + res.stderr)
        self.assertEqual([c for c in self.host_calls() if c["cmd"] == "create"], [])

        self.set_host_mode({"list_bad_json": True})
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, FAILED, res2.stdout + res2.stderr)
        self.assertEqual([c for c in self.host_calls() if c["cmd"] == "create"], [])

    def test_host_update_wrong_id_fails(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 945))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 946))
        self.set_host_mode({"update_wrong_id": True})
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, FAILED, res2.stdout + res2.stderr)
        saved = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(saved["status"], "pending")

    def test_invalid_arguments_and_refs_refused(self):
        res0 = self.run_gc(app="-bad")
        self.assertEqual(res0.returncode, USAGE)
        res1 = self.run_gc(app="bad/app")
        self.assertEqual(res1.returncode, FAILED)
        res2 = self.run_gc(good="missing-ref")
        self.assertEqual(res2.returncode, FAILED)
        res3 = self.run_gc(branch="bad..ref")
        self.assertEqual(res3.returncode, FAILED)
        res4 = subprocess.run(
            [sys.executable, "-I", "-B", str(SCRIPT)],
            env=clean_env(),
            capture_output=True,
            text=True,
        )
        self.assertEqual(res4.returncode, USAGE)

    def test_bare_repo_supported(self):
        bare = self.root / "bare.git"
        git_run(None, "clone", "--bare", str(self.repo), str(bare))
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 961))
        git_run(self.repo, "push", str(bare), "good:good")
        env = clean_env({
            "GC_HOST_DB": str(self.host_db),
            "GC_HOST_LOG": str(self.host_log),
            "GC_HOST_MODE": str(self.host_mode),
            "GC_WS_LOG": str(self.ws_log),
            "GC_WS_RESP": str(self.ws_resp),
        })
        res = subprocess.run(
            [
                sys.executable, "-I", "-B", str(SCRIPT),
                str(bare), "good", "delivery", "demo",
                "--host", str(self.host_script),
                "--whatships", str(self.ws_script),
            ],
            env=env,
            stdin=subprocess.DEVNULL,
            capture_output=True,
            text=True,
            timeout=60,
        )
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)
        self.assertTrue((bare / "goodcarry").is_dir())

    def test_body_size_limit_summarizes(self):
        # Create commits with multiple Landing-breaks paths to cross the 64 KiB body limit
        long_paths = tuple(f"a/{idx}/" + ("segment/" * 30) + "leaf" for idx in range(4))
        for idx in range(1, 70):
            self.commit_file(
                "app.txt",
                f"v{idx}\n",
                landing_message(f"big {idx}", 1000 + idx, breaks=long_paths),
            )
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        self.assertLessEqual(len(create["body"].encode("utf-8")), 65536)
        self.assertIn("... and ", create["body"])

    def test_previous_stop_blocks_until_cleared(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1101))
        state_data = {
            "version": 1,
            "status": "idle",
            "stopped": True,
            "stop_reason": "tree_mismatch",
            "request_id": None,
            "request_base": None,
            "request_good": None,
            "request_tree": None,
        }
        (self.state / "state.json").write_text(json.dumps(state_data), encoding="utf-8")
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, STOP, res1.stdout + res1.stderr)
        self.assertEqual(self.ws_calls(), [])
        self.assertEqual(self.host_calls(), [])

        # Prior stop also short-circuits before resolving refs
        res_missing = self.run_gc(good="missing-ref")
        self.assertEqual(res_missing.returncode, STOP, res_missing.stdout + res_missing.stderr)
        self.assertIn("previous_stop", res_missing.stdout)

        (self.state / "state.json").unlink()
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("created id=req-1", res2.stdout)

    def test_pending_request_taken_with_wrong_tree_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1111))
        self.set_host_mode({"kill_parent_on_create": True})
        res1 = self.run_gc()
        self.assertNotEqual(res1.returncode, DONE)
        self.set_host_mode({})
        self.make_commit_on_ref("refs/heads/delivery", "app.txt", "bad\n", "bad take", [self.base_commit, g1])
        calls_before = len(self.host_calls())
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("tree_mismatch", res2.stdout)
        self.assertEqual(len(self.host_calls()), calls_before)

    def test_same_tree_without_request_good_ancestor_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1121))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        # Same tree as g1, but parent is only base_commit (g1 is not an ancestor)
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "copied tree", [self.base_commit])
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("request_not_taken_cleanly:missing=", res2.stdout)

    def test_rewound_good_after_merge_take_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1131))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take req-1", [self.base_commit, g1])
        # Rewind good back to base_commit
        git_run(self.repo, "update-ref", "refs/heads/good", self.base_commit)
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("request_good_not_in_good", res2.stdout)

    def test_whatships_invalid_utf8_and_tab_row_count_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1141))
        bad_utf8 = self.root / "bad_utf8_ws"
        bad_utf8.write_text("#!/usr/bin/env python3\nimport sys\nsys.stdout.buffer.write(b'\\xff\\xfe')\n", encoding="utf-8")
        bad_utf8.chmod(0o755)
        res1 = self.run_gc(ws=bad_utf8)
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.assertIn("created id=req-1", res1.stdout)

        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1142))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\nship\tbogus\n")
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("updated id=req-1", res2.stdout)

    def test_empty_req_not_created_after_merge_when_whatships_fails(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1201))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.assertIn("created id=req-1", res1.stdout)
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take req-1", [self.base_commit, g1])
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")

        ws_before = len(self.ws_calls())
        host_before = len(self.host_calls())
        res2 = self.run_gc(extra_env={"GC_WS_CODE": "3"})
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("unchanged", res2.stdout)
        self.assertEqual(len(self.ws_calls()), ws_before)
        self.assertEqual(len(self.host_calls()), host_before)
        saved = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(saved["status"], "idle")

    def test_single_parent_commit_while_request_open_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1211))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        extra = self.make_merge_commit_with_tree("refs/heads/delivery", g1, "never good extra", [g1])
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1212))

        ws_before = len(self.ws_calls())
        host_before = len(self.host_calls())
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn(f"never_good_commit:{extra[:12]}", res2.stdout)
        self.assertEqual(len(self.ws_calls()), ws_before)
        self.assertEqual(len(self.host_calls()), host_before)
        saved = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertTrue(saved["stopped"])

    def test_fast_forward_to_newer_good_with_same_tree_while_open_allowed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1215))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        git_run(self.repo, "commit", "--allow-empty", "-m", landing_message("good 2 same tree", 1216))
        g2 = git_run(self.repo, "rev-parse", "HEAD").stdout.strip()
        git_run(self.repo, "update-ref", "refs/heads/delivery", g2)
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")

        ws_before = len(self.ws_calls())
        host_before = len(self.host_calls())
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("unchanged", res2.stdout)
        self.assertEqual(len(self.ws_calls()), ws_before)
        self.assertEqual(len(self.host_calls()), host_before)
        saved = json.loads((self.state / "state.json").read_text(encoding="utf-8"))
        self.assertEqual(saved["status"], "idle")

    def test_replace_ref_cannot_bypass_r47(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1221))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)

        rogue = self.make_commit_on_ref("refs/heads/delivery", "rogue.txt", "bad\n", "rogue", [self.base_commit])
        real_merge = self.make_commit_on_ref("refs/heads/delivery", "app.txt", "EVIL\n", "evil merge", [rogue, g1])
        g1_tree = git_run(self.repo, "rev-parse", f"{g1}^{{tree}}").stdout.strip()
        fake = git_run(
            self.repo, "commit-tree", g1_tree, "-p", self.base_commit, "-p", g1, "-m", "fake"
        ).stdout.strip()
        git_run(self.repo, "replace", real_merge, fake)
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1222))

        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("tree_mismatch", res2.stdout)

    def test_replace_ref_cannot_hide_rogue_commit(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1225))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)

        rogue = self.make_commit_on_ref("refs/heads/delivery", "rogue.txt", "bad\n", "rogue", [self.base_commit])
        real_merge = self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take with rogue", [rogue, g1])
        g1_tree = git_run(self.repo, "rev-parse", f"{g1}^{{tree}}").stdout.strip()
        fake = git_run(
            self.repo, "commit-tree", g1_tree, "-p", self.base_commit, "-p", g1, "-m", "fake"
        ).stdout.strip()
        git_run(self.repo, "replace", real_merge, fake)
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1226))

        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("never_good_commit", res2.stdout)

    def test_grafts_file_cannot_hide_rogue_commit(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1231))
        res1 = self.run_gc()
        self.assertEqual(res1.returncode, DONE, res1.stdout + res1.stderr)
        self.assertIn("created id=req-1", res1.stdout)

        rogue = self.make_commit_on_ref("refs/heads/delivery", "rogue.txt", "bad\n", "rogue", [self.base_commit])
        real_merge = self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take with rogue", [rogue, g1])
        grafts = self.repo / ".git" / "info" / "grafts"
        grafts.parent.mkdir(parents=True, exist_ok=True)
        grafts.write_text(f"{real_merge} {self.base_commit} {g1}\n", encoding="utf-8")
        self.host_db.write_text(json.dumps({"next_id": 2, "requests": []}), encoding="utf-8")
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1232))

        res2 = self.run_gc()
        self.assertEqual(res2.returncode, STOP, res2.stdout + res2.stderr)
        self.assertIn("never_good_commit", res2.stdout)
        self.assertIn(rogue[:12], res2.stdout)

    def test_huge_landmark_integers_treated_as_no_landing_line(self):
        huge = "9" * 5000
        c_land = self.commit_file("h1.txt", "1\n", f"huge landing\n\nLanding: {huge} 1/1\n")
        c_place = self.commit_file("h2.txt", "2\n", f"huge place\n\nLanding: 101 {huge}/{huge}\n")
        c_chg = self.commit_file("h3.txt", "3\n", f"huge change\n\nLanding: 102 1/1\nLanding-change: {huge}.1\n")
        c_ver = self.commit_file("h4.txt", "4\n", f"huge ver\n\nLanding: 103 1/1\nLanding-change: 1.{huge}\n")
        c_tb = self.commit_file("h5.txt", "5\n", f"huge tb\n\nLanding: 104 1/1\nLanding-takes-back: {huge}\n")

        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertNotIn("Traceback", res.stderr)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        body = create["body"]
        for oid, subject in (
            (c_land, "huge landing"),
            (c_place, "huge place"),
            (c_chg, "huge change"),
            (c_ver, "huge ver"),
            (c_tb, "huge tb"),
        ):
            self.assertIn(f"- {oid[:12]} (no landing line) - {subject}", body)

    def test_whatships_non_lf_line_separators_count_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1241))
        raw_ws = self.root / "raw_whatships"
        raw_ws.write_text(
            "#!/usr/bin/env python3\n"
            "import os, pathlib, sys\n"
            "sys.stdout.buffer.write(pathlib.Path(os.environ['GC_WS_BIN']).read_bytes())\n",
            encoding="utf-8",
        )
        raw_ws.chmod(0o755)
        ws_bin = self.root / "ws_raw.bin"
        base_row = f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0"

        for label, payload in (
            ("vt_extra", (base_row + "\x0bEXTRA_JUNK\n").encode("utf-8")),
            ("ff_extra", (base_row + "\x0cEXTRA_JUNK\n").encode("utf-8")),
            ("u2028_extra", (base_row + "\u2028EXTRA_JUNK\n").encode("utf-8")),
            ("cr_extra", (base_row + "\rEXTRA_JUNK\n").encode("utf-8")),
            ("double_cr", (base_row + "\r\r\n").encode("utf-8")),
        ):
            with self.subTest(case=label):
                ws_bin.write_bytes(payload)
                if self.host_db.exists():
                    self.host_db.unlink()
                if (self.state / "state.json").exists():
                    (self.state / "state.json").unlink()
                res = self.run_gc(ws=raw_ws, extra_env={"GC_WS_BIN": str(ws_bin)})
                self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
                self.assertIn("created id=req-1", res.stdout, f"case={label} stdout={res.stdout!r}")

        # Valid CRLF row is still accepted as unchanged
        ws_bin.write_bytes((base_row + "\r\n").encode("utf-8"))
        if self.host_db.exists():
            self.host_db.unlink()
        if (self.state / "state.json").exists():
            (self.state / "state.json").unlink()
        res_crlf = self.run_gc(ws=raw_ws, extra_env={"GC_WS_BIN": str(ws_bin)})
        self.assertEqual(res_crlf.returncode, DONE, res_crlf.stdout + res_crlf.stderr)
        self.assertIn("unchanged", res_crlf.stdout)

    def test_landmark_non_lf_separators_do_not_split_lines(self):
        c_vt_subj = self.commit_file("l1.txt", "1\n", "before\x0bafter\n\nLanding: 1251 1/1\n")
        c_vt_trailer = self.commit_file("l2.txt", "2\n", "msg\n\nprose\x0bLanding: 1252 1/1\n")
        c_u2028_subj = self.commit_file("l3.txt", "3\n", "left\u2028right\n\nLanding: 1253 1/1\n")
        c_crlf = self.make_commit_on_ref(
            "refs/heads/good",
            "l4.txt",
            "4\n",
            "crlf msg\r\n\r\nLanding: 1254 1/1\r\n",
            [c_u2028_subj],
        )

        self.assertTrue(c_vt_subj and c_crlf)
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        create = [c for c in self.host_calls() if c["cmd"] == "create"][0]
        body = create["body"]
        self.assertIn("- Landing 1251 - before?after", body)
        self.assertIn(f"- {c_vt_trailer[:12]} (no landing line) - msg", body)
        self.assertNotIn("- Landing 1252 ", body)
        self.assertIn("- Landing 1253 - left?right", body)
        self.assertIn("- Landing 1254 - crlf msg", body)

    def close_requests(self, next_id):
        self.host_db.write_text(json.dumps({"next_id": next_id, "requests": []}), encoding="utf-8")

    def fast_import(self, lines):
        feed = "".join(line + "\n" for line in lines).encode("utf-8")
        cmd = ["git", "-C", str(self.repo), "fast-import", "--quiet", "--force", "--done"]
        subprocess.run(cmd, env=clean_env(IDENTITY), input=feed + b"done\n", check=True, timeout=300)

    def committer(self):
        return f"committer Test <test@example.invalid> {int(time.time())} +0000"

    def take_many(self, count):
        """Moves the branch on by COUNT merge commits, each a clean take of the good that is there now."""
        good = git_run(self.repo, "rev-parse", "good").stdout.strip()
        tip = git_run(self.repo, "rev-parse", "delivery").stdout.strip()
        lines = []
        for index in range(1, count + 1):
            lines += ["commit refs/heads/delivery", f"mark :{index}", self.committer(), "data 0"]
            lines += [f"from {tip}", f"merge {good}", "deleteall", f"M 040000 {self.tree_of(good)} ", ""]
            tip = f":{index}"
        self.fast_import(lines)

    def tree_of(self, commit):
        if commit not in self.trees:
            self.trees[commit] = git_run(self.repo, "rev-parse", f"{commit}^{{tree}}").stdout.strip()
        return self.trees[commit]

    def test_a_cleared_stop_after_a_clean_take_asks_again(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1301))
        self.assertEqual(self.run_gc().returncode, DONE)
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "take req-1", [self.base_commit, g1])
        self.close_requests(2)
        g2 = self.commit_file("app.txt", "v2\n", landing_message("good 2", 1302))
        self.set_host_mode({"list_override": [{"id": "req-8", "head": g2}, {"id": "req-9", "head": g2}]})
        self.assertIn("stop reason=multiple_open_requests:2", self.run_gc().stdout)
        self.set_host_mode({})
        self.assertIn("stop reason=previous_stop", self.run_gc().stdout)

        (self.state / "state.json").unlink()
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-2", res.stdout)

    def test_a_merge_with_another_tree_stops_it_without_a_record(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1311))
        evil = self.make_commit_on_ref("refs/heads/delivery", "app.txt", "evil\n", "evil take", [self.base_commit, g1])
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "covered", [evil, g1])
        for attempt in range(2):
            res = self.run_gc()
            self.assertEqual(res.returncode, STOP, res.stdout + res.stderr)
            self.assertIn(f"never_good_commit:{evil[:12]}", res.stdout, attempt)
            (self.state / "state.json").unlink()
        self.assertEqual(self.host_calls(), [])

    def test_a_merge_that_holds_good_but_not_its_files_stops_it(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1321))
        self.assertEqual(self.run_gc().returncode, DONE)
        self.close_requests(2)
        g2 = self.commit_file("app.txt", "v2\n", landing_message("good 2", 1322))
        calls_before = len(self.host_calls())
        for parents in ([g1, g2], [self.base_commit, g1, g2]):
            with self.subTest(parents=len(parents)):
                bad = self.make_merge_commit_with_tree("refs/heads/delivery", g1, "ours", parents)
                res = self.run_gc()
                self.assertEqual(res.returncode, STOP, res.stdout + res.stderr)
                self.assertIn(f"good_dropped:{bad[:12]}", res.stdout)
                (self.state / "state.json").unlink()

        # It stays wrong when good goes on, and also when no request is on record
        self.commit_file("app.txt", "v3\n", landing_message("good 3", 1323))
        res = self.run_gc()
        self.assertEqual(res.returncode, STOP, res.stdout + res.stderr)
        self.assertIn("good_dropped:", res.stdout)
        self.assertEqual(len(self.host_calls()), calls_before)

    def test_a_merge_of_a_newer_good_with_the_same_files_is_a_clean_take(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1331))
        self.assertEqual(self.run_gc().returncode, DONE)
        git_run(self.repo, "commit", "--allow-empty", "-m", landing_message("same files", 1332))
        g2 = git_run(self.repo, "rev-parse", "HEAD").stdout.strip()
        self.make_merge_commit_with_tree("refs/heads/delivery", g2, "take", [self.base_commit, g2])
        self.close_requests(2)
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("unchanged", res.stdout)

    def test_the_257th_take_by_merge_is_like_the_first(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1341))
        self.take_many(256)
        g2 = self.commit_file("app.txt", "v2\n", landing_message("good 2", 1342))
        self.assertIn("created id=req-1", self.run_gc().stdout)
        tip = git_run(self.repo, "rev-parse", "delivery").stdout.strip()
        self.make_merge_commit_with_tree("refs/heads/delivery", g2, "take 257", [tip, g2])
        self.close_requests(2)
        self.commit_file("app.txt", "v3\n", landing_message("good 3", 1343))
        res = self.run_gc()
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-2", res.stdout)

    def test_takes_by_merge_at_the_limit_and_one_above(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1351))
        self.take_many(CARRIED_LIMIT)
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1352))
        res_at = self.run_gc()
        self.assertEqual(res_at.returncode, DONE, res_at.stdout + res_at.stderr)
        self.assertIn("created id=req-1", res_at.stdout)

        self.close_requests(2)
        tip = git_run(self.repo, "rev-parse", "delivery").stdout.strip()
        self.make_merge_commit_with_tree("refs/heads/delivery", g1, "one more", [tip, g1])
        (self.state / "state.json").unlink()
        res_over = self.run_gc()
        self.assertEqual(res_over.returncode, FAILED, res_over.stdout + res_over.stderr)
        self.assertIn(f"more than {CARRIED_LIMIT} commits in good..branch", res_over.stderr)

        # The way on of the README: the branch is put on the good commit with the same files
        git_run(self.repo, "update-ref", "refs/heads/delivery", g1)
        res_on = self.run_gc()
        self.assertEqual(res_on.returncode, DONE, res_on.stdout + res_on.stderr)
        self.assertIn("created id=req-2", res_on.stdout)

    def test_landings_at_the_limit_and_one_above(self):
        lines = []
        for index in range(1, LANDINGS_LIMIT + 1):
            lines += ["commit refs/heads/good", f"mark :{index}", self.committer(), "data 1", "x"]
            lines += [f"from {self.base_commit if index == 1 else f':{index - 1}'}", ""]
        self.fast_import(lines)
        res_at = self.run_gc()
        self.assertEqual(res_at.returncode, DONE, res_at.stdout + res_at.stderr)
        self.assertIn(f"landings={LANDINGS_LIMIT}", res_at.stdout)
        git_run(self.repo, "commit", "--allow-empty", "-m", "one more")
        res_over = self.run_gc()
        self.assertEqual(res_over.returncode, FAILED, res_over.stdout + res_over.stderr)
        self.assertIn(f"more than {LANDINGS_LIMIT} commits in branch..good", res_over.stderr)

    def slow_whatships(self):
        script = self.root / "slow_whatships"
        script.write_text(SLOW_WHATSHIPS, encoding="utf-8")
        script.chmod(0o755)
        place = self.root / "place"
        place.mkdir()
        return script, place

    def assert_ended(self, place):
        started = [line for line in self.ws_calls() if line.startswith("started ")]
        self.assertEqual(len(started), 1)
        for word in started[0].split()[1:]:
            status = pathlib.Path("/proc") / word / "stat"
            alive = status.is_file() and status.read_text(encoding="utf-8").rpartition(")")[2].split()[0] != "Z"
            self.assertFalse(alive, f"process {word} is left")
        self.assertEqual(list(place.iterdir()), [])

    def test_a_whatships_over_its_limit_counts_as_changed_and_cleans_up(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1361))
        script, place = self.slow_whatships()
        previous = signal.signal(signal.SIGINT, signal.SIG_IGN)
        try:
            res = self.run_gc(ws=script, extra_env={"TMPDIR": str(place)}, extra_args=("--whatships-seconds", "2"))
        finally:
            signal.signal(signal.SIGINT, previous)
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)
        self.assertIn("whatships: whatships timed out after 2 s", self.host_calls()[-1]["body"])
        self.assertIn("cleaned", self.ws_calls())
        self.assert_ended(place)

    def test_a_whatships_that_does_not_listen_is_ended_with_its_children(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1371))
        script, place = self.slow_whatships()
        extra_env = {"TMPDIR": str(place), "GC_WS_STUBBORN": "1"}
        res = self.run_gc(ws=script, extra_env=extra_env, extra_args=("--whatships-seconds", "2"))
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)
        self.assertNotIn("cleaned", self.ws_calls())
        self.assert_ended(place)

    def start_slow(self, script, place, extra_args=()):
        cmd = [sys.executable, "-I", "-B", str(SCRIPT), str(self.repo), "good", "delivery", "demo"]
        cmd += ["--host", str(self.host_script), "--whatships", str(script), "--state", str(self.state), *extra_args]
        env = clean_env({"GC_WS_LOG": str(self.ws_log), "TMPDIR": str(place)})
        proc = subprocess.Popen(cmd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        stop_at = time.monotonic() + 30
        while not self.ws_calls() and time.monotonic() < stop_at:
            time.sleep(0.05)
        self.assertTrue(self.ws_calls())
        return proc

    def test_an_ended_goodcarry_ends_whatships_too(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1381))
        script, place = self.slow_whatships()
        for number in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
            self.ws_log.unlink(missing_ok=True)
            proc = self.start_slow(script, place)
            proc.send_signal(number)
            self.assertEqual(proc.wait(timeout=30), SIGNAL_BASE + number)
            self.assertIn("cleaned", self.ws_calls())
            self.assert_ended(place)
            self.assertEqual(self.host_calls(), [])

    def test_a_second_signal_does_not_break_off_the_cleaning_up(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1383))
        script, place = self.slow_whatships()
        lingering = SLOW_WHATSHIPS.replace('log("cleaned")', 'log("cleaning"); subprocess.run(["sleep", "2"]); log("cleaned")')
        script.write_text(lingering, encoding="utf-8")
        proc = self.start_slow(script, place)
        proc.send_signal(signal.SIGHUP)
        stop_at = time.monotonic() + 30
        while "cleaning" not in self.ws_calls() and time.monotonic() < stop_at:
            time.sleep(0.05)
        for number in (signal.SIGHUP, signal.SIGTERM, signal.SIGINT):
            proc.send_signal(number)
        self.assertEqual(proc.wait(timeout=30), SIGNAL_BASE + signal.SIGHUP)
        self.assertIn("cleaned", self.ws_calls())
        self.assert_ended(place)

    def test_a_signal_after_the_limit_does_not_break_off_the_kill(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1385))
        script, place = self.slow_whatships()
        script.write_text(SLOW_WHATSHIPS.replace('if os.environ.get("GC_WS_STUBBORN"):', 'if True:'), encoding="utf-8")
        proc = self.start_slow(script, place, ("--whatships-seconds", "4"))
        time.sleep(5.5)
        proc.send_signal(signal.SIGHUP)
        code = proc.wait(timeout=30)
        group = int(self.ws_calls()[0].split()[1])
        try:
            self.assertEqual(code, SIGNAL_BASE + signal.SIGHUP)
            self.assert_ended(place)
        finally:
            try:
                os.killpg(group, signal.SIGKILL)
            except ProcessLookupError:
                pass

    def test_under_nohup_a_hangup_ends_nothing(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1384))
        script, place = self.slow_whatships()
        previous = signal.signal(signal.SIGHUP, signal.SIG_IGN)
        try:
            proc = self.start_slow(script, place)
        finally:
            signal.signal(signal.SIGHUP, previous)
        proc.send_signal(signal.SIGHUP)
        time.sleep(0.5)
        self.assertIsNone(proc.poll())
        self.assertNotIn("cleaned", self.ws_calls())
        proc.terminate()
        self.assertEqual(proc.wait(timeout=30), SIGNAL_BASE + signal.SIGTERM)
        self.assert_ended(place)

    def test_whatships_gets_the_work_folder(self):
        newest = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1391))
        work = self.root / "work"
        res = self.run_gc(extra_args=("--work", str(work)))
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertEqual(self.ws_calls(), [f"--root {self.repo} --work {work} {self.base_commit} {newest}"])

    def test_a_work_folder_in_use_asks_for_nothing(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1392))
        work = self.root / "work"
        work.mkdir()
        lock_fd = os.open(work / "goodcarry-work.lock", os.O_CREAT | os.O_RDWR, 0o600)
        try:
            fcntl.flock(lock_fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            res = self.run_gc(state=self.root / "other-state", extra_args=("--work", str(work)))
        finally:
            os.close(lock_fd)
        self.assertEqual(res.returncode, LOCKED, res.stdout + res.stderr)
        self.assertEqual(res.stdout, f"locked work={work}\n")
        self.assertEqual(self.ws_calls(), [])
        self.assertEqual(self.host_calls(), [])
        res2 = self.run_gc(state=self.root / "other-state", extra_args=("--work", str(work)))
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("created id=req-1", res2.stdout)

    def test_a_killed_goodcarry_leaves_the_work_folder_locked_while_whatships_runs(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1393))
        script, place = self.slow_whatships()
        words = ("--work", str(self.root / "work"))
        proc = self.start_slow(script, place, words)
        proc.kill()
        proc.wait(timeout=30)
        whatships = int(self.ws_calls()[0].split()[1])
        try:
            res = self.run_gc(state=self.root / "other-state", extra_args=words)
        finally:
            os.killpg(whatships, signal.SIGKILL)
        self.assertEqual(res.returncode, LOCKED, res.stdout + res.stderr)
        self.assertEqual(self.host_calls(), [])

    def test_one_folder_for_state_and_work_does_not_lock_itself(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1394))
        res = self.run_gc(extra_args=("--work", str(self.state)))
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)

    def test_a_work_folder_that_cannot_be_made_counts_as_changed(self):
        self.commit_file("app.txt", "v1\n", landing_message("good 1", 1395))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n")
        res = self.run_gc(extra_args=("--work", str(self.ws_script / "work")))
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("created id=req-1", res.stdout)
        self.assertEqual(self.ws_calls(), [])

    def test_without_an_argument_the_neighbour_whatships_is_asked(self):
        newest = self.commit_file("notes.txt", "doc\n", landing_message("docs only", 1396))
        self.set_whatships(f"ship 1 demo same - {DIGEST_A} {DIGEST_A} 0\n")
        script = self.root / "tools" / "goodcarry" / "goodcarry"
        neighbour = self.root / "tools" / "whatships" / "whatships.py"
        script.parent.mkdir(parents=True)
        neighbour.parent.mkdir()
        shutil.copy(SCRIPT, script)
        neighbour.write_text(STANDIN_WHATSHIPS, encoding="utf-8")
        res = self.run_gc(ws=False, script=script)
        self.assertEqual(res.returncode, DONE, res.stdout + res.stderr)
        self.assertIn("unchanged", res.stdout)
        self.assertEqual(self.host_calls(), [])
        self.assertEqual(self.ws_calls(), [f"--root {self.repo} {self.base_commit} {newest}"])

    def test_the_limit_of_whatships_is_checked(self):
        for text, code in (("0", USAGE), ("86401", USAGE), ("9" * 5000, USAGE), ("x", USAGE), ("1", DONE), ("86400", DONE)):
            with self.subTest(text=text[:8]):
                self.assertEqual(self.run_gc(extra_args=("--whatships-seconds", text)).returncode, code)

    def test_a_branch_that_moves_while_whatships_works_asks_for_nothing(self):
        g1 = self.commit_file("app.txt", "v1\n", landing_message("good 1", 1401))
        self.assertIn("created id=req-1", self.run_gc().stdout)
        merge = self.make_merge_commit_with_tree("refs/heads/taken", g1, "take req-1", [self.base_commit, g1])
        self.commit_file("app.txt", "v2\n", landing_message("good 2", 1402))
        self.close_requests(2)
        mover = self.root / "mover"
        mover.write_text(f"#!/bin/sh\nexec git -C '{self.repo}' update-ref refs/heads/delivery {merge}\n", encoding="utf-8")
        mover.chmod(0o755)
        res = self.run_gc(ws=mover)
        self.assertEqual(res.returncode, FAILED, res.stdout + res.stderr)
        self.assertIn("moved", res.stderr)
        self.assertEqual(len([call for call in self.host_calls() if call["cmd"] == "create"]), 1)

        # The take is judged against the request it belongs to, and the next one is asked for
        res2 = self.run_gc()
        self.assertEqual(res2.returncode, DONE, res2.stdout + res2.stderr)
        self.assertIn("created id=req-2", res2.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
