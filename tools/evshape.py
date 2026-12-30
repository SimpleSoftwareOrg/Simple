#!/usr/bin/env python3
"""The shape of the boundary between a program and an application that it loads as one file (lib/drv/rootapp/README.md).

From root_config on it follows every field, pointer, parameter and result through the headers that both sides include, so the list of
what both sides read is never kept by hand. `write` writes lib/drv/rootapp/rootapp_shape.h: a number over the text of all these
declarations (it sees two swapped fields and a changed parameter) and a fold of their sizes (it sees another compiler or another width).

check: exit 0 when the file is the one that `write` would write, 1 when it is not, 2 when a header cannot be understood.
"""

import argparse
import collections
import hashlib
import os
import re
import sys

START_HEADER = "lib/drv/root/root.h"
START_TYPE = "root_config"
SHAPE_FILE = "lib/drv/rootapp/rootapp_shape.h"
BASIC = {"void", "char", "bool", "int", "unsigned", "signed", "long", "short", "float", "double", "size_t", "ssize_t", "ptrdiff_t", "uintptr_t",
         "intptr_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t"}
SKIPPED = {"const", "volatile", "restrict", "struct", "enum", "static", "_Alignas", "warn_unused_result", "__attribute__"}
# What an application only holds and hands back. Each has to be without a declaration in the headers above, or this check is red.
TOKENS = {"root_memory": "root_page_facts names it; no header of the boundary says what is in it",
          "root_crew": "a driver table names it, and an application that brings drivers is refused",
          "root_wiring": "a driver table names it, and an application that brings drivers is refused",
          "root_wish": "a driver table names it, and an application that brings drivers is refused"}
COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
DIRECTIVE = re.compile(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", re.M)
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', re.M)
PIECE = re.compile(r'[A-Za-z_]\w*|\d\w*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|<<|>>|[^\s\w]')
NAME = re.compile(r"[A-Za-z_]\w*\Z")

Declared = collections.namedtuple("Declared", "kind name tag words place")


class ShapeError(Exception):
    pass


def read(root, path):
    try:
        with open(os.path.join(root, path), encoding="utf-8") as file:
            return file.read()
    except OSError as error:
        raise ShapeError(f"{path}: {error.strerror}") from error


def headers(root):
    found, waiting = {}, [START_HEADER]
    while waiting:
        path = waiting.pop()
        if path in found:
            continue
        text = COMMENT.sub(" ", read(root, path))
        found[path] = DIRECTIVE.sub(" ", text)
        waiting.extend(INCLUDE.findall(text))
    return found


def statements(text):
    words, row, depth = PIECE.findall(text), [], 0
    for word in words:
        depth += (word in "({[") - (word in ")}]")
        if word == ";" and depth == 0:
            yield row
            row = []
            continue
        row.append(word)
        if word == "}" and depth == 0 and row[0] in ("static", "extern") and "=" not in row:
            row = []


def body(row):
    return row[row.index("{") + 1:len(row) - 1 - row[::-1].index("}")] if "{" in row else []


def named(row, path):
    """What one statement declares: nothing, or one type."""
    if row[:1] == ["typedef"]:
        rest = row[1:]
        if rest[0] in ("struct", "union", "enum") and "{" in rest:
            tag = rest[1] if rest[1] != "{" else ""
            return Declared(rest[0], rest[-1], tag, body(rest), path)
        if rest[0] == "struct" and len(rest) == 3:
            return Declared("alias", rest[2], rest[1], rest, path) if rest[1] != rest[2] else None
        pointer = next((at for at in range(len(rest) - 2) if rest[at:at + 2] == ["(", "*"]), None)
        name = rest[pointer + 2] if pointer is not None else rest[-1]
        if not NAME.match(name):
            raise ShapeError(f"{path}: this typedef has no name that can be read: {' '.join(row)[:120]}")
        return Declared("function" if pointer is not None else "alias", name, "", [word for word in rest if word != name], path)
    if row[:1] in (["struct"], ["union"]) and len(row) > 3 and row[2] == "{" and row[-1] == "}":
        return Declared(row[0], row[1], row[1], body(row), path)
    return None


def declarations(root):
    types = {}
    for path, text in sorted(headers(root).items()):
        for row in statements(text):
            one = named(row, path)
            if one is None:
                continue
            for name in {one.name, one.tag if one.kind != "alias" else ""} - {""}:
                if name in types and types[name].words != one.words:
                    raise ShapeError(f"{path}: {name} is declared in {types[name].place}, too, and in other words")
                types[name] = one
    return types


def names_in(one):
    """The types that a declaration names. In a struct the last word before , ; [ or : is the field; in a parameter list the last word."""
    if one.kind == "enum":
        return []
    found, words = [], one.words + [";"]
    previous_type, depth = False, 0
    for at, word in enumerate(words):
        if word == "[":
            depth += 1
        elif word == "]":
            depth -= 1
        if depth or not NAME.match(word) or word in SKIPPED:
            if word in (";", ",", "(", "{", "}"):
                previous_type = False
            continue
        if previous_type or (at > 1 and words[at - 2:at] == ["(", "*"]):
            continue
        found.append(word)
        previous_type = True
    return found


def reachable(types):
    found, waiting, tokens = {}, [(START_TYPE, "the start")], set()
    while waiting:
        name, by = waiting.pop()
        if name in BASIC or name in found:
            continue
        one = types.get(name)
        if one is None:
            if name not in TOKENS:
                raise ShapeError(f"{by} names {name}, and no header of the boundary declares it")
            tokens.add(name)
            continue
        if one.name in found:
            continue
        found[one.name] = one
        waiting.extend((inner, one.name) for inner in names_in(one) + ([one.tag] if one.kind == "alias" and one.tag else []))
    for name in sorted(set(TOKENS) - tokens):
        raise ShapeError(f"{name} is in the list of what is only handed back, and nothing of the boundary names it without a declaration")
    return found


def shape(root):
    found = sorted(reachable(declarations(root)).items())
    rows = [f"{one.kind} {name}: {' '.join(one.words)}\n" for name, one in found]
    sized = [(name, f"struct {one.tag}" if one.kind == "struct" and one.tag else name) for name, one in found if one.kind in ("struct", "union")]
    text = int.from_bytes(hashlib.sha256("".join(rows).encode()).digest()[:4], "big") >> 1
    return rows, sized, text


def header(root):
    rows, sized, text = shape(root)
    lines = ["#ifndef LIB_DRV_ROOTAPP_ROOTAPP_SHAPE_H", "#define LIB_DRV_ROOTAPP_ROOTAPP_SHAPE_H", "", f'#include "{START_HEADER}"', "",
             "enum { ROOTAPP_FOLD = 131, ROOTAPP_PRIME = 1000003 };", "", "enum {", f"    ROOTAPP_TEXT = {text},"]
    before = f"{len(rows)}"
    for name, spelled in sized:
        here = f"ROOTAPP_AFTER_{name.upper()}"
        lines.append(f"    {here} = ({before} * ROOTAPP_FOLD + sizeof({spelled})) % ROOTAPP_PRIME,")
        before = here
    lines += [f"    ROOTAPP_SHAPE = {before}", "};", "", "#endif"]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(prog="evshape.py", description="The shape of the boundary of a loaded application.")
    parser.add_argument("--root", default=".")
    parser.add_argument("command", choices=("check", "write", "list"))
    options = parser.parse_args()
    if not any(os.path.exists(os.path.join(options.root, path)) for path in (START_HEADER, SHAPE_FILE)):
        print("evshape: no application is loaded from a file here; nothing checked")
        return 0
    try:
        if options.command == "list":
            sys.stdout.write("".join(shape(options.root)[0]))
            return 0
        wanted = header(options.root)
        if options.command == "write":
            with open(os.path.join(options.root, SHAPE_FILE), "w", encoding="utf-8") as file:
                file.write(wanted)
            return 0
        given = read(options.root, SHAPE_FILE)
    except ShapeError as error:
        print(f"evshape: {error}", file=sys.stderr)
        return 2
    if given != wanted:
        print(f"shape {SHAPE_FILE}:1: what an application in a file and its program both read has changed; run python3 -I -B tools/evshape.py write")
        return 1
    print(f"evshape check: {wanted.count('sizeof(')} structs that both sides read, reached from {START_TYPE}; the file is current")
    return 0


if __name__ == "__main__":
    sys.exit(main())
