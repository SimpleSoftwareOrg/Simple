"""What the tests of landscan share: made-up keys, a repository of their own, and a stand-in for gitleaks.

With LANDSCAN_GITLEAKS set (tests/real_git.sh does it) the real program takes the place of the stand-in, and its pin is the one of the repository.
"""

import base64
import hashlib
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[3]
REAL = os.environ.get("LANDSCAN_GITLEAKS", "")
STAND_IN = r'''#!/usr/bin/env -S python3 -I -B
import json, os, re, sys
RULES = {"google-access-token": r"ya29\.[A-Za-z0-9_.-]{16,}", "github-pat": r"ghp_[0-9a-zA-Z]{36}",
         "private-key": r"-----BEGIN[ A-Z0-9_-]{0,100}PRIVATE KEY-----[\s\S]{64,}?KEY-----",
         "curl-auth-user": r"\bcurl\b(?:.*|.*(?:[\r\n]{1,2}.*){1,5})[ \t\n\r]-u [\w.-]+:[\w.-]+"}
data = os.read(0, 100000)
finds, start, taken = [], 0, len(data.decode("utf-8", "ignore"))
text = (data + sys.stdin.buffer.read()).decode("utf-8")
while start < len(text):
    empty = text.find("\n\n", start + taken)
    end = min(len(text), empty + 2 if 0 <= empty < start + taken + 25000 else start + taken + 25000)
    for rule, pattern in RULES.items():
        for match in re.finditer(pattern, text[start:end]):
            first, last = start + match.start(), start + match.end() - 1
            finds.append({"RuleID": rule, "StartLine": 1 + text.count("\n", 0, first), "EndLine": 1 + text.count("\n", 0, last)})
    start, taken = end, 100000
print(json.dumps(finds))
sys.exit(7 if finds else 0)
'''


SMALL_PIPES = '''#!/usr/bin/env -S python3 -I -B
import functools, pathlib, runpy, subprocess
subprocess.Popen = functools.partial(subprocess.Popen, pipesize=4096)
runpy.run_path(str(pathlib.Path(__file__).with_name("landscan_itself")), run_name="__main__")
'''


def letters(name, count):
    text = "".join(base64.b64encode(hashlib.sha512(b"%s %d" % (name.encode(), step)).digest()).decode()[:80] for step in range(count // 80 + 1))
    return text.replace("+", "a").replace("/", "b")[:count]


def service_key(name):
    return "gh" + "p_" + letters(name, 36)


BEGIN = "-----BEGIN PRIVATE" + " KEY-----"
END = "-----END PRIVATE" + " KEY-----"


def key_lines(name, count):
    text = letters(name, 64 * count)
    return [text[place:place + 64] for place in range(0, len(text), 64)]


def digest(rule, path, *lines):
    return hashlib.sha256(b"\0".join(part.encode() for part in (rule, path, *lines))).hexdigest()


class Place(unittest.TestCase):
    """A copy of the program with its rules, and a repository with one commit, `base`."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = pathlib.Path(folder.name)
        self.tools, self.tree, self.program = self.home / "simple/tools/landscan", self.home / "tree", self.home / "gitleaks"
        self.secrets = []
        for name in ("tools/landscan/landscan", "tools/landscan/gitleaks.version", "apps/factory/leaks/leaks.toml"):
            (self.home / "simple" / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / name, self.home / "simple" / name)
        if REAL:
            self.program = pathlib.Path(REAL)
        else:
            self.use(STAND_IN)
        self.tree.mkdir()
        self.git("init", "-q", "--initial-branch=main")
        self.base = self.commit({"README.md": "one\n"})

    def use(self, script):
        """Puts a stand-in in the place of gitleaks and pins it."""
        self.program = self.home / "gitleaks"
        self.program.write_text(script)
        self.program.chmod(0o755)
        (self.tools / "gitleaks.version").write_text(hashlib.sha256(script.encode()).hexdigest() + "\n")

    def set_number(self, name, value):
        """Changes one limit in the copy of the program."""
        lines = (self.tools / "landscan").read_text().split("\n")
        places = [place for place, line in enumerate(lines) if line.startswith(name + " = ")]
        self.assertEqual(len(places), 1)
        lines[places[0]] = "%s = %d" % (name, value)
        (self.tools / "landscan").write_text("\n".join(lines))

    def use_small_pipes(self):
        """Every pipe that the copy of the program makes holds 4,096 bytes, as for a user who has too many of them."""
        program = self.tools / "landscan"
        program.rename(self.tools / "landscan_itself")
        program.write_text(SMALL_PIPES)
        program.chmod(0o755)

    def git(self, *words):
        kept = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
        settings = ("-c", "user.name=example", "-c", "user.email=example@example.invalid", "-c", "gc.auto=0", "-c", "core.autocrlf=false")
        done = subprocess.run(["git", *settings, "-C", str(self.tree), *words], check=True, stdout=subprocess.PIPE,
                              env={**kept, "GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1"})
        return done.stdout.decode().strip()

    def put(self, files):
        for name, content in files.items():
            path = self.tree / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content if isinstance(content, bytes) else content.encode())

    def commit(self, files, message="Work", *more):
        self.put(files)
        self.git("add", "-A")
        self.git("commit", "-q", "--allow-empty", "-m", message, *more)
        return self.git("rev-parse", "HEAD")

    def look(self, old, new, *more, repository=None, program=None):
        """Exit code and lines of a look. None of self.secrets may stand in them."""
        surroundings = {"PATH": os.environ["PATH"], "HOME": str(self.home), "LANDSCAN_GITLEAKS": str(program or self.program)}
        done = subprocess.run([str(self.tools / "landscan"), str(repository or self.tree), old, new, *map(str, more)], cwd=self.home,
                              env=surroundings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        said = done.stdout.decode()
        for secret in self.secrets:
            self.assertNotIn(secret, said)
        return done.returncode, said.splitlines()

    def assert_found(self, answer, *rows, commits, files, known=0):
        found = ["\t".join(("landscan: found", *row)) for row in rows]
        last = "landscan: %d commits, %d changed files, %d found, %d known" % (commits, files, len(rows), known)
        self.assertEqual(answer, (1 if rows else 0, [*found, last]))

    def assert_not_looked(self, answer, reason):
        self.assertEqual(answer, (2, ["landscan: could not look: " + reason]))
