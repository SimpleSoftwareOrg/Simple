"""What the package files of a tree say about its build. They are only read, as text: nothing of the tree is started here.

A file whose form is not on the list raises Unknown: nobody can say what it does, so its tree is never green.
"""

import ast
import re

PLAIN = re.compile(r"[ -\[\]-~\n]*")


class Unknown(Exception):
    """This is not written in a form that is known here."""


# ---- package files


class Package:
    """A package file: a load from the file of the rules, lists and words that get a name, and calls of the listed rules, each a statement of its own.
    `rules` is {rule: its attributes}, `calls` are the calls as (rule, {attribute: value})."""

    def __init__(self, text, source, rules):
        self.source, self.rules, self.loaded, self.values, self.calls = source, rules, set(), {}, []
        if not PLAIN.fullmatch(text):
            raise Unknown("it holds signs that are not on the list")
        try:
            for part in ast.parse(text).body:
                self.line = part.lineno
                self.statement(part)
        except (SyntaxError, ValueError, RecursionError, MemoryError) as error:
            raise Unknown(f"it cannot be read: {type(error).__name__}") from error

    def unlisted(self, what):
        return Unknown(f"line {self.line}: {what} is not on the list")

    def statement(self, part):
        if isinstance(part, ast.Assign):
            self.assign(part)
        elif isinstance(part, ast.Expr) and isinstance(part.value, ast.Call) and isinstance(part.value.func, ast.Name):
            self.call(part.value.func.id, part.value)
        else:
            raise self.unlisted(type(part).__name__)

    def assign(self, part):
        name = part.targets[0].id if len(part.targets) == 1 and isinstance(part.targets[0], ast.Name) else ""
        if not name or name in self.values or name in {*self.rules, "load", "glob"}:
            raise self.unlisted(f"this meaning of {name or 'a name'}")
        self.values[name] = self.value(part.value)

    def call(self, name, call):
        if name == "load":
            words = [self.value(word) for word in call.args]
            if call.keywords or words[:1] != [self.source] or not all(isinstance(word, str) and word in self.rules for word in words[1:]):
                raise self.unlisted("what it loads")
            self.loaded.update(words[1:])
            return
        if name not in self.loaded:
            raise self.unlisted(name)
        for given in call.keywords:
            if given.arg not in self.rules[name]:
                raise self.unlisted(f"{given.arg or 'an open list'} of {name}")
        if call.args:
            raise self.unlisted(f"a value without a name in {name}")
        self.calls.append((name, {given.arg: self.value(given.value) for given in call.keywords}))

    def value(self, part):
        """A word, a number, a list, a name from above, `glob` of words, and sums of these."""
        if isinstance(part, ast.Constant) and type(part.value) in (str, int, bool):
            return part.value
        if isinstance(part, ast.List):
            return [self.value(word) for word in part.elts]
        if isinstance(part, ast.Name) and part.id in self.values:
            return self.values[part.id]
        if isinstance(part, ast.BinOp) and isinstance(part.op, ast.Add):
            left, right = self.value(part.left), self.value(part.right)
            if type(left) is type(right) and isinstance(left, (list, str)):
                return left + right
        if isinstance(part, ast.Call) and isinstance(part.func, ast.Name) and part.func.id == "glob" and len(part.args) == 1 and not part.keywords:
            words = self.value(part.args[0])
            if isinstance(words, list) and all(isinstance(word, str) for word in words):
                return [f"glob {word}" for word in words]
        raise self.unlisted(part.id if isinstance(part, ast.Name) else type(part).__name__)
