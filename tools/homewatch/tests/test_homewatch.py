"""Tests for tools/homewatch/homewatch against the real git. No network, no leftover folders."""

import datetime
import fcntl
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
import unittest.mock

HERE = pathlib.Path(__file__).resolve().parent
SCRIPT = HERE.parent / "homewatch"

R24_PRE_RECEIVE_HOOK = (
    "#!/bin/sh\n"
    "refused=0\n"
    "while IFS=' ' read -r old_oid new_oid ref_name || [ -n \"$old_oid\" ]; do\n"
    "  case \"$ref_name\" in\n"
    "    refs/for/?*) ;;\n"
    "    *) printf 'direct push refused: %s\\n' \"$ref_name\" >&2; refused=1 ;;\n"
    "  esac\n"
    "done\n"
    "exit \"$refused\"\n"
)


def setUpModule():
    """Puts a git in front of the real one that does its upkeep before it ends: a detached one writes into a folder that a test takes away."""
    real_git = shutil.which("git")
    folder = tempfile.TemporaryDirectory()
    unittest.addModuleCleanup(folder.cleanup)
    settings = pathlib.Path(folder.name) / "settings"
    settings.write_text("[maintenance]\n\tautoDetach = false\n[gc]\n\tautoDetach = false\n", encoding="utf-8")
    front = pathlib.Path(folder.name) / "git"
    front.write_text(
        f"#!/bin/sh\nGIT_CONFIG_GLOBAL={shlex.quote(str(settings))} exec {shlex.quote(real_git)} \"$@\"\n",
        encoding="utf-8",
    )
    front.chmod(0o755)
    path_before = os.environ["PATH"]
    unittest.addModuleCleanup(os.environ.__setitem__, "PATH", path_before)
    os.environ["PATH"] = folder.name + os.pathsep + path_before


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


def run_cmd(words, cwd=None, env=None, timeout=60):
    return subprocess.run(
        words,
        cwd=cwd,
        env=clean_env(env),
        stdin=subprocess.DEVNULL,
        capture_output=True,
        text=True,
        timeout=timeout,
    )


def run_homewatch(*args, now=None, boot_id=None, env=None):
    merged = {}
    if env:
        merged.update(env)
    if now is not None:
        merged["HOMEWATCH_NOW"] = str(now)
    if boot_id is not None:
        merged["HOMEWATCH_BOOT_ID"] = str(boot_id)
    return run_cmd([sys.executable, "-I", "-B", str(SCRIPT), *args], env=merged)


def git_run(repo, *args, env=None, check=True):
    words = ["git", "--git-dir=" + str(repo), *args] if repo is not None else ["git", *args]
    res = run_cmd(words, env=env)
    if check and res.returncode != 0:
        raise AssertionError(f"git failed ({res.returncode}): {words}\n{res.stderr}")
    return res


def parse_days_output(stdout):
    days = {}
    streak = None
    for line in stdout.strip().splitlines():
        parts = line.split("\t")
        if parts[0] == "day":
            fields = {"day": parts[1]}
            for item in parts[2:]:
                key, value = item.split("=", 1)
                fields[key] = value
            days[parts[1]] = fields
        elif parts[0] == "streak":
            streak = {"count": int(parts[1])}
            for item in parts[2:]:
                key, value = item.split("=", 1)
                streak[key] = int(value)
    return days, streak


def utc_epoch(year, month, day, hour=0, minute=0, second=0):
    dt = datetime.datetime(year, month, day, hour, minute, second, tzinfo=datetime.timezone.utc)
    return int(dt.timestamp())


class HomewatchTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = pathlib.Path(temp.name)
        self.state = self.root / "state"
        self.upstream = self.root / "upstream.git"
        self.work = self.root / "work"
        self.home_a = self.root / "home-a.git"
        self.home_b = self.root / "home-b.git"

        git_run(None, "init", "--bare", "--initial-branch=main", str(self.upstream))
        git_run(None, "init", "--bare", "--initial-branch=main", str(self.home_a))
        git_run(None, "init", "--bare", "--initial-branch=main", str(self.home_b))
        git_run(None, "init", "--initial-branch=main", str(self.work))
        self.commit_seq = 0

    def push_new_commit(self, name="note.txt", content=None, branch="main", force=False):
        self.commit_seq += 1
        text = content if content is not None else f"commit {self.commit_seq}\n"
        (self.work / name).write_text(text, encoding="utf-8")
        git_run(None, "-C", str(self.work), "add", name)
        git_run(
            None,
            "-C",
            str(self.work),
            "-c",
            "user.name=tester",
            "-c",
            "user.email=tester@example.invalid",
            "commit",
            "-m",
            f"change {self.commit_seq}",
        )
        push_args = ["-C", str(self.work), "push"]
        if force:
            push_args.append("--force")
        push_args.extend([str(self.upstream), f"HEAD:refs/heads/{branch}"])
        git_run(None, *push_args)
        return git_run(None, "-C", str(self.work), "rev-parse", "HEAD").stdout.strip()

    def make_guarded_home(self, path):
        git_run(
            None,
            "init",
            "--bare",
            "--object-format=sha1",
            "--ref-format=reftable",
            "--initial-branch=main",
            str(path),
        )
        for key, value in (
            ("transfer.fsckobjects", "true"),
            ("receive.fsckobjects", "true"),
            ("receive.denynonfastforwards", "true"),
            ("receive.denydeletes", "true"),
        ):
            git_run(path, "config", "--local", key, value)
        hook = path / "hooks" / "pre-receive"
        hook.parent.mkdir(exist_ok=True)
        hook.write_text(R24_PRE_RECEIVE_HOOK, encoding="utf-8")
        hook.chmod(0o755)

    def rev(self, repo, ref="refs/heads/main"):
        res = git_run(repo, "rev-parse", "--verify", ref, check=False)
        return res.stdout.strip() if res.returncode == 0 else None

    def test_no_git_works_on_after_its_end(self):
        trace = self.root / "trace.txt"
        git_in_front = run_cmd(["which", "git"]).stdout.strip()
        env = self.fake_program(
            "git", f"GIT_TRACE={shlex.quote(str(trace))} exec {shlex.quote(git_in_front)} \"$@\"\n"
        )
        with unittest.mock.patch.dict(os.environ, env):
            self.push_new_commit()
            res = run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
                now=utc_epoch(2026, 1, 1, 10, 0), boot_id="boot-1",
            )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        upkeep = [line for line in trace.read_text(encoding="utf-8").splitlines() if " maintenance run " in line]
        self.assertGreaterEqual(len(upkeep), 4)
        for line in upkeep:
            self.assertIn(" --no-detach", line)

    def test_each_commit_arrives(self):
        repo_home = self.root / "guarded-home.git"
        self.make_guarded_home(repo_home)
        base_time = utc_epoch(2026, 1, 1, 10, 0)

        c1 = self.push_new_commit()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(repo_home),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_a), c1)
        self.assertEqual(self.rev(repo_home), c1)

        c2 = self.push_new_commit()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(repo_home),
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_a), c2)
        self.assertEqual(self.rev(repo_home), c2)

        c3 = self.push_new_commit()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(repo_home),
            now=base_time + 120, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_a), c3)
        self.assertEqual(self.rev(repo_home), c3)

        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["max_lag"], "0")
        self.assertEqual(days["2026-01-01"]["gaps"], "0")
        self.assertEqual(days["2026-01-01"]["never_got"], "0")
        self.assertEqual(days["2026-01-01"]["status"], "ok")
        self.assertEqual(streak["count"], 1)

    def test_from_is_fetched_once_per_run(self):
        c1 = self.push_new_commit()
        wrapper_bin = self.root / "wrap-bin"
        wrapper_bin.mkdir()
        fetch_log = self.root / "fetch.log"
        real_git = run_cmd(["which", "git"]).stdout.strip()
        wrapper = wrapper_bin / "git"
        wrapper.write_text(
            "#!/bin/sh\n"
            f'printf "%s\\n" "$*" >> "{fetch_log}"\n'
            f'exec "{real_git}" "$@"\n',
            encoding="utf-8",
        )
        wrapper.chmod(0o755)
        env = {"PATH": str(wrapper_bin) + os.pathsep + os.environ.get("PATH", "")}

        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=utc_epoch(2026, 1, 1, 10, 0), boot_id="boot-1", env=env,
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_a), c1)
        self.assertEqual(self.rev(self.home_b), c1)

        upstream_fetches = [
            line for line in fetch_log.read_text(encoding="utf-8").splitlines()
            if " fetch " in line and str(self.upstream) in line
        ]
        self.assertEqual(len(upstream_fetches), 1, f"expected 1 fetch from upstream, got {upstream_fetches}")

    def test_a_home_that_is_away_gets_everything_afterwards(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        away_path = self.root / "home-b-away.git"

        c1 = self.push_new_commit()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)

        os.rename(self.home_b, away_path)
        c2 = self.push_new_commit()
        res2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res2.returncode, 1)
        self.assertEqual(self.rev(self.home_a), c2)
        self.assertEqual(self.rev(away_path), c1)

        c3 = self.push_new_commit()
        res3 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 120, boot_id="boot-1",
        )
        self.assertEqual(res3.returncode, 1)
        self.assertEqual(self.rev(self.home_a), c3)
        self.assertEqual(self.rev(away_path), c1)

        os.rename(away_path, self.home_b)
        res4 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 180, boot_id="boot-1",
        )
        self.assertEqual(res4.returncode, 0, res4.stdout + res4.stderr)
        self.assertEqual(self.rev(self.home_b), c3)
        self.assertEqual(git_run(self.home_b, "merge-base", "--is-ancestor", c2, c3, check=False).returncode, 0)

        log_lines = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()
        self.assertIn(",away,-,", log_lines[1])
        self.assertIn(",away,-,", log_lines[2])

        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["max_lag"], "120")
        self.assertEqual(days["2026-01-01"]["never_got"], "0")
        self.assertEqual(days["2026-01-01"]["status"], "ok")
        self.assertEqual(streak["count"], 1)

        report_strict = run_homewatch("days", "--state", str(self.state), "--limit", "119")
        self.assertEqual(report_strict.returncode, 0)
        days_strict, streak_strict = parse_days_output(report_strict.stdout)
        self.assertEqual(days_strict["2026-01-01"]["status"], "fail")
        self.assertEqual(streak_strict["count"], 0)

    def test_a_branch_that_went_back_is_not_followed(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        c2 = self.push_new_commit()

        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_a), c2)
        self.assertEqual(self.rev(self.home_b), c2)

        git_run(None, "-C", str(self.work), "reset", "--hard", c1)
        git_run(None, "-C", str(self.work), "push", "--force", str(self.upstream), f"{c1}:refs/heads/main")
        res_anc = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 30, boot_id="boot-1",
        )
        self.assertEqual(res_anc.returncode, 1)
        self.assertIn("went back", res_anc.stderr.lower())
        self.assertEqual(self.rev(self.state / "mirror.git"), c2)
        self.assertEqual(self.rev(self.home_a), c2)
        self.assertEqual(self.rev(self.home_b), c2)

        rewound = self.push_new_commit(content="rewound line\n", force=True)
        self.assertNotEqual(rewound, c2)

        res2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res2.returncode, 1)
        self.assertIn("went back", res2.stderr.lower())
        self.assertEqual(self.rev(self.state / "mirror.git"), c2)
        self.assertEqual(self.rev(self.home_a), c2)
        self.assertEqual(self.rev(self.home_b), c2)

        log_lines = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()
        self.assertIn("\trewound\t", log_lines[1])
        self.assertIn(",held,", log_lines[1])
        self.assertIn("\trewound\t", log_lines[2])
        self.assertIn(",held,", log_lines[2])

        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["rewound"], "2")
        self.assertEqual(days["2026-01-01"]["status"], "fail")
        self.assertEqual(streak["count"], 0)

        git_run(None, "-C", str(self.work), "reset", "--hard", c2)
        git_run(None, "-C", str(self.work), "push", "--force", str(self.upstream), f"{c2}:refs/heads/main")
        c3 = self.push_new_commit(content="normal forward\n")

        div_work = self.root / "div-work"
        git_run(None, "clone", str(self.home_b), str(div_work))
        git_run(None, "-C", str(div_work), "reset", "--hard", c1)
        (div_work / "alt.txt").write_text("diverged\n", encoding="utf-8")
        git_run(None, "-C", str(div_work), "add", "alt.txt")
        git_run(
            None, "-C", str(div_work),
            "-c", "user.name=tester", "-c", "user.email=tester@example.invalid",
            "commit", "-m", "diverge",
        )
        div_oid = git_run(None, "-C", str(div_work), "rev-parse", "HEAD").stdout.strip()
        git_run(None, "-C", str(div_work), "push", "--force", str(self.home_b), f"{div_oid}:refs/heads/main")

        res3 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 120, boot_id="boot-1",
        )
        self.assertEqual(res3.returncode, 1)
        self.assertEqual(self.rev(self.home_a), c3)
        self.assertEqual(self.rev(self.home_b), div_oid)
        last_line = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()[-1]
        self.assertIn(f",diverged,{div_oid},", last_line)

    def test_a_missing_minute_is_a_gap_and_not_a_quiet_one(self):
        c1 = "a" * 40
        log_path = self.root / "gap.log"
        lines = [
            f"hw1\t{utc_epoch(2026, 1, 1, 23, 58)}\tb1\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 1, 23, 59)}\tb1\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 3, 0, 0)}\tb1\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 3, 0, 2)}\tb1\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
        ]
        log_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

        report = run_homewatch("days", "--log", str(log_path), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, streak = parse_days_output(report.stdout)

        self.assertIn("2026-01-02", days)
        self.assertEqual(days["2026-01-01"]["gaps"], "0")
        self.assertEqual(days["2026-01-01"]["status"], "ok")
        self.assertEqual(days["2026-01-02"]["gaps"], "1440")
        self.assertEqual(days["2026-01-02"]["max_lag"], "-")
        self.assertEqual(days["2026-01-02"]["status"], "fail")
        self.assertEqual(days["2026-01-03"]["gaps"], "1")
        self.assertEqual(days["2026-01-03"]["status"], "fail")
        self.assertEqual(streak["count"], 0)
        self.assertEqual(streak["days"], 3)

        midnight_log = self.root / "midnight.log"
        midnight_lines = [
            f"hw1\t{utc_epoch(2026, 1, 1, 23, 57)}\tb1\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 2, 0, 2)}\tb1\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
        ]
        midnight_log.write_text("\n".join(midnight_lines) + "\n", encoding="utf-8")
        rep2 = run_homewatch("days", "--log", str(midnight_log), "--limit", "120")
        self.assertEqual(rep2.returncode, 0)
        days2, _ = parse_days_output(rep2.stdout)
        self.assertEqual(days2["2026-01-01"]["gaps"], "2")
        self.assertEqual(days2["2026-01-02"]["gaps"], "2")

    def test_restart_is_a_gap(self):
        c1 = "b" * 40
        log_path = self.root / "restart.log"
        lines = [
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 0)}\tboot-a\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 1)}\tboot-b\tok\t{c1}\t{c1}\t1\th1-home,ok,{c1},0",
        ]
        log_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

        report = run_homewatch("days", "--log", str(log_path), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["restarts"], "1")
        self.assertEqual(days["2026-01-01"]["gaps"], "1")
        self.assertEqual(days["2026-01-01"]["status"], "fail")
        self.assertEqual(streak["count"], 0)

    def test_never_got_commit_and_lag_limit(self):
        c1 = "1" * 40
        c2 = "2" * 40
        log_path = self.root / "lag.log"
        lines = [
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 0)}\tb1\tok\t{c1}\t{c1}\t2\th1-a,ok,{c1},0\th2-b,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 1)}\tb1\tpartial\t{c2}\t{c2}\t2\th1-a,ok,{c2},0\th2-b,away,-,0",
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 2)}\tb1\tpartial\t{c2}\t{c2}\t2\th1-a,ok,{c2},0\th2-b,away,-,60",
            f"hw1\t{utc_epoch(2026, 1, 2, 0, 0)}\tb1\tok\t{c2}\t{c2}\t2\th1-a,ok,{c2},0\th2-b,ok,{c2},0",
        ]
        log_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

        report_miss = run_homewatch("days", "--log", str(log_path), "--limit", "120")
        days_m, streak_m = parse_days_output(report_miss.stdout)
        self.assertEqual(days_m["2026-01-01"]["never_got"], "0")
        self.assertEqual(days_m["2026-01-02"]["status"], "fail")
        self.assertEqual(streak_m["count"], 0)

        never_log = self.root / "never.log"
        never_lines = [
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 0)}\tb1\tok\t{c1}\t{c1}\t2\th1-a,ok,{c1},0\th2-b,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 1)}\tb1\tpartial\t{c2}\t{c2}\t2\th1-a,ok,{c2},0\th2-b,away,-,0",
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 2)}\tb1\tpartial\t{c2}\t{c2}\t2\th1-a,ok,{c2},0\th2-b,away,-,60",
        ]
        never_log.write_text("\n".join(never_lines) + "\n", encoding="utf-8")
        rep_n = run_homewatch("days", "--log", str(never_log), "--limit", "120")
        days_n, streak_n = parse_days_output(rep_n.stdout)
        self.assertEqual(days_n["2026-01-01"]["never_got"], "1")
        self.assertEqual(days_n["2026-01-01"]["max_lag"], "60")
        self.assertEqual(days_n["2026-01-01"]["status"], "fail")
        self.assertEqual(streak_n["count"], 0)

    def test_cut_line_is_named_and_days_goes_on(self):
        c1 = "c" * 40
        log_path = self.root / "cut.log"
        content = (
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 0)}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n"
            "hw1\t1700000000\tb1\tok\tbrok\n"
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 1)}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n"
            "hw1\t170000"
        )
        log_path.write_bytes(content.encode("utf-8"))

        report = run_homewatch("days", "--log", str(log_path), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        self.assertIn("cut line 2", report.stderr)
        self.assertIn("cut line 4", report.stderr)
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["gaps"], "0")
        self.assertEqual(days["2026-01-01"]["status"], "ok")
        self.assertEqual(streak["cut"], 2)

    def test_two_at_once(self):
        c1 = self.push_new_commit()
        self.state.mkdir(parents=True, exist_ok=True)
        lock_path = self.state / "homewatch.lock"
        with open(lock_path, "a+") as lock_file:
            fcntl.flock(lock_file.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            start = time.monotonic()
            res = run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
                now=utc_epoch(2026, 1, 1, 10, 0), boot_id="boot-1",
            )
            elapsed = time.monotonic() - start
            self.assertEqual(res.returncode, 3, res.stdout + res.stderr)
            self.assertIn("already running", res.stderr.lower())
            self.assertLess(elapsed, 2.0)
            self.assertIsNone(self.rev(self.home_a))
            self.assertFalse((self.state / "homewatch.log").exists())

        slow_bin = self.root / "slow-bin"
        slow_bin.mkdir()
        started = self.root / "git-started"
        real_git = run_cmd(["which", "git"]).stdout.strip()
        slow_git = slow_bin / "git"
        slow_git.write_text(
            "#!/bin/sh\n"
            f'if echo "$*" | grep -q " fetch "; then touch "{started}"; sleep 2; fi\n'
            f'exec "{real_git}" "$@"\n',
            encoding="utf-8",
        )
        slow_git.chmod(0o755)
        slow_env = {"PATH": str(slow_bin) + os.pathsep + os.environ.get("PATH", "")}

        holder = {}

        def first_run():
            holder["res"] = run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
                now=utc_epoch(2026, 1, 1, 10, 1), boot_id="boot-1", env=slow_env,
            )

        thread = threading.Thread(target=first_run)
        thread.start()
        deadline = time.monotonic() + 5.0
        while not started.exists() and time.monotonic() < deadline:
            time.sleep(0.05)
        self.assertTrue(started.exists(), "first run did not reach git fetch")

        second_start = time.monotonic()
        second = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
            now=utc_epoch(2026, 1, 1, 10, 1), boot_id="boot-1",
        )
        second_elapsed = time.monotonic() - second_start
        self.assertEqual(second.returncode, 3, second.stdout + second.stderr)
        self.assertLess(second_elapsed, 1.5)
        thread.join(timeout=10)
        self.assertEqual(holder["res"].returncode, 0, holder["res"].stdout + holder["res"].stderr)
        self.assertEqual(self.rev(self.home_a), c1)
        log_lines = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()
        self.assertEqual(len(log_lines), 1)

    def test_remote_url_push_without_force(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        c2 = self.push_new_commit()
        home_url = "file://" + str(self.home_a)

        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), home_url,
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_a), c2)

        div_work = self.root / "url-div"
        git_run(None, "clone", str(self.home_a), str(div_work))
        git_run(None, "-C", str(div_work), "reset", "--hard", c1)
        (div_work / "other.txt").write_text("other\n", encoding="utf-8")
        git_run(None, "-C", str(div_work), "add", "other.txt")
        git_run(
            None, "-C", str(div_work),
            "-c", "user.name=tester", "-c", "user.email=tester@example.invalid",
            "commit", "-m", "other",
        )
        div_oid = git_run(None, "-C", str(div_work), "rev-parse", "HEAD").stdout.strip()
        git_run(None, "-C", str(div_work), "push", "--force", str(self.home_a), f"{div_oid}:refs/heads/main")

        c3 = self.push_new_commit()
        res2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), home_url,
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res2.returncode, 1)
        self.assertEqual(self.rev(self.home_a), div_oid)
        self.assertEqual(self.rev(self.state / "mirror.git"), c3)
        line = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()[-1]
        self.assertIn(f",diverged,{div_oid},", line)

    def test_from_unreachable(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        away_up = self.root / "upstream-away.git"
        c1 = self.push_new_commit()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)

        os.rename(self.upstream, away_up)
        res2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res2.returncode, 1)
        self.assertEqual(self.rev(self.home_b), c1)
        line = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()[-1]
        self.assertIn("\tfrom_error\t-\t", line)

        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["from_errors"], "1")
        self.assertEqual(days["2026-01-01"]["status"], "fail")
        self.assertEqual(streak["count"], 0)

    def test_clock_going_back_is_flagged(self):
        c1 = "d" * 40
        log_path = self.root / "clock.log"
        lines = [
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 5)}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0",
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 4)}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0",
        ]
        log_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        report = run_homewatch("days", "--log", str(log_path), "--limit", "120")
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["clock_back"], "1")
        self.assertEqual(days["2026-01-01"]["status"], "fail")
        self.assertEqual(streak["count"], 0)

    def test_since_and_until_missing_minutes(self):
        c1 = "e" * 40
        log_path = self.root / "window.log"
        log_path.write_text(
            f"hw1\t{utc_epoch(2026, 1, 1, 0, 2)}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n",
            encoding="utf-8",
        )
        since = utc_epoch(2026, 1, 1, 0, 0)
        until = utc_epoch(2026, 1, 1, 0, 5)
        report = run_homewatch("days", "--log", str(log_path), "--since", str(since), "--until", str(until))
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, _ = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["gaps"], "4")
        self.assertEqual(days["2026-01-01"]["status"], "fail")

    def test_home_ahead_clears_pending(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        c2 = self.push_new_commit()
        git_run(None, "-C", str(self.work), "push", str(self.home_a), f"{c2}:refs/heads/main")
        git_run(None, "-C", str(self.work), "push", "--force", str(self.upstream), f"{c1}:refs/heads/main")

        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 0, res.stdout + res.stderr)
        line = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()[-1]
        self.assertIn(f",ahead,{c2},0", line)

    def test_missing_git_is_refused(self):
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
            now=utc_epoch(2026, 1, 1, 10, 0), env={"PATH": ""},
        )
        self.assertEqual(res.returncode, 1)
        self.assertIn("git", res.stderr.lower())

    def test_limits_and_bad_inputs(self):
        self.assertEqual(run_homewatch().returncode, 2)
        self.assertEqual(run_homewatch("follow", "--state", str(self.state), str(self.upstream)).returncode, 2)
        self.assertEqual(
            run_homewatch(
                "days", "--log", str(self.root / "x.log"), "--since", "200", "--until", "100",
            ).returncode,
            2,
        )
        self.assertEqual(
            run_homewatch(
                "days", "--log", str(self.root / "x.log"), "--until", "0",
            ).returncode,
            2,
        )
        self.assertEqual(run_homewatch("days", "--log", str(self.root / "absent.log")).returncode, 1)
        empty = self.root / "empty.log"
        empty.write_text("", encoding="utf-8")
        self.assertEqual(run_homewatch("days", "--log", str(empty)).returncode, 1)

        c1 = self.push_new_commit()
        env_state = {"HOMEWATCH_STATE": str(self.root / "env-state")}
        res_env = run_homewatch(
            "follow", "--to-branch", "mirror-main", str(self.upstream), str(self.home_a),
            now=utc_epoch(2026, 1, 1, 9, 0), boot_id="boot-1", env=env_state,
        )
        self.assertEqual(res_env.returncode, 0, res_env.stdout + res_env.stderr)
        self.assertEqual(self.rev(self.home_a, "refs/heads/mirror-main"), c1)
        self.assertIsNone(self.rev(self.home_a, "refs/heads/main"))
        self.assertEqual(
            run_homewatch(
                "follow", "--state", str(self.state), "--branch", "bad..name", str(self.upstream), str(self.home_a),
                now=100,
            ).returncode,
            1,
        )
        self.assertEqual(
            run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
                now="notanumber",
            ).returncode,
            1,
        )
        self.assertEqual(
            run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_a),
                now=100,
            ).returncode,
            1,
        )
        self.assertEqual(
            run_homewatch(
                "follow", "--state", str(self.state), "--upload-pack=evil", str(self.upstream), str(self.home_a),
                now=100,
            ).returncode,
            2,
        )

        homes_32 = []
        for idx in range(32):
            repo = self.root / f"h-{idx:02d}-very-long-repository-name-here.git"
            git_run(None, "init", "--bare", "--initial-branch=main", str(repo))
            homes_32.append(str(repo))

        res_32 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), *homes_32,
            now=utc_epoch(2026, 1, 1, 10, 0), boot_id="boot-1",
        )
        self.assertEqual(res_32.returncode, 0, res_32.stdout + res_32.stderr)
        self.assertEqual(self.rev(pathlib.Path(homes_32[31])), c1)
        last_line = (self.state / "homewatch.log").read_bytes().splitlines()[-1]
        self.assertLessEqual(len(last_line) + 1, 4096)

        home_33 = self.root / "h-33.git"
        git_run(None, "init", "--bare", "--initial-branch=main", str(home_33))
        res_33 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), *homes_32, str(home_33),
            now=utc_epoch(2026, 1, 1, 10, 1), boot_id="boot-1",
        )
        self.assertEqual(res_33.returncode, 1)
        self.assertIn("32", res_33.stderr)

    def test_catchup_during_from_error_clears_pending_and_lag(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        away_up = self.root / "upstream-away.git"
        away_b = self.root / "home-b-away.git"

        c1 = self.push_new_commit()
        res1 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res1.returncode, 0, res1.stdout + res1.stderr)

        os.rename(self.home_b, away_b)
        c2 = self.push_new_commit()
        res2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res2.returncode, 1)
        self.assertEqual(self.rev(self.home_a), c2)
        self.assertEqual(self.rev(away_b), c1)

        os.rename(away_b, self.home_b)
        os.rename(self.upstream, away_up)
        res3 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 120, boot_id="boot-1",
        )
        self.assertEqual(res3.returncode, 1)
        self.assertEqual(self.rev(self.home_b), c2)

        report_mid = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(report_mid.returncode, 0, report_mid.stdout + report_mid.stderr)
        days_mid, _ = parse_days_output(report_mid.stdout)
        self.assertEqual(days_mid["2026-01-01"]["never_got"], "0")
        self.assertEqual(days_mid["2026-01-01"]["max_lag"], "60")

        os.rename(away_up, self.upstream)
        self.push_new_commit()
        res4 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time + 180, boot_id="boot-1",
        )
        self.assertEqual(res4.returncode, 0, res4.stdout + res4.stderr)

        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, _ = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["never_got"], "0")
        self.assertEqual(days["2026-01-01"]["max_lag"], "60")

    def test_reordered_homes_keep_stable_pending_identity(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        away_b = self.root / "home-b-away.git"

        os.rename(self.home_b, away_b)
        c1 = self.push_new_commit()
        res1 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res1.returncode, 1)
        self.assertEqual(self.rev(self.home_a), c1)

        os.rename(away_b, self.home_b)
        res2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_b), str(self.home_a),
            now=base_time + 60, boot_id="boot-1",
        )
        self.assertEqual(res2.returncode, 0, res2.stdout + res2.stderr)
        self.assertEqual(self.rev(self.home_b), c1)

        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, _ = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["never_got"], "0")
        self.assertEqual(days["2026-01-01"]["max_lag"], "60")
        self.assertEqual(days["2026-01-01"]["status"], "ok")

        same_a = self.root / "dir-one" / "repo.git"
        same_b = self.root / "dir-two" / "repo.git"
        git_run(None, "init", "--bare", "--initial-branch=main", str(same_a))
        git_run(None, "init", "--bare", "--initial-branch=main", str(same_b))
        c2 = self.push_new_commit()
        state2 = self.root / "state-same"
        res_same = run_homewatch(
            "follow", "--state", str(state2), str(self.upstream), str(same_a), str(same_b),
            now=base_time + 120, boot_id="boot-1",
        )
        self.assertEqual(res_same.returncode, 0, res_same.stdout + res_same.stderr)
        self.assertEqual(self.rev(same_a), c2)
        self.assertEqual(self.rev(same_b), c2)
        fields = (state2 / "homewatch.log").read_text(encoding="utf-8").splitlines()[-1].split("\t")
        label_a = fields[7].split(",")[0]
        label_b = fields[8].split(",")[0]
        self.assertNotEqual(label_a, label_b)

    def test_until_non_multiple_of_sixty(self):
        c1 = "f" * 40
        t0 = utc_epoch(2026, 1, 1, 10, 0)
        log_path = self.root / "partial_min.log"
        log_path.write_text(
            f"hw1\t{t0 + 1}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n",
            encoding="utf-8",
        )

        rep1 = run_homewatch(
            "days", "--log", str(log_path), "--since", str(t0), "--until", str(t0 + 61),
        )
        self.assertEqual(rep1.returncode, 0, rep1.stdout + rep1.stderr)
        days1, _ = parse_days_output(rep1.stdout)
        self.assertEqual(days1["2026-01-01"]["gaps"], "0")
        self.assertEqual(days1["2026-01-01"]["status"], "ok")

        rep2 = run_homewatch(
            "days", "--log", str(log_path), "--since", str(t0 + 120), "--until", str(t0 + 121),
        )
        self.assertEqual(rep2.returncode, 1)
        self.assertIn("no valid log lines", rep2.stderr)

        rep3 = run_homewatch(
            "days", "--log", str(log_path), "--since", str(t0), "--until", str(t0 + 86401),
        )
        self.assertEqual(rep3.returncode, 0, rep3.stdout + rep3.stderr)
        days3, _ = parse_days_output(rep3.stdout)
        self.assertEqual(days3["2026-01-01"]["gaps"], "839")
        self.assertEqual(days3["2026-01-02"]["gaps"], "600")

    def test_boot_id_trailing_newline_is_refused(self):
        self.push_new_commit()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
            now=utc_epoch(2026, 1, 1, 10, 0), boot_id="boot-1\n",
        )
        self.assertEqual(res.returncode, 1)
        self.assertIn("HOMEWATCH_BOOT_ID", res.stderr)
        self.assertFalse((self.state / "homewatch.log").exists())

    def test_remote_hook_rejection_is_error_not_away(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        guarded = self.root / "remote-guarded.git"
        self.make_guarded_home(guarded)
        missing = self.root / "remote-missing.git"
        self.push_new_commit()

        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream),
            "file://" + str(guarded), "file://" + str(missing),
            now=base_time, boot_id="boot-1",
        )
        self.assertEqual(res.returncode, 1)
        line = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()[-1]
        entries = line.split("\t")[7:]
        self.assertIn(",error,-,", entries[0])
        self.assertIn(",away,-,", entries[1])

    def test_non_ascii_digits_are_refused(self):
        c1 = "1" * 40
        log_path = self.root / "digits.log"
        log_path.write_text(
            f"hw1\t{utc_epoch(2026, 1, 1, 10, 0)}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n",
            encoding="utf-8",
        )
        for bad in ("\u00b2", "\u0661\u0662\u0660"):
            rep = run_homewatch("days", "--log", str(log_path), "--limit", bad)
            self.assertEqual(rep.returncode, 1, rep.stdout + rep.stderr)
            self.assertIn("homewatch:", rep.stderr)
            self.assertNotIn("Traceback", rep.stderr)

            res_now = run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
                now=bad,
            )
            self.assertEqual(res_now.returncode, 1, res_now.stdout + res_now.stderr)
            self.assertIn("homewatch:", res_now.stderr)
            self.assertNotIn("Traceback", res_now.stderr)

    def test_already_received_away_blip_does_not_inflate_lag_or_never_got(self):
        t1 = utc_epoch(2026, 1, 1, 10, 0)
        away_b = self.root / "home-b-away.git"
        c1 = self.push_new_commit()
        r1 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t1, boot_id="b1",
        )
        self.assertEqual(r1.returncode, 0, r1.stdout + r1.stderr)

        os.rename(self.home_b, away_b)
        t_blip = utc_epoch(2026, 1, 2, 10, 0)
        r2 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t_blip, boot_id="b1",
        )
        self.assertEqual(r2.returncode, 1)
        log_lines = (self.state / "homewatch.log").read_text(encoding="utf-8").splitlines()
        self.assertTrue(log_lines[1].endswith(",away,-,-"), log_lines[1])

        rep_away = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(rep_away.returncode, 0, rep_away.stdout + rep_away.stderr)
        days_away, _ = parse_days_output(rep_away.stdout)
        self.assertEqual(days_away["2026-01-01"]["never_got"], "0")
        self.assertEqual(days_away["2026-01-02"]["max_lag"], "0")

        os.rename(away_b, self.home_b)
        r3 = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t_blip + 60, boot_id="b1",
        )
        self.assertEqual(r3.returncode, 0, r3.stdout + r3.stderr)
        self.assertEqual(self.rev(self.home_b), c1)
        rep_back = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        self.assertEqual(rep_back.returncode, 0, rep_back.stdout + rep_back.stderr)
        days_back, _ = parse_days_output(rep_back.stdout)
        self.assertEqual(days_back["2026-01-02"]["max_lag"], "0")

        solo_state = self.root / "solo-state"
        self.assertEqual(
            run_homewatch(
                "follow", "--state", str(solo_state), str(self.upstream), str(self.home_b),
                now=t1, boot_id="b1",
            ).returncode,
            0,
        )
        os.rename(self.home_b, away_b)
        self.assertEqual(
            run_homewatch(
                "follow", "--state", str(solo_state), str(self.upstream), str(self.home_b),
                now=t_blip, boot_id="b1",
            ).returncode,
            1,
        )
        os.rename(away_b, self.home_b)
        solo_rep = run_homewatch("days", "--state", str(solo_state), "--limit", "120")
        self.assertEqual(solo_rep.returncode, 0, solo_rep.stdout + solo_rep.stderr)
        solo_days, _ = parse_days_output(solo_rep.stdout)
        self.assertEqual(solo_days["2026-01-01"]["never_got"], "0")
        self.assertEqual(solo_days["2026-01-02"]["max_lag"], "-")
        self.assertEqual(solo_days["2026-01-02"]["status"], "fail")

        st2 = self.root / "st-blip-new"
        run_homewatch(
            "follow", "--state", str(st2), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t1, boot_id="b1",
        )
        os.rename(self.home_b, away_b)
        run_homewatch(
            "follow", "--state", str(st2), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t1 + 3600, boot_id="b1",
        )
        self.push_new_commit()
        run_homewatch(
            "follow", "--state", str(st2), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t1 + 3660, boot_id="b1",
        )
        os.rename(away_b, self.home_b)
        run_homewatch(
            "follow", "--state", str(st2), str(self.upstream), str(self.home_a), str(self.home_b),
            now=t1 + 3720, boot_id="b1",
        )
        lines2 = (st2 / "homewatch.log").read_text(encoding="utf-8").splitlines()
        self.assertTrue(lines2[1].endswith(",away,-,-"), lines2[1])
        self.assertTrue(lines2[2].endswith(",away,-,0"), lines2[2])
        rep2 = run_homewatch("days", "--state", str(st2), "--limit", "120")
        self.assertEqual(rep2.returncode, 0, rep2.stdout + rep2.stderr)
        days2, _ = parse_days_output(rep2.stdout)
        self.assertEqual(days2["2026-01-01"]["max_lag"], "60")

        c_a = "1" * 40
        from_err_log = self.root / "from-err-received.log"
        from_err_log.write_text(
            f"hw1\t{t1}\tb1\tfrom_error\t-\t{c_a}\t1\th-11111111,ok,{c_a},0\n"
            f"hw1\t{t1 + 60}\tb1\thome_error\t{c_a}\t{c_a}\t1\th-11111111,away,-,-\n",
            encoding="utf-8",
        )
        rep_fe = run_homewatch("days", "--log", str(from_err_log), "--limit", "120")
        self.assertEqual(rep_fe.returncode, 0, rep_fe.stdout + rep_fe.stderr)
        days_fe, _ = parse_days_output(rep_fe.stdout)
        self.assertEqual(days_fe["2026-01-01"]["never_got"], "0")
        self.assertEqual(days_fe["2026-01-01"]["max_lag"], "-")

    def test_since_until_non_multiple_minute_alignment(self):
        c1 = "a" * 40
        c2 = "b" * 40
        t0 = utc_epoch(2026, 1, 1, 10, 0)
        log_a = self.root / "align_a.log"
        log_a.write_text(
            f"hw1\t{t0 + 10}\tb1\tok\t{c1}\t{c1}\t1\th-12345678,ok,{c1},0\n"
            f"hw1\t{t0 + 70}\tb1\tok\t{c1}\t{c1}\t1\th-12345678,ok,{c1},0\n"
            f"hw1\t{t0 + 130}\tb1\tok\t{c1}\t{c1}\t1\th-12345678,ok,{c1},0\n",
            encoding="utf-8",
        )
        rep_a = run_homewatch(
            "days", "--log", str(log_a), "--since", str(t0 + 30), "--until", str(t0 + 120),
        )
        self.assertEqual(rep_a.returncode, 0, rep_a.stdout + rep_a.stderr)
        days_a, _ = parse_days_output(rep_a.stdout)
        self.assertEqual(days_a["2026-01-01"]["gaps"], "0")
        self.assertEqual(days_a["2026-01-01"]["status"], "ok")

        log_b = self.root / "align_b.log"
        log_b.write_text(
            f"hw1\t{t0 + 130}\tb1\tok\t{c1}\t{c1}\t1\th-12345678,ok,{c1},0\n",
            encoding="utf-8",
        )
        rep_b = run_homewatch("days", "--log", str(log_b), "--until", str(t0 + 150))
        self.assertEqual(rep_b.returncode, 1)
        self.assertIn("no valid log lines in requested window", rep_b.stderr)

        log_c = self.root / "align_c.log"
        log_c.write_text(
            f"hw1\t{t0 + 10}\tb1\thome_error\t{c2}\t{c2}\t1\th-12345678,away,-,0\n"
            f"hw1\t{t0 + 70}\tb1\thome_error\t{c2}\t{c2}\t1\th-12345678,away,-,60\n",
            encoding="utf-8",
        )
        rep_c = run_homewatch(
            "days", "--log", str(log_c), "--since", str(t0 + 30), "--until", str(t0 + 120),
        )
        self.assertEqual(rep_c.returncode, 0, rep_c.stdout + rep_c.stderr)
        days_c, _ = parse_days_output(rep_c.stdout)
        self.assertEqual(days_c["2026-01-01"]["never_got"], "1")
        self.assertEqual(days_c["2026-01-01"]["gaps"], "0")

    def test_log_line_length_limit_on_read(self):
        c1 = "c" * 40
        t0 = utc_epoch(2026, 1, 1, 10, 0)
        prefix = f"hw1\t{t0}\tb1\tok\t{c1}\t{c1}\t1\t"
        suffix = f",ok,{c1},0\n"
        exact_label = "a" * (4096 - len(prefix) - len(suffix))
        exact_line = prefix + exact_label + suffix
        self.assertEqual(len(exact_line.encode("ascii")), 4096)

        log_ok = self.root / "len_4096.log"
        log_ok.write_text(exact_line, encoding="utf-8")
        rep_ok = run_homewatch("days", "--log", str(log_ok))
        self.assertEqual(rep_ok.returncode, 0, rep_ok.stdout + rep_ok.stderr)
        days_ok, streak_ok = parse_days_output(rep_ok.stdout)
        self.assertEqual(days_ok["2026-01-01"]["status"], "ok")
        self.assertEqual(streak_ok["cut"], 0)

        over_line = prefix + (exact_label + "a") + suffix
        self.assertEqual(len(over_line.encode("ascii")), 4097)
        log_over = self.root / "len_4097.log"
        log_over.write_text(over_line, encoding="utf-8")
        rep_over = run_homewatch("days", "--log", str(log_over))
        self.assertEqual(rep_over.returncode, 1)
        self.assertIn("cut line 1: line exceeds 4096 bytes", rep_over.stderr)

        log_mix = self.root / "len_mix.log"
        log_mix.write_text(
            f"hw1\t{t0}\tb1\tok\t{c1}\t{c1}\t1\th-12345678,ok,{c1},0\n" + over_line,
            encoding="utf-8",
        )
        rep_mix = run_homewatch("days", "--log", str(log_mix))
        self.assertEqual(rep_mix.returncode, 0, rep_mix.stdout + rep_mix.stderr)
        self.assertIn("cut line 2: line exceeds 4096 bytes", rep_mix.stderr)
        _, streak_mix = parse_days_output(rep_mix.stdout)
        self.assertEqual(streak_mix["cut"], 1)

    def last_line(self, state=None):
        log_path = (state or self.state) / "homewatch.log"
        return log_path.read_text(encoding="utf-8").splitlines()[-1]

    def log_line_count(self):
        log_path = self.state / "homewatch.log"
        return len(log_path.read_bytes().splitlines()) if log_path.exists() else 0

    def fake_program(self, name, text):
        folder = self.root / ("fake-" + name)
        folder.mkdir()
        program = folder / name
        program.write_text("#!/bin/sh\n" + text, encoding="utf-8")
        program.chmod(0o755)
        return {"PATH": str(folder) + os.pathsep + os.environ.get("PATH", "")}

    def hanging_ssh(self):
        """A machine that never answers: ssh hangs and does not listen to a polite end."""
        pids = self.root / "ssh.pids"
        env = self.fake_program("ssh", f"trap '' TERM\necho $$ >> '{pids}'\nfor step in $(seq 25); do sleep 1; done\n")
        env["HOMEWATCH_RUN_SECONDS"] = "8"
        return env, pids

    def is_running(self, number):
        """False also for a program that has ended and whose new parent has not collected it yet."""
        try:
            line = pathlib.Path(f"/proc/{number}/stat").read_text(encoding="ascii", errors="replace")
        except (FileNotFoundError, ProcessLookupError):
            return False
        return line.rpartition(")")[2].split()[0] not in ("Z", "X")

    def assert_all_ended(self, pids):
        numbers = [int(item) for item in pids.read_text(encoding="ascii").split()]
        self.assertEqual(len(numbers), 1)
        deadline = time.monotonic() + 5.0
        while self.is_running(numbers[0]) and time.monotonic() < deadline:
            time.sleep(0.05)
        self.assertFalse(self.is_running(numbers[0]))

    def test_a_hanging_home_is_away_and_the_next_home_gets_the_commit(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        env, pids = self.hanging_ssh()
        start = time.monotonic()
        res = run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), "box.invalid:repo.git", str(self.home_b),
            now=base_time, boot_id="boot-1", env=env,
        )
        self.assertLess(time.monotonic() - start, 20.0)
        self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
        self.assertEqual(self.rev(self.home_b), c1)
        self.assertEqual(self.log_line_count(), 1)
        fields = self.last_line().split("\t")
        self.assertEqual(fields[3], "partial")
        self.assertIn(",away,-,0", fields[7])
        self.assertIn(f",ok,{c1},0", fields[8])
        self.assert_all_ended(pids)

    def test_a_home_stopped_while_it_writes_leaves_no_lock_behind(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        hook = self.home_a / "hooks" / "reference-transaction"
        hook.parent.mkdir(exist_ok=True)
        hook.write_text("#!/bin/sh\nexec sleep 40\n", encoding="utf-8")
        hook.chmod(0o755)
        words = ("follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b))
        run_homewatch(*words, now=base_time, boot_id="boot-1", env={"HOMEWATCH_RUN_SECONDS": "5"})
        fields = self.last_line().split("\t")
        self.assertIn(",away,-,0", fields[7])
        self.assertIn(f",ok,{c1},0", fields[8])
        hook.unlink()
        res = run_homewatch(*words, now=base_time + 60, boot_id="boot-1")
        self.assertEqual(res.returncode, 0, self.last_line())
        self.assertEqual(self.rev(self.home_a), c1)

    def test_a_hanging_from_is_from_error_and_homes_still_catch_up(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
            now=base_time, boot_id="boot-1",
        )
        env, pids = self.hanging_ssh()
        res = run_homewatch(
            "follow", "--state", str(self.state), "box.invalid:repo.git", str(self.home_a), str(self.home_b),
            now=base_time + 60, boot_id="boot-1", env=env,
        )
        self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
        self.assertIn("timed out", res.stderr)
        self.assertEqual(self.rev(self.home_b), c1)
        self.assertEqual(self.log_line_count(), 2)
        fields = self.last_line().split("\t")
        self.assertEqual(fields[3:6], ["from_error", "-", c1])
        self.assertIn(f",ok,{c1},-", fields[8])
        self.assert_all_ended(pids)

    def test_run_seconds_default_and_bounds(self):
        text = SCRIPT.read_text(encoding="utf-8")
        values = {}
        for name in ("RUN_SECONDS", "STOP_GRACE_SECONDS"):
            values[name] = int(text.split(f"\n{name} = ", 1)[1].split("\n", 1)[0])
        self.assertLess(values["RUN_SECONDS"] + 2 * values["STOP_GRACE_SECONDS"], 60)
        self.push_new_commit()
        for value, code in (("0", 1), ("3601", 1), ("x", 1), ("3600", 0)):
            res = run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a),
                now=utc_epoch(2026, 1, 1, 10, 0), env={"HOMEWATCH_RUN_SECONDS": value},
            )
            self.assertEqual(res.returncode, code, value + res.stderr)
            if code:
                self.assertIn("HOMEWATCH_RUN_SECONDS", res.stderr)

    @unittest.skipIf(os.geteuid() == 0, "root may write everywhere")
    def test_a_read_only_home_is_error_and_the_next_home_gets_the_commit(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        words = ("follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b))
        self.assertEqual(run_homewatch(*words, now=base_time, boot_id="boot-1").returncode, 0)
        c2 = self.push_new_commit()
        self.home_a.chmod(0o555)
        self.addCleanup(self.home_a.chmod, 0o755)
        for step, behind in ((60, 0), (120, 60)):
            res = run_homewatch(*words, now=base_time + step, boot_id="boot-1")
            self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
            fields = self.last_line().split("\t")
            self.assertEqual(fields[3], "partial")
            self.assertIn(f",error,{c1},{behind}", fields[7])
            self.assertEqual(self.rev(self.home_b), c2)
        self.assertEqual(self.log_line_count(), 3)

    def test_git_ended_by_a_signal_or_any_code_is_told_for_its_place_only(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        real_git = run_cmd(["which", "git"]).stdout.strip()
        env = self.fake_program(
            "git",
            'case "$*" in\n'
            f'  *"{self.home_a} fetch"*|*"-- broken-from "*) eval "$BREAK" ;;\n'
            "esac\n"
            f'exec "{real_git}" "$@"\n',
        )
        for step, break_with in enumerate(("kill -KILL $$", "exit 254", "exit 77")):
            env["BREAK"] = break_with
            res = run_homewatch(
                "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
                now=base_time + 120 * step, boot_id="boot-1", env=env,
            )
            self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
            fields = self.last_line().split("\t")
            self.assertIn(",error,-,", fields[7])
            self.assertIn(f",ok,{c1},0", fields[8])

            res = run_homewatch(
                "follow", "--state", str(self.state), "broken-from", str(self.home_b),
                now=base_time + 120 * step + 60, boot_id="boot-1", env=env,
            )
            self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
            fields = self.last_line().split("\t")
            self.assertEqual(fields[3], "from_error")
            self.assertIn(f",ok,{c1},-", fields[7])
        self.assertEqual(self.log_line_count(), 6)

    def test_a_window_without_lines_is_all_gaps_with_both_bounds_only(self):
        c1 = "e" * 40
        log_path = self.root / "quiet.log"
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        log_path.write_text(
            f"hw1\t{base_time}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n", encoding="utf-8",
        )
        since = ("--since", str(base_time + 3600))
        report = run_homewatch("days", "--log", str(log_path), *since, "--until", str(base_time + 3900))
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["gaps"], "5")
        self.assertEqual(days["2026-01-01"]["max_lag"], "-")
        self.assertEqual(days["2026-01-01"]["status"], "fail")
        self.assertEqual(streak["count"], 0)
        for bound in (since, ("--until", str(base_time - 60))):
            report = run_homewatch("days", "--log", str(log_path), *bound)
            self.assertEqual(report.returncode, 1, report.stdout)
            self.assertIn("no valid log lines in requested window", report.stderr)

    def test_streak_counts_the_days_in_a_row(self):
        c1 = "a" * 40
        first = utc_epoch(2026, 1, 1)
        log_path = self.root / "row.log"
        log_path.write_text(
            "".join(
                f"hw1\t{first + 60 * minute}\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n"
                for minute in range(3 * 1440)
                if minute != 5
            ),
            encoding="utf-8",
        )
        days, streak = parse_days_output(run_homewatch("days", "--log", str(log_path)).stdout)
        self.assertEqual([day["status"] for day in days.values()], ["fail", "ok", "ok"])
        self.assertEqual(streak["count"], 2)

    def test_a_cut_end_does_not_swallow_the_next_line(self):
        base_time = utc_epoch(2026, 1, 1, 10, 0)
        self.push_new_commit()
        words = ("follow", "--state", str(self.state), str(self.upstream), str(self.home_a))
        run_homewatch(*words, now=base_time, boot_id="boot-1")
        with open(self.state / "homewatch.log", "ab") as log_file:
            log_file.write(b"hw1\t17\r672")
        for step in (60, 120):
            run_homewatch(*words, now=base_time + step, boot_id="boot-1")
        report = run_homewatch("days", "--state", str(self.state))
        days, streak = parse_days_output(report.stdout)
        self.assertEqual(days["2026-01-01"]["gaps"], "0")
        self.assertEqual(streak["cut"], 1)
        self.assertIn("cut line 2:", report.stderr)

    def test_a_hook_that_speaks_of_fast_forward_is_still_an_error(self):
        self.push_new_commit()
        hook = self.home_a / "hooks" / "pre-receive"
        hook.parent.mkdir(exist_ok=True)
        hook.write_text("#!/bin/sh\necho 'fetch first [rejected] (non-fast-forward)' >&2\nexit 1\n", encoding="utf-8")
        hook.chmod(0o755)
        run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), "file://" + str(self.home_a),
            now=utc_epoch(2026, 1, 1, 10, 0), boot_id="boot-1",
        )
        self.assertIn(",error,-,", self.last_line())

    def test_refusals_are_told_without_a_traceback(self):
        self.push_new_commit()
        log_path = self.root / "short.log"
        c1 = "a" * 40
        log_path.write_text(f"hw1\t60\tb1\tok\t{c1}\t{c1}\t1\th1-a,ok,{c1},0\n", encoding="utf-8")
        blocked = self.root / "a-file"
        blocked.write_text("", encoding="utf-8")
        for words in (
            ("days", "--log", str(log_path), "--limit", "9" * 5000),
            ("follow", "--state", str(blocked / "state"), str(self.upstream), str(self.home_a)),
            ("follow", "--state", str(self.state), str(self.upstream), os.fsdecode(b"/nowhere/x\xff.git")),
        ):
            res = run_homewatch(*words)
            self.assertEqual(res.returncode, 1, res.stdout + res.stderr)
            self.assertNotIn("Traceback", res.stderr)
        self.assertIn(",away,-,", self.last_line())

    def test_an_address_with_a_colon_is_remote_whether_it_is_there_or_not(self):
        self.push_new_commit()
        env = self.fake_program("ssh", "exit 255\n")
        words = [sys.executable, "-I", "-B", str(SCRIPT), "follow", "--state", str(self.state)]
        words += [str(self.upstream), "box:repo.git"]
        labels = []
        for _ in range(2):
            run_cmd(words, cwd=self.root, env=env)
            label, state, _ = self.last_line().split("\t")[7].split(",", 2)
            self.assertEqual(state, "away")
            labels.append(label)
            git_run(None, "init", "--bare", "--initial-branch=main", str(self.root / "box:repo.git"))
        self.assertEqual(labels[0], labels[1])

    def replace_branch(self, home):
        other = self.root / "other"
        git_run(None, "init", "--initial-branch=main", str(other))
        (other / "other.txt").write_text("other\n", encoding="utf-8")
        who = ("-c", "user.name=tester", "-c", "user.email=tester@example.invalid")
        git_run(None, "-C", str(other), "add", "other.txt")
        git_run(None, "-C", str(other), *who, "commit", "-m", "other")
        git_run(None, "-C", str(other), "push", "--force", str(home), "HEAD:refs/heads/main")
        return self.rev(home)

    def follow_both(self, now):
        return run_homewatch(
            "follow", "--state", str(self.state), str(self.upstream), str(self.home_a), str(self.home_b),
            now=now, boot_id="b1",
        )

    def days_of_lines(self, *lines):
        """Each line: status, FROM's commit, the mirror's commit, then the homes; one line a minute."""
        first = utc_epoch(2026, 1, 1, 10, 0)
        log_path = self.root / "made.log"
        log_path.write_text(
            "".join(
                f"hw1\t{first + 60 * minute}\tb1\t{status}\t{from_oid}\t{mirror_oid}\t{len(homes)}\t"
                + "\t".join(f"h{number}-a,{home},-" for number, home in enumerate(homes)) + "\n"
                for minute, (status, from_oid, mirror_oid, *homes) in enumerate(lines)
            ),
            encoding="utf-8",
        )
        report = run_homewatch("days", "--log", str(log_path))
        self.assertEqual(report.returncode, 0, report.stdout + report.stderr)
        self.assertNotIn("cut line", report.stderr)
        return parse_days_output(report.stdout)[0]["2026-01-01"]

    def test_a_diverged_home_that_had_the_commit_is_behind_from_the_loss_on(self):
        first = utc_epoch(2026, 1, 1, 23, 59)
        c1 = self.push_new_commit()
        self.assertEqual(self.follow_both(first).returncode, 0)
        other = self.replace_branch(self.home_b)
        for minute in range(1, 5):
            self.assertEqual(self.follow_both(first + 60 * minute).returncode, 1)
            self.assertTrue(self.last_line().endswith(f",diverged,{other},{60 * minute - 60}"), self.last_line())
        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        days, streak = parse_days_output(report.stdout)
        self.assertEqual([days["2026-01-01"][key] for key in ("max_lag", "never_got", "status")], ["0", "0", "ok"])
        self.assertEqual([days["2026-01-02"][key] for key in ("max_lag", "never_got", "status")], ["180", "1", "fail"])
        self.assertEqual(streak["count"], 0)

        git_run(self.home_b, "update-ref", "-d", "refs/heads/main")
        self.assertEqual(self.follow_both(first + 300).returncode, 0)
        self.assertEqual(self.rev(self.home_b), c1)
        days, _ = parse_days_output(run_homewatch("days", "--state", str(self.state), "--limit", "240").stdout)
        self.assertEqual([days["2026-01-02"][key] for key in ("max_lag", "never_got", "status")], ["240", "0", "ok"])

    def test_an_error_home_set_back_to_an_old_commit_is_behind_from_the_loss_on(self):
        first = utc_epoch(2026, 1, 1, 23, 57)
        c1 = self.push_new_commit()
        self.assertEqual(self.follow_both(first).returncode, 0)
        self.push_new_commit()
        self.assertEqual(self.follow_both(first + 60).returncode, 0)
        git_run(self.home_b, "update-ref", "refs/heads/main", c1)
        self.home_b.chmod(0o555)
        self.addCleanup(self.home_b.chmod, 0o755)
        for minute in range(2, 6):
            self.assertEqual(self.follow_both(first + 60 * minute).returncode, 1)
            self.assertTrue(self.last_line().endswith(f",error,{c1},{60 * minute - 120}"), self.last_line())
        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        days, _ = parse_days_output(report.stdout)
        self.assertEqual([days["2026-01-01"][key] for key in ("max_lag", "never_got", "status")], ["0", "1", "fail"])
        self.assertEqual([days["2026-01-02"][key] for key in ("max_lag", "never_got", "status")], ["180", "0", "fail"])

    def test_a_home_wiped_to_an_empty_folder_is_behind_from_the_loss_on(self):
        first = utc_epoch(2026, 1, 1, 10, 0)
        c1 = self.push_new_commit()
        self.assertEqual(self.follow_both(first).returncode, 0)
        kept = self.root / "home-b-kept.git"
        os.rename(self.home_b, kept)
        self.home_b.mkdir()
        for minute in range(1, 5):
            self.assertEqual(self.follow_both(first + 60 * minute).returncode, 1)
            self.assertTrue(self.last_line().endswith(f",error,-,{60 * minute - 60}"), self.last_line())
        report = run_homewatch("days", "--state", str(self.state), "--limit", "120")
        days, streak = parse_days_output(report.stdout)
        self.assertEqual([days["2026-01-01"][key] for key in ("max_lag", "never_got", "status")], ["180", "1", "fail"])
        self.assertEqual(streak["count"], 0)

        self.home_b.rmdir()
        os.rename(kept, self.home_b)
        self.assertEqual(self.follow_both(first + 300).returncode, 0)
        self.assertTrue(self.last_line().endswith(f",ok,{c1},0"), self.last_line())
        days, _ = parse_days_output(run_homewatch("days", "--state", str(self.state), "--limit", "240").stdout)
        self.assertEqual([days["2026-01-01"][key] for key in ("max_lag", "never_got", "status")], ["240", "0", "ok"])

    def test_a_loss_seen_while_from_is_quiet_counts_from_there(self):
        c1, other = "1" * 40, "2" * 40
        lost = ("from_error", "-", c1, f"diverged,{other}")
        day = self.days_of_lines(
            ("ok", c1, c1, f"ok,{c1}"), lost, lost, ("home_error", c1, c1, f"diverged,{other}"),
        )
        self.assertEqual([day["max_lag"], day["never_got"]], ["120", "1"])

        self.push_new_commit()
        self.assertEqual(self.follow_both(utc_epoch(2026, 1, 1, 10, 0)).returncode, 0)
        self.replace_branch(self.home_b)
        away = self.root / "upstream-away.git"
        os.rename(self.upstream, away)
        self.assertEqual(self.follow_both(utc_epoch(2026, 1, 1, 10, 1)).returncode, 1)
        self.assertEqual(self.last_line().split("\t")[3], "from_error")
        os.rename(away, self.upstream)
        self.assertEqual(self.follow_both(utc_epoch(2026, 1, 1, 10, 3)).returncode, 1)
        self.assertTrue(self.last_line().endswith(",120"), self.last_line())

    def test_only_a_home_known_to_lack_the_commit_has_lost_it(self):
        c1, other = "1" * 40, "2" * 40
        for home, lag, never_got in (
            ("away,-", "0", "0"),
            ("error,-", "60", "1"),
            (f"error,{c1}", "0", "0"),
            (f"error,{other}", "60", "1"),
            ("diverged,-", "60", "1"),
        ):
            again = ("home_error", c1, c1, home)
            day = self.days_of_lines(("ok", c1, c1, f"ok,{c1}"), again, again)
            self.assertEqual([day["max_lag"], day["never_got"]], [lag, never_got], home)

    def test_a_commit_lost_by_two_homes_is_one_commit(self):
        c1, other = "1" * 40, "2" * 40
        day = self.days_of_lines(
            ("ok", c1, c1, f"ok,{c1}", f"ok,{c1}"),
            ("partial", c1, c1, f"diverged,{other}", f"ok,{c1}"),
            ("home_error", c1, c1, f"diverged,{other}", f"diverged,{other}"),
        )
        self.assertEqual([day["max_lag"], day["never_got"]], ["60", "1"])


if __name__ == "__main__":
    unittest.main()
