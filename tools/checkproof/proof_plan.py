"""The list of runs that a question needs, worked out before the first one, and the trees they look at. All git work is done in a store of our own."""

import collections
import json
import os
import pathlib
import re
import shutil
import subprocess
import tempfile

BROKEN, REPAIRED, TAKEN_OUT, GOOD = "broken", "repaired", "taken out", "good"
REPEATS = 20
FILE_NAME = re.compile(r"[A-Za-z0-9_+-][A-Za-z0-9_.+-]*(?:/[A-Za-z0-9_+-][A-Za-z0-9_.+-]*)*")
QUIET = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1", "GIT_TERMINAL_PROMPT": "0", "LC_ALL": "C"}
WRITER = {f"GIT_{who}_{what}": value for who in ("AUTHOR", "COMMITTER") for what, value in (("NAME", "checkproof"), ("EMAIL", "none"), ("DATE", "@0 +0000"))}

Pair = collections.namedtuple("Pair", "name before after test")
Row = collections.namedtuple("Row", "check where fault commit code tree carried repeat test")


class InputError(Exception):
    """The question cannot be asked in this way."""


def git(folder, *words, data=None, **more):
    """What git prints. It never sees the settings of the person who calls us."""
    env = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")} | QUIET | more
    done = subprocess.run(["git", "-C", str(folder), *words], input=data, capture_output=True, env=env, check=False)
    if done.returncode != 0:
        said = done.stderr.decode("utf-8", "replace").strip().splitlines()
        raise InputError(f"git {words[0]}: {said[0] if said else 'failed'}")
    return done.stdout


def commit_of(repository, name):
    if not name or name.startswith("-"):
        raise InputError(f"'{name}' is no commit")
    try:
        return git(repository, "rev-parse", "--verify", "--quiet", name + "^{commit}").decode().strip()
    except InputError as error:
        raise InputError(f"'{name}' is no commit of this repository") from error


class Store:
    """A bare copy that borrows the objects of the repository and writes only its own. The repository stays as it was."""

    def __init__(self, repository, folder):
        self.folder = folder
        if not folder.is_dir():
            part = folder.with_suffix(".part")
            shutil.rmtree(part, ignore_errors=True)
            git(repository, "clone", "--quiet", "--bare", "--shared", "--no-tags", str(repository), str(part))
            os.replace(part, folder)
        self.index = {"GIT_INDEX_FILE": str(self.new_folder() / "index")}

    def new_folder(self):
        """A place for the index of this start. A git of a stopped start may have left its lock, or may still write, in the old one."""
        for old in self.folder.glob("plan.index-*"):
            shutil.rmtree(old, ignore_errors=True)
        return pathlib.Path(tempfile.mkdtemp(prefix="plan.index-", dir=self.folder))

    def ask(self, *words, data=None):
        return git(self.folder, *words, data=data, **self.index, **WRITER)

    def entry(self, commit, name):
        """'100644 blob 1234...' of a file in a commit, or an empty text."""
        return self.ask("ls-tree", commit, "--", name).decode().partition("\t")[0]

    def with_files(self, commit, names, source):
        """The commit with these files as they are in source. (commit to look at, its tree, the files that were changed)"""
        missing = [name for name in names if " blob " not in self.entry(source, name)]
        if missing:
            raise InputError(f"--carry {missing[0]}: no such file in {source[:12]}")
        changed = [name for name in names if self.entry(commit, name) != self.entry(source, name)]
        self.ask("read-tree", commit)
        self.carry(changed, source)
        return *self.commit(commit), changed

    def carry(self, names, source):
        for name in names:
            mode, _, blob = self.entry(source, name).split(" ")
            self.ask("update-index", "--add", "--replace", "--cacheinfo", f"{mode},{blob},{name}")

    def without_repair(self, tip, pair, names, source):
        """The tip with the repair taken back, but not in the carried files: they hold the check itself."""
        leave = [f":(top,exclude,literal){name}" for name in names]
        change = self.ask("diff", "--binary", "--full-index", "--no-renames", "--no-ext-diff", "--no-textconv", pair.before, pair.after, "--", ":(top)", *leave)
        if not change:
            raise InputError(f"{pair.name}: the repair changes nothing beside the carried files")
        self.ask("read-tree", tip)
        try:
            self.ask("apply", "--cached", "-R", "-", data=change)
        except InputError as error:
            raise InputError(f"{pair.name}: the repair cannot be taken out of {tip[:12]}; name another --out-of") from error
        self.carry(names, source)
        return *self.commit(tip), names

    def commit(self, parent):
        """The tree in the index as a commit; the parent itself when nothing was changed. The same tree always gets the same commit."""
        tree = self.ask("write-tree").decode().strip()
        if tree == self.ask("rev-parse", parent + "^{tree}").decode().strip():
            return parent, tree
        return self.ask("commit-tree", tree, "-p", parent, "-m", "checkproof").decode().strip(), tree

    def good_versions(self, tip, count, pair, began):
        """The last commits of the main line without the broken one. With began, all that hold the fault are left out: they have it and not yet the repair."""
        line = self.ask("rev-list", "--first-parent", tip).decode().split()
        ill = {pair.before} if pair else set()
        if began:
            ill |= self.behind(began, tip) - self.behind(pair.after, tip)
        return [commit for commit in line if commit not in ill][:count]

    def behind(self, commit, tip):
        return {commit, *self.ask("rev-list", "--ancestry-path", f"{commit}..{tip}").decode().split()}


def rows_of(check, where, fault, commit, found, repeats=1, test="-"):
    code, tree, carried = found
    return [Row(check, where, fault, commit, code, tree, ",".join(carried) or "-", number, test) for number in range(1, repeats + 1)]


def pair_rows(store, question, pair, repeats):
    names, source = question["carry"], question["carry_from"] or pair.after
    rows = []
    for where, commit, times in ((BROKEN, pair.before, 1), (REPAIRED, pair.after, repeats)):
        found = store.with_files(commit, names, source)
        for check, _ in question["checks"]:
            rows += rows_of(check, where, pair.name, commit, found, times, pair.test)
    return rows


def good_rows(store, question, count):
    pair = Pair(*question["pairs"][0]) if question["pairs"] else None
    source = question["carry_from"] or (pair.after if pair else question["tip"])
    rows = []
    for commit in store.good_versions(question["tip"], count, pair, question["began"]):
        found = store.with_files(commit, question["carry"], source)
        for check, _ in question["checks"]:
            rows += rows_of(check, GOOD, "-", commit, found, 1, pair.test if pair else "-")
    return rows


def all_rows(store, question):
    """Every run of the question, in the order of the table. Runs on one tree stand together."""
    command, rows = question["command"], []
    for pair in [Pair(*fields) for fields in question["pairs"]]:
        rows += pair_rows(store, question, pair, REPEATS if command == "new" else 1)
        if command == "new":
            out_of = question["out_of"] or pair.after
            found = store.without_repair(out_of, pair, question["carry"], question["carry_from"] or pair.after)
            rows += rows_of(question["checks"][0][0], TAKEN_OUT, pair.name, out_of, found, 1, pair.test)
    return rows + (good_rows(store, question, question["good"]) if question["good"] else [])


def save(path, question, rows):
    """Whole or not at all."""
    part = path.with_suffix(".part")
    with open(part, "w", encoding="utf-8") as file:
        json.dump({"question": question, "rows": rows}, file)
        file.flush()
        os.fsync(file.fileno())
    os.replace(part, path)


def load(path):
    try:
        found = json.loads(path.read_text("utf-8"))
        return found["question"], [Row(*row) for row in found["rows"]]
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise InputError(f"{path}: this is no plan of ours") from error
