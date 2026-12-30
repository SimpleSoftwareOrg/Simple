#!/usr/bin/env python3
"""Lays an OUT folder of designstub over a copy of the tree, builds and checks it there and names the design part of each complaint."""

import argparse
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import tomllib

MAP_FILE = "stub_map.tsv"
SCOPE_FILE = "tools/evscopes.toml"
DRAFT_APPLICATION = "draft_stub"
CLEAN, COMPLAINTS, NOT_CHECKED = 0, 1, 2
NOT_COPIED = (".git", "buck-out", "__pycache__")
PATH_WORD = re.compile(r"[A-Za-z0-9_.+/-]+")
FINDING = re.compile(r"^[a-z][a-z0-9]*(?:-[a-z0-9]+)* [A-Za-z0-9_./]\S*: ")
EXPECTED_OF_A_DRAFT = "catalog-without-lock "
LIMITS_CODE = """
import sys
sys.path.insert(0, "tools")
import evlimits
scope = evlimits.load_scope(".")
context = evlimits.Context(".", evlimits.ctest_macros("."), evlimits.Allows([]))
count = 0
for path in sys.argv[1:]:
    found = list(context.check(path).findings)
    if evlimits.place_of(path, scope) is None:
        found.append(evlimits.Finding("file-without-limits-scope", path, "under no checked or exempt path of [limits]"))
    for finding in found:
        print(f"{finding.name} {finding.where}: {finding.detail}")
    count += len(found)
print(f"evlimits: {len(sys.argv) - 1} generated files checked, {count} findings")
sys.exit(1 if count else 0)
"""


class CannotCheck(Exception):
    pass


def first_link(root, path):
    """The first link on the way from root down to path, path itself included."""
    parts = path.split("/")
    for end in range(1, len(parts) + 1):
        place = "/".join(parts[:end])
        if os.path.islink(os.path.join(root, place)):
            return place
    return None


class Owners:
    """The design part and file of each generated path, as stub_map.tsv gives them."""

    def __init__(self, rows):
        self.files = rows

    @classmethod
    def read(cls, path):
        rows = {}
        with open(path, encoding="utf-8") as handle:
            for number, line in enumerate(handle, start=1):
                columns = line.rstrip("\n").split("\t")
                if len(columns) != 3 or not all(columns):
                    raise CannotCheck(f"{path}:{number}: a row has the three columns path, part and design file")
                if any(part in ("", ".", "..") for part in columns[0].split("/")):
                    raise CannotCheck(f"{path}:{number}: {columns[0]} does not stay below the folder it begins in")
                rows[columns[0]] = f"{columns[1]} ({columns[2]})"
        if not rows:
            raise CannotCheck(f"{path}: the map is empty")
        return cls(rows)

    def packages(self):
        return sorted(os.path.dirname(path) for path in self.files if os.path.basename(path) == "BUCK")

    def of_word(self, word):
        word = word.strip("/").removeprefix("./").rstrip(".")
        parts = word.split("/")
        for start in range(len(parts)):
            if "/".join(parts[start:]) in self.files:
                return [self.files["/".join(parts[start:])]]
        for start in range(len(parts) - 1):
            folder = "/".join(parts[start:])
            below = {owner for path, owner in self.files.items() if path.startswith(folder + "/")}
            if below and folder != "lib/mod":
                return sorted(below)
        if len(parts) > 1:
            ends = {owner for path, owner in self.files.items() if path.endswith("/" + word)}
            return sorted(ends) if len(ends) == 1 else []
        return []

    def of_line(self, line):
        for word in PATH_WORD.findall(line):
            found = self.of_word(word)
            if found:
                return ", ".join(found)
        return None


def print_lines(lines, owners):
    """Prints each line behind its design part and returns how many of them have one."""
    named = 0
    for line in lines:
        owner = owners.of_line(line)
        named += owner is not None
        print(f"{owner or 'no part'}: {line}")
    return named


def lines_of(text):
    return [line.rstrip() for line in text.splitlines() if line.strip()]


def check_log(path, owners):
    with open(path, encoding="utf-8", errors="replace") as handle:
        lines = lines_of(handle.read())
    if print_lines(lines, owners):
        return COMPLAINTS
    print("the log names no file of the design, so it does not tell whether the design is clean", file=sys.stderr)
    return NOT_CHECKED


def run_step(label, words, scratch, owners):
    """Runs one check. All that a red one says is printed; only the missing lock of a draft catalog is no complaint."""
    try:
        done = subprocess.run(words, cwd=scratch, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
    except OSError as error:
        raise CannotCheck(f"{label}: cannot run {words[0]}: {error}") from error
    lines = lines_of(done.stdout.decode("utf-8", "replace"))
    expected = [line for line in lines if line.startswith(EXPECTED_OF_A_DRAFT) and owners.of_line(line)]
    findings = [line for line in lines if FINDING.match(line)]
    for line in expected:
        print(f"{label}: expected of a draft: {line}")
    if done.returncode == 0 or (done.returncode == 1 and findings and findings == expected):
        print(f"{label}: green")
        return True
    print_lines([line for line in lines if line not in expected], owners)
    print(f"{label}: red, exit {done.returncode}")
    return False


def systems_of(owners):
    return sorted({"/".join(path.split("/")[:2]) for path in owners.files if path.startswith("systems/")})


def declare_systems(scratch, owners):
    """A system that no application of the tree has gets one of its own, in the copy only."""
    path = os.path.join(scratch, SCOPE_FILE)
    with open(path, "rb") as handle:
        table = tomllib.load(handle)
    known = {system if isinstance(system, str) else system["root"]
             for application in table.get("application", []) for system in application["systems"]}
    new = [system for system in systems_of(owners) if system not in known]
    if not new:
        return
    link = first_link(scratch, SCOPE_FILE)
    if link:
        raise CannotCheck(f"{SCOPE_FILE} is reached through the link {link}, so a row for the copy would change the real file")
    listed = ", ".join(f'"{system}"' for system in new)
    with open(path, "a", encoding="utf-8") as handle:
        handle.write(f'\n[[application]]\nname = "{DRAFT_APPLICATION}"\nroot = "apps/{DRAFT_APPLICATION}"\nsystems = [{listed}]\n')
    print(f"declared in the copy only, a permanent module needs a row in {SCOPE_FILE}: {', '.join(new)}")


def not_free(tree, path):
    """Why a generated path cannot be written into a copy of the tree, or None."""
    link = first_link(tree, os.path.dirname(path))
    if link:
        return f"{path} lies behind the link {link} of the tree"
    return f"{path} exists in the tree already" if os.path.lexists(os.path.join(tree, path)) else None


def lay_over(tree, out, scratch, owners):
    """Copies the tree and puts OUT over it. A path that the tree has, or that lies behind a link, stops it before the copy."""
    reasons = {path: not_free(tree, path) for path in sorted(owners.files)}
    for path, reason in reasons.items():
        if reason:
            print(f"{owners.files[path]}: {reason}")
    if any(reasons.values()):
        return False
    shutil.copytree(tree, scratch, symlinks=True, ignore=shutil.ignore_patterns(*NOT_COPIED))
    for name in os.listdir(tree):
        if os.path.islink(os.path.join(tree, name)):
            os.unlink(os.path.join(scratch, name))
            os.symlink(os.path.realpath(os.path.join(tree, name)), os.path.join(scratch, name))
    for path in owners.files:
        target = os.path.join(scratch, path)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copyfile(os.path.join(out, path), target)
    declare_systems(scratch, owners)
    return True


def steps(options, owners):
    if options.build_cmd:
        yield "build", shlex.split(options.build_cmd)
    elif not options.skip_build:
        yield "build", ["buck2", "test", *(f"//{package}:" for package in owners.packages())]
    if options.gate_cmd:
        yield "gate", shlex.split(options.gate_cmd)
    sources = sorted(path for path in owners.files if path.endswith((".c", ".h")))
    yield "evlimits", [sys.executable, "-B", "-c", LIMITS_CODE, *sources]
    yield "evborders", [sys.executable, "-B", "tools/evborders.py", "--root", "."]
    yield "evlock lint", [sys.executable, "-B", "tools/evlock.py", "--root", ".", "lint"]


def check_out(options, owners, holder):
    tree = os.path.realpath(options.tree)
    if os.path.commonpath([tree, os.path.realpath(holder)]) == tree:
        raise CannotCheck("the scratch folder is inside the tree, whose copy would then hold itself")
    scratch = os.path.join(holder, "tree")
    if not lay_over(options.tree, options.out, scratch, owners):
        return COMPLAINTS
    try:
        green = [run_step(label, words, scratch, owners) for label, words in steps(options, owners)]
    finally:
        if not options.build_cmd and not options.skip_build and shutil.which("buck2"):
            subprocess.run(["buck2", "kill"], cwd=scratch, capture_output=True, check=False)
    if options.skip_build:
        print("build: left out, so nothing here says that the modules compile")
    return CLEAN if all(green) else COMPLAINTS


def parse(words):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", help="the folder that designstub wrote")
    parser.add_argument("--tree", default=os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../..")),
                        help="the repository tree to copy (default: the one of this script)")
    parser.add_argument("--scratch", help="where the copy is made and removed again (default: the folder for temporary files)")
    parser.add_argument("--build-cmd", help="another build command, run in the copy (default: buck2 test of the generated packages)")
    parser.add_argument("--skip-build", action="store_true", help="run the checks of the tree without a build")
    parser.add_argument("--gate-cmd", help="one more check, run in the copy before evlimits, evborders and evlock lint")
    parser.add_argument("--log", help="run nothing and name the design parts in the lines of this kept log")
    return parser.parse_args(words)


def main(words=None):
    options = parse(words)
    try:
        owners = Owners.read(os.path.join(options.out, MAP_FILE))
        if options.log:
            return check_log(options.log, owners)
        with tempfile.TemporaryDirectory(prefix="check_stub_", dir=options.scratch) as holder:
            return check_out(options, owners, holder)
    except (CannotCheck, OSError, ValueError) as error:
        print(f"check_stub: {error}", file=sys.stderr)
        return NOT_CHECKED


if __name__ == "__main__":
    sys.exit(main())
