"""Writes rulesteps_gate.c, the flags that the rules of the gate give to every compile and link, into the folder of this script.

    python3 -I -B rulesteps_gate.py GATE
    python3 -I -B rulesteps_gate.py GATE --check

With --check nothing is written: the exit code is 1 and the lines that differ are printed when the file here is not what GATE gives.
Only constants are read, no rule is run. Run it again when the pin of the gate moves; a changed file is a changed flag."""
import ast
import difflib
import hashlib
import os
import sys

MODES = [("toolchains//:release", "BUILDGRAPH_RELEASE"), ("toolchains//:san", "BUILDGRAPH_SANITIZER"), ("toolchains//:fuzz", "BUILDGRAPH_FUZZ")]
NAMES = ["_SAN", "_FUZZ", "_STATIC_UNWIND", "_SEALED", "_COMPILE_BY_MODE", "_LINK_BY_MODE"]


def constants(path):
    found = {}
    with open(path, encoding="utf-8") as file:
        tree = ast.parse(file.read())
    for node in tree.body:
        if isinstance(node, ast.Assign) and node.targets[0].id in NAMES:
            found[node.targets[0].id] = eval(compile(ast.Expression(node.value), path, "eval"), {"__builtins__": {}}, dict(found))
    missing = [name for name in NAMES if name not in found]
    if missing:
        sys.exit("not found in the rules: " + " ".join(missing))
    return found


def rows(found):
    for key, mode in MODES:
        for flag in found["_COMPILE_BY_MODE"][key] + found["_SEALED"]:
            yield mode, "RULESTEPS_COMPILE", flag
        for flag in found["_LINK_BY_MODE"][key]:
            yield mode, "RULESTEPS_LINK", flag


def compare(path, text):
    with open(path, encoding="utf-8") as file:
        here = file.read()
    for line in difflib.unified_diff(here.splitlines(), text.splitlines(), "here", "gate", lineterm="", n=0):
        print(line)
    return 0 if here == text else 1


def main():
    path = os.path.join(sys.argv[1], "rules", "c.bzl")
    lines = ['    {%s, %s, "%s"},\n' % (mode, kind, flag.replace("(...)=", '(...)="\n     "')) for mode, kind, flag in rows(constants(path))]
    head = '#include "lib/ds/rulesteps/tests/rulesteps_gate.h"\n\nconst rulesteps_gate_flag rulesteps_gate_flags[RULESTEPS_GATE_FLAGS] = {\n'
    text = head + "".join(lines) + "};\n"
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "rulesteps_gate.c")
    code = 0
    if sys.argv[2:] == ["--check"]:
        code = compare(out, text)
    else:
        with open(out, "w", encoding="utf-8") as file:
            file.write(text)
    print(len(lines), "flags from c.bzl with SHA-256", hashlib.sha256(open(path, "rb").read()).hexdigest())
    return code


if __name__ == "__main__":
    sys.exit(main())
