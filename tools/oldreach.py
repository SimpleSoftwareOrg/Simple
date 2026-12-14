"""oldreach: no target outside the old side reaches old code, except the listed ones (plan/wave5/port.md section 9).

The old side is everything under OLD_ROOTS. A target reaches old code when one of its labels (`deps`,
`exported_deps`, `module`) names a target there, or a target that reaches old code. Every BUCK file of the tree is
read (Starlark as Python's `ast`, literal lists and lists assigned earlier in the file only).

The allow list, ALLOW_FILE, has one entry a line: `<label pattern> <step> <reason>`. The pattern is an fnmatch
pattern over `//<package>:<name>`; the step names the phase 6 task that deletes it (T695a to T699b). Every target
that reaches old code must match an entry, and every entry must match at least one target that reaches old code, so
the list shrinks with the deletions and cannot rot.

Exit 0: no finding. Exit 1: findings, one a line. Exit 2: a BUCK file or the allow list this tool cannot read.
"""

import argparse
import ast
import fnmatch
import os
import re
import sys

OLD_ROOTS = ("systems/club", "tools/parity/old", "tools/dump/old", "tools/bench/phase3")
ALLOW_FILE = "tools/parity/oldreach.txt"
SKIPPED_DIRECTORIES = {".git", "buck-out", "gate", "node_modules"}
LABEL_KEYS = ("deps", "exported_deps", "module")
STEP = re.compile(r"T69[5-9][ab]")
LABEL = re.compile(r"(?:simple)?//([a-z0-9_]+(?:/[a-z0-9_]+)*)(?::([\w.+-]+))?")


class InputError(Exception):
    pass


def is_old(package):
    return any(package == root or package.startswith(root + "/") for root in OLD_ROOTS)


def list_value(node, constants, where):
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        return list_value(node.left, constants, where) + list_value(node.right, constants, where)
    if isinstance(node, ast.Name) and node.id in constants:
        return constants[node.id]
    if isinstance(node, ast.List) and all(isinstance(item, ast.Constant) and isinstance(item.value, str)
                                          for item in node.elts):
        return [item.value for item in node.elts]
    if isinstance(node, ast.Constant) and isinstance(node.value, str):
        return [node.value]
    raise InputError(f"{where}: a label list this tool cannot read")


def full_label(label, package, where):
    if label.startswith(":"):
        return f"//{package}{label}"
    if label.startswith(("gate//", "root//", "toolchains//", "prelude//")):
        return None
    match = LABEL.fullmatch(label)
    if match is None:
        raise InputError(f"{where}: label '{label}' not understood")
    return f"//{match.group(1)}:{match.group(2) or match.group(1).rsplit('/', 1)[-1]}"


def targets_of(root, package):
    path = os.path.join(package, "BUCK") if package else "BUCK"
    with open(os.path.join(root, path), encoding="utf-8") as handle:
        text = handle.read()
    try:
        module = ast.parse(text, filename=path)
    except SyntaxError as error:
        raise InputError(f"{path}:{error.lineno}: does not parse as Starlark") from error
    constants, found = {}, {}
    for statement in module.body:
        where = f"{path}:{statement.lineno}"
        if isinstance(statement, ast.Assign) and len(statement.targets) == 1 and isinstance(statement.targets[0], ast.Name):
            try:
                constants[statement.targets[0].id] = list_value(statement.value, constants, where)
            except InputError:
                pass
            continue
        call = statement.value if isinstance(statement, ast.Expr) else None
        if not isinstance(call, ast.Call) or not isinstance(call.func, ast.Name) or call.func.id == "load":
            continue
        keywords = {keyword.arg: keyword.value for keyword in call.keywords if keyword.arg}
        name = keywords.get("name")
        if not isinstance(name, ast.Constant) or not isinstance(name.value, str):
            raise InputError(f"{where}: a rule call without a literal name")
        labels = [label for key in LABEL_KEYS if key in keywords for label in list_value(keywords[key], constants, where)]
        found[f"//{package}:{name.value}"] = [full for full in (full_label(label, package, where) for label in labels) if full]
    return found


def read_tree(root):
    targets = {}
    for directory, directories, files in os.walk(root):
        directories[:] = sorted(entry for entry in directories if entry not in SKIPPED_DIRECTORIES)
        if "BUCK" in files:
            package = os.path.relpath(directory, root).replace(os.sep, "/")
            targets.update(targets_of(root, "" if package == "." else package))
    return targets


def package_of(label):
    return label[2:].split(":")[0]


def reaching(targets):
    """Each target outside the old side that reaches old code, with the chain to the first old target found."""
    chains = {}

    def chain(label, seen):
        if is_old(package_of(label)):
            return [label]
        if label in chains:
            return chains[label]
        if label in seen or label not in targets:
            return None
        seen.add(label)
        for dependency in targets[label]:
            rest = chain(dependency, seen)
            if rest:
                chains[label] = [label] + rest
                return chains[label]
        chains[label] = None
        return None

    for label in targets:
        chain(label, set())
    return {label: path for label, path in chains.items() if path and not is_old(package_of(label))}


def read_allow(root):
    path = os.path.join(root, ALLOW_FILE)
    if not os.path.exists(path):
        return []
    entries = []
    with open(path, encoding="utf-8") as handle:
        for number, line in enumerate(handle, 1):
            text = line.rstrip("\n")
            if not text.strip() or text.startswith("#"):
                continue
            words = text.split(None, 2)
            if len(words) < 3 or not words[0].startswith("//") or ":" not in words[0] or not STEP.fullmatch(words[1]):
                raise InputError(f"{ALLOW_FILE}:{number}: want '<//package:name pattern> <T695a..T699b> <reason>'")
            entries.append((number, words[0], words[1]))
    return entries


def findings(targets, entries):
    reached = reaching(targets)
    used = {number: 0 for number, _, _ in entries}
    out = []
    for label in sorted(reached):
        matches = [number for number, pattern, _ in entries if fnmatch.fnmatchcase(label, pattern)]
        for number in matches:
            used[number] += 1
        if not matches:
            out.append(f"old-reach {label}: reaches old code through {' -> '.join(reached[label][1:])}")
    for number, pattern, step in entries:
        if used[number] == 0:
            out.append(f"stale-allow {ALLOW_FILE}:{number}: '{pattern}' ({step}) matches no target that reaches "
                       f"old code; remove the entry")
    return out, len(reached)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--root", default=".")
    arguments = parser.parse_args(argv)
    try:
        targets = read_tree(arguments.root)
        entries = read_allow(arguments.root)
    except (InputError, OSError, UnicodeDecodeError) as error:
        print(f"oldreach: {error}", file=sys.stderr)
        return 2
    out, reached = findings(targets, entries)
    for line in out:
        print(line)
    print(f"oldreach: {len(targets)} targets checked; {reached} outside the old side reach old code, "
          f"{len(entries)} allow entries; {len(out)} findings")
    return 1 if out else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
