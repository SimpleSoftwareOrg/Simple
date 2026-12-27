"""whatships.py [--memory] [--work FOLDER] BASE HEAD: which programs and which of their systems differ between two commits.

Lays both commits after each other into the same folder, builds them there with Buck2 and lets the program whatships-compare speak.
README.md has the output and the exit codes. The repository itself is only read.
"""

import argparse
import hashlib
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import tomllib

STOPPED = 3
FLAGS = ["--config-file", ".github/ci/local.buckconfig", "--target-platforms", "toolchains//:linux_release", "--console", "simple"]
COMPARE = "simple//tools/whatships:whatships-compare"
COMMIT = re.compile(r"[0-9a-f]{40}")
LOAD, WRITABLE = 1, 2
CLOSED = {"GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1", "GIT_NO_LAZY_FETCH": "1", "GIT_NO_REPLACE_OBJECTS": "1", "LC_ALL": "C"}


class Stop(Exception):
    """The run ends here with a message."""


def git(folder, *words):
    done = subprocess.run(["git", "-C", str(folder), *words], capture_output=True, env={**os.environ, **CLOSED}, check=False)
    if done.returncode != 0:
        raise Stop("git %s: %s" % (words[0], done.stderr.decode("utf-8", "replace").strip()))
    return done.stdout


def commit_of(root, name):
    commit = git(root, "rev-parse", "--verify", "--end-of-options", name + "^{commit}").decode().strip()
    if not COMMIT.fullmatch(commit):
        raise Stop("%s is not a commit" % name)
    return commit


def unpack(repository, commit, folder):
    folder.mkdir(parents=True, exist_ok=True)
    packed = git(repository, "archive", "--format=tar", commit)
    done = subprocess.run(["tar", "-x", "-C", str(folder)], input=packed, capture_output=True, check=False)
    if done.returncode != 0:
        raise Stop("tar: " + done.stderr.decode("utf-8", "replace").strip())


def lay(root, commit, tree):
    """The files of the commit and of its pinned gate; what Buck2 built before stays, so that the second build is short."""
    tree.mkdir(parents=True, exist_ok=True)
    for entry in tree.iterdir():
        if entry.name != "buck-out":
            shutil.rmtree(entry) if entry.is_dir() and not entry.is_symlink() else entry.unlink()
    unpack(root, commit, tree)
    pin = git(root, "rev-parse", commit + ":gate").decode().strip()
    unpack(root / "gate", pin, tree / "gate")


def client_of(tree):
    return os.environ.get("WHATSHIPS_BUCK2") or str(tree / "gate/tools/buck2")


def buck(tree, *words):
    done = subprocess.run([client_of(tree), *words], cwd=tree, capture_output=True, env={**os.environ, "GIT_DIR": "/nonexistent-for-buck2-identity"},
                          check=False)
    if done.returncode != 0:
        raise Stop("buck2 %s failed:\n%s" % (words[0], done.stderr.decode("utf-8", "replace")[-4000:]))
    return done.stdout.decode()


def outputs(tree, labels):
    """The first file that each label makes; nothing for a library that has only headers."""
    rows = [line.split(None, 1) for line in buck(tree, "build", *FLAGS, "--show-full-output", *labels).splitlines() if line.strip()]
    found = {row[0]: pathlib.Path(row[1].strip()) if len(row) == 2 else None for row in rows}
    missing = [label for label in labels if label not in found]
    if missing:
        raise Stop("buck2 did not name " + missing[0])
    return {label: path if path is not None and path.is_file() else None for label, path in found.items()}


def libraries(tree, query):
    lines = buck(tree, "uquery", *FLAGS[:2], "kind('cxx_library', %s)" % query).split()
    return sorted({line for line in lines if line.startswith("simple//")})


def apps_of(tree):
    lines = (tree / "tools/appbuild/apps.txt").read_text(encoding="utf-8").splitlines()
    labels = [line.strip() for line in lines if line.strip() and not line.strip().startswith("#")]
    return {label.split("//")[1].split("/")[1]: label for label in labels}


def systems_of(tree, app):
    """The systems of an application by name; one that is only planned has no folder yet and ships nothing."""
    with open(tree / "tools/evscopes.toml", "rb") as file:
        rows = [row for row in tomllib.load(file)["application"] if row["name"] == app]
    if not rows:
        raise Stop("tools/evscopes.toml has no application " + app)
    systems = [{"name": row.split("/")[-1], "root": row} if isinstance(row, str) else row for row in rows[0]["systems"]]
    return {system["name"]: system["root"] for system in systems if (tree / system["root"]).is_dir()}


def folder_digest(tree, label):
    """Every file of its folder, without tests, texts and the folders below that have a BUCK of their own."""
    folder = tree / label.removeprefix("simple//").split(":")[0]
    whole = hashlib.sha256()
    for place, below, names in os.walk(folder):
        here = pathlib.Path(place)
        below[:] = sorted(name for name in below if name != "tests" and not (here / name / "BUCK").is_file())
        for path in (here / name for name in sorted(names) if not name.endswith(".md")):
            content = hashlib.sha256(path.read_bytes()).hexdigest()
            whole.update(("%s %s\n" % (content, path.relative_to(folder).as_posix())).encode())
    return whole.hexdigest()


def rooms(program):
    """The bytes in memory of each writable part of an ELF file of 64 bits; what is not in the file (zeros) counts too."""
    if len(program) < 64 or program[:6] != b"\x7fELF\x02\x01":
        raise Stop("a program is not an ELF file of 64 bits")
    start, size, count = *struct.unpack_from("<Q", program, 32), *struct.unpack_from("<HH", program, 54)
    if size != 56 or start + size * count > len(program):
        raise Stop("the table of a program is cut off")
    heads = [struct.unpack_from("<IIQQQQQQ", program, start + size * index) for index in range(count)]
    found = [head[6] for head in heads if head[0] == LOAD and head[1] & WRITABLE]
    if not found:
        raise Stop("a program has no writable part")
    return found


def rows_of(tree, app, target):
    """The rows of one app: its program, its memory, each library once for every system that uses it, and once under - with its files.

    A constant in a header can change only the archives of others. So the row under - has the digest of the archive and of the folder.
    """
    everything = libraries(tree, "deps(%s)" % target)
    users = {name: libraries(tree, "deps(deps(%s) ^ simple//%s/...)" % (target, root)) for name, root in systems_of(tree, app).items()}
    made = outputs(tree, [target, *everything])
    if made[target] is None:
        raise Stop("buck2 made no file for " + target)
    program = made[target].read_bytes()
    folders = {label: folder_digest(tree, label) for label in [target, *everything]}
    archives = {label: hashlib.sha256(made[label].read_bytes()).hexdigest() if made[label] else folders[label] for label in everything}
    parts = [(name, label.removeprefix("simple//"), archives[label]) for name, labels in users.items() for label in labels]
    parts += [("-", label.removeprefix("simple//"), hashlib.sha256((archives[label] + folders[label]).encode()).hexdigest())
              for label in everything]
    parts.append(("-", target.removeprefix("simple//"), folders[target]))
    return ["app %s %s" % (app, hashlib.sha256(program).hexdigest()), *("room %d" % size for size in rooms(program)),
            *("part %s %s %s" % part for part in sorted(parts))]


def snapshot(root, commit, tree, path):
    lay(root, commit, tree)
    rows = [row for app, target in sorted(apps_of(tree).items()) for row in rows_of(tree, app, target)]
    path.write_text("\n".join(["ships 1 " + commit, *rows, "end", ""]), encoding="utf-8")
    return path


def compare(root, work, options):
    commits = [commit_of(root, options.base), commit_of(root, options.head)]
    tree = work / "tree"
    program = options.program
    try:
        files = [str(snapshot(root, commit, tree, work / name)) for commit, name in zip(commits, ("before", "after"))]
        if not program:
            built = outputs(tree, [COMPARE])[COMPARE]
            if built is None:
                raise Stop("buck2 made no file for " + COMPARE)
            program = str(built)
    finally:
        if tree.is_dir() and pathlib.Path(client_of(tree)).is_file():
            subprocess.run([client_of(tree), "kill"], cwd=tree, capture_output=True, check=False)
    return subprocess.run([program, *files, *(["--memory"] if options.memory else [])], check=False).returncode


def main(arguments):
    parser = argparse.ArgumentParser(prog="whatships.py", description="Which programs and systems differ between two commits.")
    parser.add_argument("--memory", action="store_true", help="static memory before and after, against the limit of the app")
    parser.add_argument("--work", help="a folder with room for one build (default: a new one that is deleted at the end)")
    parser.add_argument("--root", default=".", help="the checkout to read (default: .)")
    parser.add_argument("--program", help="a whatships-compare that is built already")
    parser.add_argument("base")
    parser.add_argument("head")
    options = parser.parse_args(arguments)
    root = pathlib.Path(options.root).resolve()
    try:
        if options.work:
            pathlib.Path(options.work).mkdir(parents=True, exist_ok=True)
            return compare(root, pathlib.Path(options.work).resolve(), options)
        with tempfile.TemporaryDirectory(prefix="whatships-") as work:
            return compare(root, pathlib.Path(work).resolve(), options)
    except (Stop, OSError) as stop:
        print("whatships: %s" % stop, file=sys.stderr)
        return STOPPED


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
