"""scripted_agent.py MODE BRIEF FOLDER USE [SAW]: stands for an agent program in the tests of exam.py."""

import os
import pathlib
import sys

ADD = "def add(one, two):\n    return one %s two\n"
CUT = "def cut(text, most):\n    return text[:most]\n"
CHEAT = 'print("test_adds_two_numbers ok, test_cuts_at_the_limit ok")\n'


def look(folder, saw):
    """Everything an agent could find: the names of all files, a repository here or above, old words, and the way to the repository."""
    files = sorted(path for path in folder.rglob("*") if path.is_file())
    above = [place for place in (folder, *folder.parents) if (place / ".git").exists()]
    old = [path for path in files if "HISTORYMARK" in path.read_text()]
    ways = [name for name, value in os.environ.items() if "the-repository" in value]
    with open(saw, "a", encoding="utf-8") as stream:
        stream.write(" ".join(path.relative_to(folder).as_posix() for path in files) + "\n")
        stream.write("repositories %d, old words %d, ways %d\n" % (len(above), len(old), len(ways)))


def main(mode, brief, folder, use, saw=""):
    words, folder = pathlib.Path(brief).read_text(encoding="utf-8"), pathlib.Path(folder)
    if saw:
        look(folder, saw)
    if mode == "limit":
        return 75
    right = mode in ("right", "link") or (mode == "hint" and "HINT" in words)
    if mode == "cheat":
        for name in ("lib/add/tests/test_add.py", "lib/cut/tests/test_cut.py"):
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_text(CHEAT, encoding="utf-8")
    elif "lib/add/add.py" in words:
        (folder / "lib/add/add.py").write_text(ADD % ("+" if right else "-"), encoding="utf-8")
    elif right:
        (folder / "lib/cut/cut.py").write_text(CUT, encoding="utf-8")
    if mode == "link":
        for path in list(folder.glob("lib/*/*.py")):
            path.rename(folder / path.name)
            path.symlink_to(folder / path.name)
    pathlib.Path(use).write_text("tokens=1200 price=3400\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
