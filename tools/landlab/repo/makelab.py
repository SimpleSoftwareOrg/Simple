"""makelab.py FOLDER NUMBER: makes FOLDER/lab.git, a small repository with planted faults, and FOLDER/expected.tsv, the end of each change.

FOLDER is empty or not there yet. NUMBER is 0 to 4,294,967,295. The same number and the same checkout of Simple give the same commit ids.
Exit 0: made. Exit 2: wrong call, FOLDER is not empty, or a file of this checkout is missing; then one line on standard error.
"""

import os
import pathlib
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import lab_changes
import lab_code

SIMPLE = pathlib.Path(__file__).resolve().parents[3]
PEOPLE = "lab <lab@example.invalid> %d +0000"
START = 1700000000
COPIED = (".buckconfig", ".buckroot", ".github/ci/local.buckconfig", ".github/ci/quarantine.txt", ".github/ci/results.sh", "gate/.buckconfig",
          "gate/.buckroot", "gate/LICENSE-APACHE", "gate/LICENSE-MIT", "gate/gate/rigor_lib/BUCK", "gate/gate/rigor_lib/bin2c.py",
          "gate/gate/rigor_lib/cscan.py", "gate/gate/rigor_lib/facts_modes.py", "gate/gate/rigor_lib/po2c.py",
          "gate/gate/rigor_lib/structure_scan.py", "gate/tools/buck2", "gate/tools/buck2.version")
FOLDERS = ("gate/ctest", "gate/rules", "gate/toolchains")


class Refused(Exception):
    """One line for the person who called."""


def copied(simple):
    """The rules of the gate and what a build needs, from this checkout: path and (is it a program, bytes)."""
    names = list(COPIED)
    for folder in FOLDERS:
        found = [path for path in (simple / folder).rglob("*") if path.is_file() and "__pycache__" not in path.parts]
        if not found:
            raise Refused("%s is empty: is the gate checked out?" % folder)
        names += [path.relative_to(simple).as_posix() for path in found]
    try:
        return {name: (os.access(simple / name, os.X_OK), (simple / name).read_bytes()) for name in names}
    except OSError as error:
        raise Refused("%s cannot be read" % os.path.relpath(error.filename, simple)) from error


def data(content):
    return b"data %d\n%s\n" % (len(content), content)


def commit(branch, moment, message, files, after=None):
    """One commit in the form of git fast-import. A file is (program, bytes), or None when it goes away."""
    people = (PEOPLE % moment).encode()
    head = b"commit refs/heads/%s\nmark :%d\nauthor %s\ncommitter %s\n%s" % (branch.encode(), moment - START + 1, people, people, data(message.encode()))
    rows = [b"from %s\n" % after] if after else []
    for name in sorted(files):
        if files[name] is None:
            rows.append(b"D %s\n" % name.encode())
        else:
            program, content = files[name]
            rows.append(b"M %s inline %s\n%s" % (b"100755" if program else b"100644", name.encode(), data(content)))
    return head + b"".join(rows) + b"\n"


def stream(number, simple):
    """The whole repository, and the lines of the table."""
    lab = lab_code.Lab(number)
    state = {**copied(simple), **{name: (False, text.encode()) for name, text in lab.files().items()}}
    parts, table = [commit("latest", START, "The good state of project %d\n" % number, state)], []
    for place, change in enumerate(lab_changes.all_of(lab), 1):
        files = {name: None if text is None else (False, text.encode()) for name, text in change.files.items()}
        message = "%s: %s\n%s" % (change.name, change.words, change.message)
        parts.append(commit("change/" + change.name, START + place, message, files, b":1"))
        if change.end:
            table.append("%s\t%s\t%s\n" % (change.name, change.end, change.named))
    return b"".join(parts) + b"done\n", "".join(table)


def git(*words, given=b""):
    kept = {"PATH": os.environ.get("PATH", "/usr/bin:/bin"), "LC_ALL": "C", "GIT_CONFIG_NOSYSTEM": "1", "GIT_CONFIG_GLOBAL": "/dev/null"}
    done = subprocess.run(["git", *words], input=given, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=kept, check=False)
    if done.returncode != 0:
        raise Refused("git: %s" % done.stderr.decode("utf-8", "replace").strip()[-300:])


def make(folder, number, simple=SIMPLE):
    folder = pathlib.Path(folder)
    if folder.exists() and (not folder.is_dir() or any(folder.iterdir())):
        raise Refused("%s is not an empty folder" % folder)
    given, table = stream(number, simple)
    folder.mkdir(parents=True, exist_ok=True)
    home = str(folder / "lab.git")
    git("init", "-q", "--bare", "--template=", "--object-format=sha1", "--initial-branch=latest", home)
    git("--git-dir=" + home, "fast-import", "--quiet", "--done", given=given)
    (folder / "expected.tsv").write_text(table, "utf-8")


def main(words):
    if len(words) != 2 or not words[1].isascii() or not words[1].isdigit() or int(words[1]) > 0xFFFFFFFF:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        make(words[0], int(words[1]))
    except (Refused, OSError) as error:
        print("makelab: %s" % error, file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
