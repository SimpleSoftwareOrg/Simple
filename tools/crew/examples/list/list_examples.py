"""list_examples.py ROOT: one line for each example of the checkout ROOT, for the brief of an agent.

Exit 0: printed. Exit 1: usage. Exit 2: no example, or a README without a first line; each such file is named and nothing is printed.
"""

import pathlib
import re
import sys

EXAMPLES = "tools/crew/examples"
FOLDER = re.compile(r"[0-9]{2}")
FIRST = re.compile(r"# (\S.*)")


def first_line(path):
    """The words of the title on the first line, or nothing."""
    if not path.is_file():
        return ""
    found = FIRST.fullmatch((path.read_text(encoding="utf-8", errors="replace").splitlines() or [""])[0].rstrip())
    return found.group(1) if found else ""


def folders_of(root):
    place = pathlib.Path(root, EXAMPLES)
    return sorted(folder.name for folder in place.iterdir() if FOLDER.fullmatch(folder.name) and folder.is_dir()) if place.is_dir() else []


def main(arguments, out, errors):
    if len(arguments) != 1:
        errors.write(__doc__)
        return 1
    lines = {name: first_line(pathlib.Path(arguments[0], EXAMPLES, name, "README.md")) for name in folders_of(arguments[0])}
    without = [name for name, line in lines.items() if not line]
    for name in without:
        errors.write("no first line: %s/%s/README.md\n" % (EXAMPLES, name))
    if without or not lines:
        errors.write("" if lines else "no example below %s/%s\n" % (arguments[0], EXAMPLES))
        return 2
    out.write("".join("%s/%s: %s\n" % (EXAMPLES, name, line) for name, line in lines.items()))
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    sys.exit(main(sys.argv[1:], sys.stdout, sys.stderr))
