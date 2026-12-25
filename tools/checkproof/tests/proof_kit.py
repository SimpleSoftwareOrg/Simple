"""A small made-up repository with three planted faults, and a made-up check for it."""

import os
import subprocess

ENV = {"PATH": os.environ["PATH"], "GIT_CONFIG_GLOBAL": "/dev/null", "GIT_CONFIG_NOSYSTEM": "1"}
ENV |= {f"GIT_{who}_{what}": value for who in ("AUTHOR", "COMMITTER") for what, value in (("NAME", "test"), ("EMAIL", "test"), ("DATE", "@1767225600 +0000"))}
KEY = "ab" * 32
# It reads three files of the tree and prints one block of tools/checkrows between other lines. It always ends with exit code 1.
CHECK = (
    "version=%064d; key=-; found=0; said=green; "
    'if grep -qs broken build.txt; then said="did not build"; elif grep -qsx WORD one.txt two.txt; then said=red; key=KEY; found=1; fi; '
    "printf 'question\\nsome noise\\ncheck\\t%%s\\t%%s\\t%%s\\t-\\t-\\t1\\t%%s\\t%%s\\ttrial\\nend\\t1\\tnot complete\\n' "
    '"$CHECKPROOF_CHECK" "$version" "$key" "$found" "$said"; exit 1'
) % 7
# one.txt, two.txt, build.txt of the commits 0 to 6, oldest first.
STATES = (
    ("fine", "fine", "good"),
    ("one", "fine", "good"),
    ("fine", "fine", "good"),
    ("fine", "two", "good"),
    ("fine", "fine", "good"),
    ("fine", "fine", "broken"),
    ("fine", "fine", "good, at last"),
)


def check(word):
    """The command of a check that is red when one.txt or two.txt holds this word."""
    return CHECK.replace("WORD", word).replace("KEY", KEY)


def git(root, *words):
    return subprocess.run(["git", "-C", str(root), *words], env=ENV, check=True, capture_output=True, text=True).stdout.strip()


def planted(root):
    """The ids of the seven commits. Commit 2 repairs fault one and brings tests/one.txt; 4 repairs fault two; 6 builds again."""
    root.mkdir(parents=True)
    git(root, "init", "-q", "-b", "main")
    names = []
    for number, words in enumerate(STATES):
        for name, word in zip(("one.txt", "two.txt", "build.txt"), words):
            (root / name).write_text(word + "\n")
        if number == 2:
            (root / "tests").mkdir()
            (root / "tests/one.txt").write_text("the test\n")
        git(root, "add", "-A")
        git(root, "commit", "-q", "-m", f"commit {number}")
        names.append(git(root, "rev-parse", "HEAD"))
    return names
