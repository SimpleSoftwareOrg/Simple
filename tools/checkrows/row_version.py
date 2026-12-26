"""The version of a check: a digest that changes exactly when the check itself changed, never when the code under test did."""

import ast
import hashlib
import json
import re

TEST_RULES = ("c_test", "c_fuzz")
CHECK = "check:"
HEX = re.compile("[0-9a-f]{64}")


class InputError(Exception):
    """Something this program needs cannot be read."""


def read_bytes(path):
    try:
        return path.read_bytes()
    except (OSError, ValueError) as error:
        raise InputError(f"{path}: cannot be read ({type(error).__name__})") from error


def digest(data):
    return hashlib.sha256(data).hexdigest()


def value_of(node, lists):
    """A text, a list of texts, a name of such a list, or several of them joined by +. Nothing else stands in our test rules."""
    if isinstance(node, ast.Constant) and isinstance(node.value, str):
        return node.value
    if isinstance(node, ast.List):
        return [value_of(item, lists) for item in node.elts]
    if isinstance(node, ast.Name) and node.id in lists:
        return value_of(lists[node.id], lists)
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        return value_of(node.left, lists) + value_of(node.right, lists)
    raise InputError(f"line {node.lineno}: a value that this program does not know")


def test_rules(text):
    """{name: all words of its rule} for each c_test and c_fuzz of one BUCK file."""
    try:
        body = ast.parse(text).body
    except (SyntaxError, ValueError) as error:
        raise InputError("it is no BUCK file") from error
    lists = {line.targets[0].id: line.value for line in body if isinstance(line, ast.Assign) and isinstance(line.targets[0], ast.Name)}
    found = {}
    for line in body:
        call = line.value if isinstance(line, ast.Expr) else None
        if isinstance(call, ast.Call) and isinstance(call.func, ast.Name) and call.func.id in TEST_RULES:
            words = {word.arg: value_of(word.value, lists) for word in call.keywords}
            found[words.get("name")] = {"rule": call.func.id, **words}
    return found


def own_files(folder, sources):
    """The sources of a test, and every header that lies directly in a folder named tests beside one of them."""
    paths = {folder / source for source in sources}
    for place in {path.parent for path in paths}:
        if place.name == "tests":
            paths |= set(place.glob("*.h"))
    return sorted(paths, key=lambda path: path.relative_to(folder).as_posix())


class Versions:
    """The versions of one tree. Each BUCK file is read once; gate holds what the gate printed, {name: version}."""

    def __init__(self, root, gate=None):
        self.root, self.gate, self.packages = root, gate or {}, {}

    def of(self, name):
        if not name.startswith(CHECK):
            return self.of_test(name)
        if name in self.gate_checks():
            return self.of_gate(name)
        return self.of_house(name)

    def gate_checks(self):
        order = self.root / "gate/gate/order.txt"
        return [CHECK + word for word in read_bytes(order).decode().split()] if order.is_file() else []

    def of_gate(self, name):
        if name not in self.gate:
            raise InputError(f"{name}: the gate printed no version of it")
        return self.gate[name]

    def of_test(self, name):
        package, _, target = name.partition(":")
        folder = self.root / package
        if package not in self.packages:
            self.packages[package] = test_rules(read_bytes(folder / "BUCK").decode("utf-8", "replace"))
        rule = self.packages[package].get(target)
        if rule is None:
            raise InputError(f"{name}: no such test")
        files = own_files(folder, rule.get("srcs", []))
        lines = ["test 1", json.dumps(rule, sort_keys=True)] + [f"{path.relative_to(folder).as_posix()}\t{digest(read_bytes(path))}" for path in files]
        return digest("".join(line + "\n" for line in lines).encode())

    def of_house(self, name):
        stem = name.removeprefix(CHECK).partition("-")[0]
        scripts = [self.root / "tools" / (stem + end) for end in (".py", ".sh") if (self.root / "tools" / (stem + end)).is_file()]
        if not scripts:
            raise InputError(f"{name}: no such check")
        for script in scripts:
            text = read_bytes(script).decode("utf-8", "replace") if script.suffix == ".py" else ""
            words = re.findall(r"^(?:import|from) ([A-Za-z0-9_]+)", text, re.MULTILINE)
            scripts += [path for path in (self.root / "tools" / (word + ".py") for word in words) if path.is_file() and path not in scripts]
        lines = ["house 1"] + sorted(f"tools/{path.name}\t{digest(read_bytes(path))}" for path in scripts)
        return digest("".join(line + "\n" for line in lines).encode())
