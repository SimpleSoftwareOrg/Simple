"""Writes shgit_golden_tree.c, an invented version, a workspace and a newest version, and shgit_golden.c, command lines and what
git says about them, into the folder of this script. The repository is made in the folder that is named, and removed again.

    python3 -I -B shgit_golden.py FOLDER

git runs without its own configuration, with core.quotePath=false and --no-renames. One thing is taken away from its output: the
lines `index ...`, because their digests are SHA-1. Each whole patch is laid on the old tree with `git apply` and must give the new one."""
import os
import re
import shutil
import subprocess
import sys

LINES = "".join(f"row {number}\n" for number in range(1, 41))
LONG = "lib/a_folder_with_a_long_name/another_folder_with_a_long_name/a_file_with_a_long_name.c"
VERSION = {
    "a.txt": ("PLAIN", b"one\ntwo\nthree\n"),
    "bytes": ("PLAIN", b"a\0b"),
    "empty": ("PLAIN", b""),
    "gone/deep/one.c": ("PLAIN", b"int one;\n"),
    "gone/two.c": ("PLAIN", b"int two;\nint more;\n"),
    "lib-a/one.c": ("PLAIN", b"int one;\n"),
    "lib.c": ("PLAIN", b"int lib;\n"),
    "lib/one.c": ("PLAIN", b"int one;\nint two;\n"),
    LONG: ("PLAIN", b"int long_one;\n"),
    "name with space": ("PLAIN", b"space\n"),
    "no_end": ("PLAIN", b"first\nlast"),
    "rows": ("PLAIN", LINES.encode()),
    "run.sh": ("PLAIN", b"echo run\n"),
    "same": ("PLAIN", b"same\n"),
    "way": ("LINK", b"lib"),
    "\u0436.txt": ("PLAIN", b"one\n"),
}
WORK = dict(VERSION)
for name in ("gone/deep/one.c", "gone/two.c", "empty"):
    del WORK[name]
WORK.update({
    "a.txt": ("PLAIN", b"one\n2\nthree\nfour\n"),
    "bytes": ("PLAIN", b"a\0bcd"),
    "lib-a/one.c": ("PLAIN", b"int first;\n"),
    "lib.c": ("PLAIN", b"int library;\n"),
    "lib/one.c": ("PLAIN", b"int one;\n"),
    "lib/new.c": ("PLAIN", b"int new_one;\nint new_two;\n"),
    LONG: ("PLAIN", b"int long_two;\n"),
    "name with space": ("PLAIN", b"more space\n"),
    "new_empty": ("PLAIN", b""),
    "new_bytes": ("PLAIN", b"\0"),
    "new_tool": ("EXECUTABLE", b"echo tool\n"),
    "no_end": ("PLAIN", b"first\nlast\n"),
    "rows": ("PLAIN", LINES.replace("row 3\n", "row three\n").replace("row 30\n", "").encode()),
    "run.sh": ("EXECUTABLE", b"echo run\n"),
    "tab\there": ("PLAIN", b"tab\n"),
    "way": ("PLAIN", b"no link\n"),
    "\u0436.txt": ("PLAIN", b"two\n"),
})
LATEST = dict(VERSION)
LATEST.update({"a.txt": ("PLAIN", b"zero\none\ntwo\nthree\n"), "landed.c": ("PLAIN", b"int landed;\n"), "lib.c": ("PLAIN", b"int library;\n")})
MANY = {f"many/f{number:02d}": ("PLAIN", b"") for number in range(3)}
WIDE = {"w/big": ("PLAIN", b"x\n" * 120), "w/little": ("PLAIN", b"y\n"), "w/both": ("PLAIN", b"z\n" * 60)}
WIDE_WORK = {"w/big": ("PLAIN", b""), "w/little": ("PLAIN", b"y\ny\n"), "w/both": ("PLAIN", b"q\n" * 50)}
VERSION.update(WIDE)
WORK.update(WIDE_WORK)
LATEST.update(WIDE)
TREES = {"version": VERSION, "work": WORK, "latest": LATEST}
MODES = {"PLAIN": "100644", "EXECUTABLE": "100755", "LINK": "120000"}
COMMANDS = r"""
git diff
git -C . diff a.txt
git -C /tree diff --stat a.txt
git diff a.txt
git diff -- a.txt
git diff ./a.txt /tree/lib.c
git diff lib
git diff lib/
git diff -- lib/one.c lib.c lib
git diff gone
git diff gone/two.c
git diff -- nothing_here
git diff same
git diff bytes
git diff new_bytes
git diff new_empty
git diff empty
git diff new_tool
git diff run.sh
git diff no_end
git diff way
git diff rows
git diff name with space
git diff --stat
git diff --stat lib
git diff --stat run.sh
git diff --stat w
git diff --stat w/little w/big
git diff --stat w/both a.txt
git diff --stat bytes new_bytes
git diff --stat bytes
git diff --stat new_empty
git diff --stat way
git diff --stat same
git diff lib --stat
git diff --name-only
git diff --name-only lib gone
git diff --name-status
git diff --name-status way run.sh
git diff latest
git diff latest a.txt
git diff latest -- a.txt lib.c
git diff --stat latest
git diff --name-only latest
git diff latest --name-status
"""
WITH_BLANKS = {"git diff name with space": ["git", "diff", "name with space"]}


def git(folder, *words, data=None):
    environment = {"PATH": os.environ["PATH"], "HOME": folder, "GIT_CONFIG_NOSYSTEM": "1", "GIT_CONFIG_GLOBAL": "/dev/null", "LC_ALL": "C",
                   "GIT_AUTHOR_NAME": "a", "GIT_AUTHOR_EMAIL": "a", "GIT_COMMITTER_NAME": "a", "GIT_COMMITTER_EMAIL": "a",
                   "GIT_AUTHOR_DATE": "1700000000 +0000", "GIT_COMMITTER_DATE": "1700000000 +0000"}
    command = ["git", "-c", "core.quotePath=false", "-c", "init.defaultBranch=main", *words]
    done = subprocess.run(command, cwd=folder, env=environment, input=data, capture_output=True, check=False)
    if done.returncode:
        raise SystemExit(f"{words}: {done.stderr.decode()}")
    return done.stdout


def store(folder, name, tree):
    git(folder, "read-tree", "--empty")
    rows = b""
    for path, (mode, content) in tree.items():
        digest = git(folder, "hash-object", "-w", "--stdin", data=content).decode().strip()
        rows += f"{MODES[mode]} {digest}\t".encode() + path.encode() + b"\0"
    git(folder, "update-index", "-z", "--index-info", data=rows)
    git(folder, "tag", "--force", name, git(folder, "write-tree").decode().strip())


def words_of(command):
    return WITH_BLANKS.get(command, command.split(" "))


def without_digests(text):
    return re.sub(rb"(?m)^index [0-9a-f]+\.\.[0-9a-f]+(?: \d+)?\n", b"", text)


def run(folder, command):
    """Only words that change nothing in the order of the output go to git; the rest is said with two trees."""
    words = words_of(command)
    words = words[words.index("diff") + 1:]
    base = "latest" if "latest" in words else "version"
    options = [word for word in words if word in ("--stat", "--name-only", "--name-status")]
    paths = [word for word in words if word not in ("latest", "HEAD", "--", "--cached", "--staged") + tuple(options)]
    paths = [path.replace("/tree/", "") for path in paths]
    return without_digests(git(folder, "--literal-pathspecs", "diff", "--no-renames", "--no-color", *options, base, "work", "--", *paths))


def check_patch(folder, base):
    """The patch without the files that it cannot carry (bytes) gives the new tree."""
    parts = re.split(rb"(?m)^(?=diff --git )", run(folder, "git diff" if base == "version" else "git diff latest"))
    patch = b"".join(part for part in parts if b"\nBinary files " not in part)
    git(folder, "read-tree", base)
    git(folder, "apply", "--cached", "-", data=patch)
    left = git(folder, "diff-index", "--cached", "--name-only", "work").decode().split()
    if left != ["bytes", "new_bytes"]:
        raise SystemExit(f"the patch on {base} leaves {left}")


def text_of(data):
    out = ""
    for byte in data:
        sign = chr(byte)
        out += {"\n": "\\n", "\t": "\\t", '"': '\\"', "\\": "\\\\"}.get(sign) or (sign if 32 <= byte < 127 and sign != "?" else f"\\{byte:03o}")
    pieces = [""]
    for token in re.findall(r"\\[0-7]{3}|\\.|[^\\]", out):
        if len(pieces[-1]) + len(token) > 120:
            pieces.append("")
        pieces[-1] += token
    return "\n        ".join(f'"{piece}"' for piece in pieces)


def write(path, text):
    with open(path, "w", encoding="ascii", newline="\n") as stream:
        stream.write(text)


def main(folder):
    here = os.path.dirname(os.path.abspath(__file__))
    folder = os.path.join(os.path.abspath(folder), "shgit_golden_made")
    os.mkdir(folder)
    try:
        git(folder, "init", "--quiet", "--template=")
        for name, tree in TREES.items():
            store(folder, name, tree)
        for base in ("version", "latest"):
            check_patch(folder, base)
        rows = [(command, words_of(command), run(folder, command)) for command in COMMANDS.strip().split("\n")]
    finally:
        shutil.rmtree(folder)
    names = sorted(set().union(*TREES.values()), key=str.encode)
    text = '#include "lib/ds/shgit/tests/shgit_golden.h"\n\nconst shgit_golden_file shgit_golden_files[] = {\n'
    for name in names:
        sides = []
        for tree in TREES.values():
            mode, content = tree.get(name, ("GONE", b""))
            sides.append(f"{{TREEROWS_{mode}, {len(content)}, {text_of(content)}}}")
        text += f"    {{{text_of(name.encode())},\n     {{" + ",\n      ".join(sides) + "}},\n"
    text += "};\n\nconst size_t shgit_golden_file_count = sizeof shgit_golden_files / sizeof shgit_golden_files[0];\n"
    write(os.path.join(here, "shgit_golden_tree.c"), text)
    text = '#include "lib/ds/shgit/tests/shgit_golden.h"\n\nconst shgit_golden_row shgit_golden_rows[] = {\n'
    for _, words, output in rows:
        text += f"    {{{text_of('|'.join(words).encode())},\n        {text_of(output)}}},\n"
    write(os.path.join(here, "shgit_golden.c"), text + "};\n\nconst size_t shgit_golden_row_count = sizeof shgit_golden_rows / sizeof shgit_golden_rows[0];\n")
    print(f"{len(names)} files, {len(rows)} rows, both patches applied")


if __name__ == "__main__":
    main(sys.argv[1])
