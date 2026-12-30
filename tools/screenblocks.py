#!/usr/bin/env python3
"""Writes the built-in documents of the club's pages into one file, from one source file for each block and page.

    tools/screenblocks.py [--root DIR] write
    tools/screenblocks.py [--root DIR] check

Read, written by hand: apps/club/face/blocks/<name>.json, apps/club/face/standard/<page>.json, and gone.json beside them when a block
was renamed or removed. Written: the lock with its held copy, and the texts (apps/club/face/README.md, "One source file").
Exit 0: done, or nothing differs. Exit 1: `check` found files that `write` would change, one line each. Exit 2: a source file or the
lock that cannot be used; nothing is written.

Whether a document fits the program is not decided here: lib/view/screenfile reads it, the same reader for a built-in, a stored and a
tried one, and the test clubd_screens_test reads every line of the texts. A number that stands in the lock of origin/main never moves,
whatever a merge or a rebase made of the file here.
"""

import argparse
import json
import os
import re
import subprocess
import sys

BLOCKS = "apps/club/face/blocks"
PAGES = "apps/club/face/standard"
GONE = "apps/club/face/gone.json"
LOCK = "apps/club/face/screens.list"
HELD = "apps/club/face/tests/screens.list.held"
TEXTS = "apps/club/face/screens.texts"
PLACES = "apps/club/screens/clubd_screens_places.h"
SHARED_FAMILY = "screens"
MARKS = ("<<<<<<< ", "||||||| ", ">>>>>>> ")
WAY_OUT = f"take the lock of main, then run write again (git checkout origin/main -- {LOCK} {HELD})"
KINDS = ("block", "page", "setting", "source")
DOCUMENT_BYTES = 32768
NAME = re.compile(r"[a-z][a-z0-9_]{0,23}")
READ = re.compile(r"[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)*")
BLOCK_KEYS = {"name": str, "family": str, "sources": list, "settings": list}
PAGE_KEYS = {"name": str, "family": str, "blocks": list}
OF_THE_TOOL = {"block": ("family", "weight", "pages", "needs_place"), "page": ("family",), "join": ("header", "fill", "table")}
PLACES_HEAD = """#ifndef APPS_CLUB_SCREENS_CLUBD_SCREENS_PLACES_H
#define APPS_CLUB_SCREENS_CLUBD_SCREENS_PLACES_H

#include <stdint.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"

typedef struct clubd_screens_place {
    const char *name;
    uint32_t line_bytes;
    uint32_t text_bytes;
    uint16_t number;
    uint8_t kind;
    uint8_t reserved[5];
} clubd_screens_place;

static const clubd_screens_place clubd_screens_places[] = {
"""
PLACES_TAIL = """};

#endif
"""


class InputError(Exception):
    pass


def read_text(root, path):
    try:
        with open(os.path.join(root, path), encoding="utf-8", newline="") as handle:
            return handle.read()
    except (OSError, UnicodeDecodeError) as error:
        raise InputError(f"{path}: {error}") from error


def once(pairs):
    names = [name for name, _ in pairs]
    if len(set(names)) != len(names):
        raise ValueError("a name stands twice")
    return dict(pairs)


def read_json(root, path):
    try:
        return json.loads(read_text(root, path), object_pairs_hook=once)
    except ValueError as error:
        raise InputError(f"{path}: {error}") from error


def shaped(value, needed, where, only=False):
    if not isinstance(value, dict):
        raise InputError(f"{where}: must be an object")
    for name, kind in needed.items():
        if name not in value:
            raise InputError(f"{where}: '{name}' is missing")
        if not isinstance(value[name], kind):
            raise InputError(f"{where}: '{name}' must be of the kind {kind.__name__}")
    if only and set(value) - set(needed):
        raise InputError(f"{where}: '{min(set(value) - set(needed))}' is not known here")
    return value


def sources_in(root, folder, needed):
    found = {}
    if not os.path.isdir(os.path.join(root, folder)):
        return found
    for file in sorted(os.listdir(os.path.join(root, folder))):
        where = f"{folder}/{file}"
        value = shaped(read_json(root, where), needed, where)
        if file != value["name"] + ".json" or not NAME.fullmatch(value["name"]):
            raise InputError(f"{where}: the file must be named after its 'name'")
        found[value["name"]] = value
    return found


def check_block(block):
    """The words the lock keeps. Everything else of a block is judged by the reader of the program."""
    where = f"{BLOCKS}/{block['name']}.json"
    for source in block["sources"]:
        if not READ.fullmatch(shaped(source, {"name": str, "read": str}, f"{where}: sources")["read"]):
            raise InputError(f"{where}: a source has a 'name' and a 'read'")
    for setting in block["settings"]:
        if not NAME.fullmatch(shaped(setting, {"key": str}, f"{where}: settings")["key"]):
            raise InputError(f"{where}: a 'key' has small letters, digits and '_', a letter first, at most 24")


def check_page(page, blocks):
    for entry in page["blocks"]:
        name = shaped(entry, {"block": str}, f"{PAGES}/{page['name']}.json: blocks")["block"]
        if name not in blocks:
            raise InputError(f"{PAGES}/{page['name']}.json: '{name}' has no file in {BLOCKS}")


def refused_marks(path, text):
    if any(line.startswith(MARKS) or line == "=======" for line in text.split("\n")):
        raise InputError(f"{path}: the marks of a merge stand in it: {WAY_OUT}")
    return text


def asked_git(root, *words):
    try:
        shown = subprocess.run(["git", "-C", root, *words], capture_output=True, check=False, encoding="utf-8")
    except (OSError, UnicodeDecodeError):
        return None
    return shown.stdout if shown.returncode == 0 else None


def lock_at(root, commit):
    """The lock as a commit has it, or None without git or without that commit: then the held copy is what may not change."""
    text = asked_git(root, "show", f"{commit}:./{LOCK}") if commit else None
    return Lock(text) if text is not None else None


class Lock:
    def __init__(self, text):
        self.lines = text.split("\n")
        if self.lines.pop():
            raise InputError(f"{LOCK}: the last line has no end, here or in the held copy")
        self.ranges, self.numbers = {}, {kind: {} for kind in KINDS}
        for line in self.lines:
            words = line.split(" ")
            if len(words) != 4 or not words[2].isdecimal() or (words[0] == "family" and not words[3].isdecimal()):
                raise InputError(f"{LOCK}: '{line}' is not a line of the lock")
            if words[0] == "family":
                self.ranges.setdefault(words[1], []).append((int(words[2]), int(words[3])))
            else:
                self.take(words[0], int(words[2]), words[3])

    def take(self, kind, number, name):
        if kind not in KINDS or name in self.numbers[kind] or number in self.numbers[kind].values():
            raise InputError(f"{LOCK}: {kind} {number} {name}: an unknown kind, or a number or name that stands twice")
        self.numbers[kind][name] = number

    def agree(self, main):
        """No number of main has moved, and none stands for another name here. What main has and this branch not yet is no fault."""
        for kind, numbers in main.numbers.items():
            here = {number: name for name, number in self.numbers[kind].items()}
            for name, number in numbers.items():
                if self.numbers[kind].get(name, number) != number:
                    raise InputError(f"{LOCK}: the {kind} '{name}' has the number {number} on main: {WAY_OUT}")
                if here.get(number, name) != name:
                    raise InputError(f"{LOCK}: the {kind} {number} is '{name}' on main and '{here[number]}' here: {WAY_OUT}")

    def holds(self, taken):
        """Every line this branch took over from main is still here. What main got after that is not missing: it comes with the next merge."""
        for kind, numbers in taken.numbers.items():
            for name, number in numbers.items():
                if name not in self.numbers[kind]:
                    raise InputError(f"{LOCK}: the {kind} '{name}' has the number {number} on main and no line here: {WAY_OUT}")

    def number_of(self, kind, name, family, main):
        if name not in self.numbers[kind]:
            taken = set(self.numbers[kind].values()) | (set(main.numbers[kind].values()) if main else set())
            free = [number for first, last in self.ranges.get(family, []) for number in range(first, last + 1) if number not in taken]
            if not free:
                raise InputError(f"{LOCK}: the family '{family}' has no free number for the {kind} '{name}'")
            self.lines.append(f"{kind} {family} {free[0]} {name}")
            self.take(kind, free[0], name)
        return self.numbers[kind][name]

    def text(self):
        return "".join(line + "\n" for line in self.lines)


def grown_lock(root, blocks, pages, gone):
    lock, held = (Lock(refused_marks(path, read_text(root, path))) for path in (LOCK, HELD))
    main = lock_at(root, "origin/main")
    taken = lock_at(root, (asked_git(root, "merge-base", "HEAD", "origin/main") or "").strip())
    if main:
        lock.agree(main)
    if taken:
        lock.holds(taken)
    if held.lines != lock.lines[:len(held.lines)]:
        raise InputError(f"{HELD}: a line of it is not at its place in {LOCK}; lines are only added")
    for name in lock.numbers["block"]:
        if name not in blocks and name not in gone:
            raise InputError(f"{LOCK}: the block '{name}' has a number, but no file in {BLOCKS} and no line in {GONE}")
    for block in blocks.values():
        lock.number_of("block", block["name"], block["family"], main)
        for source in block["sources"]:
            lock.number_of("source", source["read"], block["family"], main)
        for setting in block["settings"]:
            lock.number_of("setting", setting["key"], SHARED_FAMILY, main)
    for page in pages.values():
        lock.number_of("page", page["name"], page["family"], main)
    return lock


def gone_of(root):
    gone = {"renames": [], "gone": []}
    if os.path.exists(os.path.join(root, GONE)):
        gone = shaped(read_json(root, GONE), {"renames": list, "gone": list}, GONE, only=True)
    for row in gone["renames"]:
        shaped(row, {"old": str, "new": str}, f"{GONE}: renames", only=True)
    for row in gone["gone"]:
        shaped(row, {"name": str, "title": str}, f"{GONE}: gone", only=True)
    return gone


def document_text(kind, value):
    """The text of a document as it could be kept too: without the words only this tool and the lock need."""
    kept = {key: held for key, held in value.items() if key not in OF_THE_TOOL[kind]}
    if isinstance(kept.get("join"), dict):
        kept["join"] = {key: held for key, held in kept["join"].items() if key not in OF_THE_TOOL["join"]}
    text = json.dumps(kept, ensure_ascii=False, separators=(",", ":"))
    if len(text.encode()) > DOCUMENT_BYTES:
        raise InputError(f"the {kind} '{value['name']}' has {len(text.encode())} bytes, at most {DOCUMENT_BYTES}")
    return text


def texts_file(blocks, pages, lock):
    """One line for each document: its kind, its number, its name and its text, in the order of the numbers."""
    lines = []
    for kind, values in (("block", blocks), ("page", pages)):
        numbers = lock.numbers[kind]
        for name in sorted(values, key=numbers.get):
            lines.append(f"{kind} {numbers[name]} {name} {document_text(kind, values[name])}\n")
    return "".join(lines)


def places_file(texts):
    """Where each document lies in the texts, as a constant table: lengths, so that an edit changes only its own row."""
    rows = []
    for line in texts.split("\n")[:-1]:
        kind, number, name, text = line.split(" ", 3)
        rows.append(f"    {{.name = \"{name}\", .line_bytes = {len(line.encode()) + 1}, .text_bytes = {len(text.encode())}, "
                    f".number = {number}, .kind = SCREENBOOK_{kind.upper()}}},\n")
    return PLACES_HEAD + "".join(rows) + PLACES_TAIL


def outputs(root):
    """What every written file has to be: path to text."""
    blocks = sources_in(root, BLOCKS, BLOCK_KEYS)
    pages = sources_in(root, PAGES, PAGE_KEYS)
    gone = gone_of(root)
    names = {row["old"] for row in gone["renames"]} | {row["name"] for row in gone["gone"]}
    if not blocks or not pages or names & set(blocks) or {row["new"] for row in gone["renames"]} - set(blocks):
        raise InputError(f"{BLOCKS}, {PAGES}: no block or no page, or not in agreement with {GONE}")
    for block in blocks.values():
        check_block(block)
    for page in pages.values():
        check_page(page, blocks)
    lock = grown_lock(root, blocks, pages, names)
    texts = texts_file(blocks, pages, lock)
    return {LOCK: lock.text(), HELD: lock.text(), TEXTS: texts, PLACES: places_file(texts)}


def differing(root, files):
    found = []
    for path, text in files.items():
        if not os.path.exists(os.path.join(root, path)) or read_text(root, path) != text:
            found.append(path)
    return found


def write_file(root, path, text):
    whole = os.path.join(root, path)
    os.makedirs(os.path.dirname(whole), exist_ok=True)
    with open(whole + ".new", "w", encoding="utf-8", newline="") as handle:
        handle.write(text)
    os.replace(whole + ".new", whole)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", maxsplit=1)[0])
    parser.add_argument("--root", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    parser.add_argument("way", choices=("write", "check"))
    asked = parser.parse_args()
    try:
        files = outputs(asked.root)
        changed = differing(asked.root, files)
    except (InputError, ValueError, RecursionError, OSError) as error:
        print(f"screenblocks: {error}", file=sys.stderr)
        return 2
    for path in changed:
        print(f"{'wrote' if asked.way == 'write' else 'differs, run tools/screenblocks.py write:'} {path}")
        if asked.way == "write":
            write_file(asked.root, path, files[path])
    return 1 if changed and asked.way == "check" else 0


if __name__ == "__main__":
    sys.exit(main())
