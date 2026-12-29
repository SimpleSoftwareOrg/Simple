#!/usr/bin/env python3
"""Writes the tables of the blocks of the club's pages from one source file for each block and page.

    tools/screenblocks.py [--root DIR] write
    tools/screenblocks.py [--root DIR] check

Read, written by hand: apps/club/face/blocks/<name>.json, apps/club/face/standard/<page>.json, and gone.json beside them when a block
was renamed or removed. Written: the lock with its held copy, the words half and the document half (apps/club/face/README.md, "One source file").
Exit 0: done, or nothing differs. Exit 1: `check` found files that `write` would change, one line each. Exit 2: a source file or the
lock that cannot be used; nothing is written.

A number that stands in the lock of origin/main never moves, whatever a merge or a rebase made of the file here.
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
WORDS = "apps/club/face/screens/screens_blocks_{}.c"
DRAWN = "apps/club/face/drawn/face_blocks_{}.c"
DRAWN_HEADER = "apps/club/face/drawn/face_blocks.h"
CATALOG = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
SHARED_FAMILY = "screens"
MARKS = ("<<<<<<< ", "||||||| ", ">>>>>>> ")
WAY_OUT = f"take the lock of main, then run write again (git checkout origin/main -- {LOCK} {HELD})"
KINDS = ("block", "page", "setting", "source")
FILE_LINES, LITERAL, LINE_BYTES = 400, 120, 160
DOCUMENT_BYTES, DOCUMENT_PARTS = 16384, 160
STRING_BYTES = 4095
NAMED_FAMILIES, KIND_BYTES = {"knowhow"}, 40
MOST = {"parts": 480, "kept": 24576, "drawn": 380}
NAME = re.compile(r"[a-z][a-z0-9_]{0,23}")
HEADER = re.compile(r"[a-z0-9_]+(/[a-z0-9_]+)*\.h")
PART = re.compile(r"[a-z][a-z0-9_]{0,47}")
SIGN = re.compile(r"[a-z][a-z0-9_]{0,62}")
NUMBER_MOST, ROWS_MOST, LEADS_BYTES = 65535, 100, 60
READ = re.compile(r"[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)*")
MARKDOWN = re.compile(r"[*_#`\[\]~>|\\]")
BLOCK_KEYS = {"name": str, "title": str, "says": str, "family": str, "need": list, "pages": list, "needs_place": str,
              "self_titled": bool, "quiet": bool, "settings": list, "sources": list}
BLOCK_MAY = {"any": bool, "weight": list, "join": dict, "document": list, "narrow": list, "pressed": list, "icon": str,
             "card": bool, "beside": bool, "aside": bool, "broad": bool, "leads": list}
PAGE_KEYS = {"name": str, "title": str, "family": str, "need": list, "most": int, "sheet": list}
SETTING_KEYS = {"key": str, "title": str, "counts": str, "first": str}
SETTING_MAY = {"least": int, "most": int, "step": int, "choices": list, "read": str}
SOURCE_KEYS = {"name": str, "read": str}
SOURCE_MAY = {"arguments": dict, "rows": int, "from": list, "given": list, "also": list, "only": bool, "extra": bool}
JOIN_KEYS = {"header": str, "fill": str, "table": str, "name": str, "read": str}
JOIN_MAY = {"rows": int}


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


def shaped(value, needed, may, where):
    if not isinstance(value, dict):
        raise InputError(f"{where}: must be an object")
    for name in needed:
        if name not in value:
            raise InputError(f"{where}: '{name}' is missing")
    for name, held in value.items():
        kind = needed.get(name) or may.get(name)
        if kind is None:
            raise InputError(f"{where}: '{name}' is not known here")
        if not isinstance(held, kind) or (kind is int and isinstance(held, bool)):
            raise InputError(f"{where}: '{name}' must be of the kind {kind.__name__}")
    return value


def sources_in(root, folder, needed, may):
    found = {}
    if not os.path.isdir(os.path.join(root, folder)):
        return found
    for file in sorted(os.listdir(os.path.join(root, folder))):
        where = f"{folder}/{file}"
        value = shaped(read_json(root, where), needed, may, where)
        if file != value["name"] + ".json" or not NAME.fullmatch(value["name"]):
            raise InputError(f"{where}: the file must be named after its 'name'")
        found[value["name"]] = value
    return found


def words_only(held, where):
    if not all(isinstance(word, str) for word in held):
        raise InputError(f"{where}: must be a list of words")


def whole_numbers(held, most, where):
    if any(type(number) is not int or not 0 <= number <= limit for number, limit in zip(held, most)):
        raise InputError(f"{where}: must be whole numbers from 0 to {', '.join(str(limit) for limit in most)}")


def check_setting(setting, where):
    shaped(setting, SETTING_KEYS, SETTING_MAY, where)
    if not NAME.fullmatch(setting["key"]):
        raise InputError(f"{where}: a 'key' has small letters, digits and '_', a letter first, at most 24")
    words_only(setting.get("choices", []), f"{where}: 'choices'")
    numbers = [setting[name] for name in ("least", "most", "step") if name in setting]
    whole_numbers(numbers, [NUMBER_MOST] * len(numbers), f"{where}: 'least', 'most' and 'step'")


def check_extras(block, where):
    """An extra source is left out in silence for whoever may not read it, so nothing may hang on it."""
    extras = [source["name"] for source in block["sources"] if source.get("extra")]
    first = extras and block["sources"][0]["name"] in extras
    asked = {entry[1] for source in block["sources"] for entry in source.get("from", [])}
    if extras and ("join" not in block or first or asked & set(extras)):
        raise InputError(f"{where}: an 'extra' source stands in a joined block, not first, and no other source asks by it")


def check_source(source, joined, where):
    shaped(source, SOURCE_KEYS, SOURCE_MAY, where)
    if not READ.fullmatch(source["read"]) or not NAME.fullmatch(source["name"]):
        raise InputError(f"{where}: a source has a 'name' and a 'read'")
    if any(not isinstance(entry, list) or [type(word) for word in entry] != [str] * 3 for entry in source.get("from", [])):
        raise InputError(f"{where}: 'from' holds lists of three words: argument, source, column")
    if any(not isinstance(entry, list) or [type(word) for word in entry] != [str] * 2 for entry in source.get("given", [])):
        raise InputError(f"{where}: 'given' holds lists of two words: argument, name of the value")
    if source.get("given") and not joined:
        raise InputError(f"{where}: only a source of a joined block takes values by 'given', any other one by 'arguments'")
    if joined and any(type(value) not in (int, str) or value == "" for value in source.get("arguments", {}).values()):
        raise InputError(f"{where}: 'arguments' of a joined block are whole numbers or words")
    words_only(source.get("also", []), f"{where}: 'also'")
    if not 1 <= source.get("rows", 1) <= ROWS_MOST:
        raise InputError(f"{where}: 'rows' is a number from 1 to {ROWS_MOST}")


def presses_of(value):
    if isinstance(value, list):
        return [told for one in value for told in presses_of(one)]
    if not isinstance(value, dict):
        return []
    own = [value.get("context") or {}] if value.get("name") == "_press" else []
    return own + [told for one in value.values() for told in presses_of(one)]


def check_presses(block, where):
    """What the browser may keep of a press and say on another page: the name of the page only for articles, else a kind in fixed words."""
    families = {source["read"].split(".")[0] for source in block["sources"]} | ({block["join"]["read"].split(".")[0]} if "join" in block else set())
    for told in presses_of([block.get(key, []) for key in ("document", "narrow", "pressed")]):
        if "named" in told and (told["named"] is not True or "kind" in told):
            raise InputError(f"{where}: a button has 'named': true or a 'kind', not both")
        if "named" in told and (not families or families - NAMED_FAMILIES):
            raise InputError(f"{where}: only a button of {' or '.join(sorted(NAMED_FAMILIES))} is 'named'; say its 'kind', such as "
                             "\"The case you had open\"")
        kind = told.get("kind", "")
        if "named" not in told and (not isinstance(kind, str) or not 1 <= len(kind.encode()) <= KIND_BYTES):
            raise InputError(f"{where}: a button that is not 'named' says its 'kind' in fixed words of at most {KIND_BYTES} bytes")


def check_drawing(block, where):
    if block.get("beside") and block.get("aside"):
        raise InputError(f"{where}: the block '{block['name']}' cannot be both 'beside' and 'aside'")
    for key in ("narrow", "pressed"):
        if key in block:
            other_parts(block, key)
    check_presses(block, where)
    if "weight" in block or "document" in block:
        if len(block.get("weight", [])) != 3:
            raise InputError(f"{where}: a block with a document has a 'weight' of three numbers")
        whole_numbers(block["weight"], list(MOST.values()), f"{where}: 'weight'")
    if "join" in block:
        join = shaped(block["join"], JOIN_KEYS, JOIN_MAY, f"{where}: join")
        if not HEADER.fullmatch(join["header"]) or not SIGN.fullmatch(join["fill"]) or not SIGN.fullmatch(join["table"]):
            raise InputError(f"{where}: join: a path that ends in .h, and two names of the program")
        if not NAME.fullmatch(join["name"]) or not READ.fullmatch(join["read"]) or not 0 <= join.get("rows", 0) <= ROWS_MOST:
            raise InputError(f"{where}: join: a 'name', a 'read', and at most {ROWS_MOST} 'rows'")


def check_leads(block, where):
    if "leads" not in block:
        return
    if not block.get("card") or block["self_titled"]:
        raise InputError(f"{where}: 'leads' needs 'card': true and 'self_titled': false")
    leads = block["leads"]
    if len(leads) != 2 or not all(isinstance(word, str) for word in leads):
        raise InputError(f"{where}: 'leads' must be a list of two strings")
    for word in leads:
        if not 1 <= len(word.encode("utf-8")) <= LEADS_BYTES:
            raise InputError(f"{where}: 'leads' entries must be 1 to {LEADS_BYTES} bytes")
        if any(sign.isdigit() for sign in word) or "." in word or MARKDOWN.search(word):
            raise InputError(f"{where}: 'leads' entries may not hold a digit, a full stop or a sign of Markdown")


def check_block(block, pages):
    where = f"{BLOCKS}/{block['name']}.json"
    for name in ("need", "pages"):
        words_only(block[name], f"{where}: '{name}'")
    for setting in block["settings"]:
        check_setting(setting, f"{where}: settings")
    for source in block["sources"]:
        check_source(source, "join" in block, f"{where}: sources")
    if len(block["title"].encode()) > 40 or len(block["says"].encode()) > 80:
        raise InputError(f"{where}: a title has at most 40 bytes, 'says' at most 80")
    if len(block["sources"]) > 3 or len(block["settings"]) > 8:
        raise InputError(f"{where}: at most 3 sources and 8 settings")
    if set(block["pages"]) - set(pages):
        raise InputError(f"{where}: a page of 'pages' has no file in {PAGES}")
    check_leads(block, where)
    check_extras(block, f"{where}: sources")
    check_drawing(block, where)


def check_page(page, blocks):
    words_only(page["need"], f"{PAGES}/{page['name']}.json: 'need'")
    whole_numbers([page["most"]], [NUMBER_MOST], f"{PAGES}/{page['name']}.json: 'most'")
    for line in page["sheet"]:
        words = line.split(" ") if isinstance(line, str) else [""]
        named = words[1:] if words[0] == "order" else words[1:2]
        if words[0] not in ("order", "set", "size") or not named or set(named) - set(blocks):
            raise InputError(f"{PAGES}/{page['name']}.json: '{line}' is no order, set or size of blocks that have a file")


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
        self.ranges, self.numbers, self.places = {}, {kind: {} for kind in KINDS}, {}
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
        self.places[kind, name] = len(self.numbers["block"])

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


def escaped(text):
    plain = {'"': '\\"', "\\": "\\\\", "\n": "\\n", "?": "\\?"}
    return [plain.get(chr(byte)) or (chr(byte) if 32 <= byte < 127 else f"\\{byte:03o}") for byte in text.encode()]


def literal(text):
    return '"' + "".join(escaped(text)) + '"'


def literal_lines(text):
    lines, line = [], ""
    for sign in escaped(text):
        if len(line) + len(sign) > LITERAL:
            lines.append(line)
            line = ""
        line += sign
    return [f'    "{line}"' for line in lines + [line]]


def number_lines(text):
    lines, line = [], ""
    for byte in list(text.encode()) + [0]:
        sign = f"{byte}," if byte < 128 else f"'\\{byte:03o}',"
        if len(line) + len(sign) > LITERAL:
            lines.append(line)
            line = ""
        line += sign
    return [f"    {line}" for line in lines + [line]]


def document_lines(name, text):
    """One C string. A longer one than every compiler has to take stands there as the numbers of its bytes."""
    if len(text.encode()) <= STRING_BYTES:
        lines = [f"static const char {name}[] ="] + literal_lines(text)
        return lines[:-1] + [lines[-1] + ";"]
    return [f"static const char {name}[] = {{"] + number_lines(text) + ["};"]


def need_words(terms, any_of, where):
    if terms in (["basic"], ["own"], ["owner"]):
        return f"{{.kind = SCREENBLOCK_{terms[0].upper()}, .rule = SCREENBLOCK_ALL}}"
    parts = []
    for term in terms:
        found = re.fullmatch(r"([a-z]+) ([12])", term) if isinstance(term, str) else None
        if found is None:
            raise InputError(f"{where}: a need is 'basic', 'own', 'owner', or up to three of the form 'stock 1'")
        level = "SCREENBLOCK_SEE" if found[2] == "1" else "SCREENBLOCK_CHANGE"
        parts.append(f"{{.area = PEOPLE_AREA_{found[1].upper()}, .level = {level}}}")
    if not 1 <= len(parts) <= 3:
        raise InputError(f"{where}: a need has one to three terms")
    rule = "SCREENBLOCK_ANY" if any_of else "SCREENBLOCK_ALL"
    return f"{{.kind = SCREENBLOCK_AREA, .rule = {rule}, .term_count = {len(parts)}, .terms = {{{', '.join(parts)}}}}}"


def setting_lines(setting, name):
    lines = [f"    {{.key = {literal(setting['key'])}, .title = {literal(setting['title'])}, "
             f".counting_word = {literal(setting['counts'])}, .first = {literal(setting['first'])},"]
    if "choices" in setting:
        lines.append(f"     .choices = {name}_{setting['key']}, .choice_count = {len(setting['choices'])}, .kind = SCREENBLOCK_CHOICE}},")
    elif "read" in setting:
        lines.append(f"     .read = {literal(setting['read'])}, .kind = SCREENBLOCK_FROM_READ}},")
    else:
        lines.append(f"     .least = {setting.get('least', 0)}, .most = {setting.get('most', 0)}, .step = {setting.get('step', 1)}, "
                     f".kind = SCREENBLOCK_NUMBER}},")
    return lines


def lists_of(block, name):
    lines = []
    for setting in block["settings"]:
        if "choices" in setting:
            choices = ", ".join(literal(choice) for choice in setting["choices"])
            lines.append(f"static const char *const {name}_{setting['key']}[] = {{{choices}}};")
    if block["settings"]:
        lines.append(f"static const screenblock_setting {name}_settings[] = {{")
        lines += [line for setting in block["settings"] for line in setting_lines(setting, name)] + ["};"]
    if block["pages"]:
        lines.append(f"static const char *const {name}_pages[] = {{{', '.join(literal(page) for page in block['pages'])}}};")
    return lines + [""] if lines else []


def look_words(block):
    """How the block stands on its page; only what is true is written, so the row of any other block keeps its bytes."""
    return "".join(f" .{word} = true," for word in ("card", "beside", "aside", "broad") if block.get(word))


def leads_lines(block):
    if "leads" not in block:
        return []
    first, second = literal(block["leads"][0]), literal(block["leads"][1])
    line = f"     .leads = {{{first}, {second}}},"
    if len(line) <= LINE_BYTES:
        return [line]
    return [f"     .leads = {{{first},", f"               {second}}},"]


def row_lines(block, lock, name):
    where = f"{BLOCKS}/{block['name']}.json"
    weight = "{" + ", ".join(f".{key} = {value}" for key, value in zip(MOST, block.get("weight", [0, 0, 0]))) + "}"
    pages = f"{name}_pages" if block["pages"] else "NULL"
    settings = f"{name}_settings" if block["settings"] else "NULL"
    return [f"    {{.name = {literal(block['name'])}, .title = {literal(block['title'])},",
            f"     .says = {literal(block['says'])},",
            f"     .number = {lock.numbers['block'][block['name']]}, .since = {lock.places['block', block['name']]}, "
            f".reads = {len(block['sources'])}, .self_titled = {str(block['self_titled']).lower()}, "
            f".quiet = {str(block['quiet']).lower()},{look_words(block)}",
            *leads_lines(block),
            f"     .need = {need_words(block['need'], block.get('any', False), where)},",
            f"     .weight = {weight}, .needs_place = {literal(block['needs_place'])},",
            f"     .pages = {pages}, .page_count = {len(block['pages'])}, .settings = {settings}, "
            f".setting_count = {len(block['settings'])}}},"]


def page_lines(page, lock):
    sheet = "\n".join(page["sheet"])
    return [f"    {{.name = {literal(page['name'])}, .title = {literal(page['title'])}, "
            f".since = {lock.places['page', page['name']]}, .most = {page['most']},",
            f"     .need = {need_words(page['need'], False, PAGES + '/' + page['name'] + '.json')},",
            f"     .sheet = {literal(sheet)}}},"]


def gone_lines(gone, lock):
    lines = []
    if gone["renames"]:
        lines.append("static const screenblock_rename screens_blocks_renames[] = {")
        lines += [f"    {{.old_name = {literal(row['old'])}, .new_name = {literal(row['new'])}, "
                  f".since = {lock.places['block', row['new']]}}}," for row in gone["renames"]] + ["};", ""]
    if gone["gone"]:
        lines.append("static const screenblock_gone screens_blocks_gone[] = {")
        lines += [f"    {{.name = {literal(row['name'])}, .title = {literal(row['title'])}}}," for row in gone["gone"]] + ["};", ""]
    return lines


def table_lines(blocks, pages, gone):
    most = ", ".join(f".{key} = {value}" for key, value in MOST.items())
    lines = ["const screenblock_table screens_blocks = {", "    .rows = screens_blocks_rows,", f"    .row_count = {len(blocks)},",
             "    .pages = screens_blocks_pages,", f"    .page_count = {len(pages)},"]
    if gone["renames"]:
        lines += ["    .renames = screens_blocks_renames,", f"    .rename_count = {len(gone['renames'])},"]
    if gone["gone"]:
        lines += ["    .gone = screens_blocks_gone,", f"    .gone_count = {len(gone['gone'])},"]
    return lines + [f"    .most = {{{most}}},", "};"]


def words_file(blocks, pages, gone, lock):
    ordered = sorted(blocks.values(), key=lambda block: lock.numbers["block"][block["name"]])
    lines = ['#include "apps/club/face/screens/screens_blocks.h"', "", "#include <stddef.h>", ""]
    if ".area = " in "".join(line for block in ordered for line in row_lines(block, lock, "")):
        lines += ['#include "systems/venue/people/catalog/people_areas.h"', ""]
    for block in ordered:
        lines += lists_of(block, f"screens_blocks_{block['name']}")
    lines.append("static const screenblock_row screens_blocks_rows[] = {")
    for block in ordered:
        lines += row_lines(block, lock, f"screens_blocks_{block['name']}")
    lines += ["};", "", "static const screenblock_page screens_blocks_pages[] = {"]
    for page in sorted(pages.values(), key=lambda page: lock.numbers["page"][page["name"]]):
        lines += page_lines(page, lock)
    lines += ["};", ""] + gone_lines(gone, lock) + table_lines(blocks, pages, gone)
    if len(lines) > FILE_LINES:
        raise InputError(f"{WORDS.format(1)}: would have {len(lines)} lines, at most {FILE_LINES}: the tool must learn to write a second one")
    return "".join(line + "\n" for line in lines)


def parts_named(part):
    """The parts a part draws: its child, its children, the form of its rows."""
    children = part.get("children", [])
    named = [children["componentId"]] if isinstance(children, dict) else list(children)
    return named + ([part["child"]] if "child" in part else [])


def paths_of(value):
    if isinstance(value, list):
        return set().union(*map(paths_of, value))
    if not isinstance(value, dict):
        return set()
    own = {value[key] for key in ("@path", "path") if isinstance(value.get(key), str)}
    return own | set().union(*map(paths_of, value.values()))


def other_parts(block, key):
    """The document of a narrow window, or of a page whose buttons are on: the parts of `key` in place of those with the same id, without what then
    stands nowhere."""
    where = f"{BLOCKS}/{block['name']}.json: '{key}'"
    if "document" not in block:
        raise InputError(f"{where} needs a 'document'")
    parts = {part["id"]: part for part in block["document"] + block[key]}
    standing, open_names = [], ["root"]
    while open_names:
        name = open_names.pop(0)
        if name not in parts or name in standing:
            raise InputError(f"{where}: the part \"{name}\" is missing, or stands twice")
        standing.append(name)
        open_names += parts_named(parts[name])
    unused = [part["id"] for part in block[key] if part["id"] not in standing]
    if unused:
        raise InputError(f"{where}: {', '.join(unused)} stands nowhere")
    kept = [part for name, part in parts.items() if name in standing]
    if paths_of(kept) != paths_of(block["document"]):
        raise InputError(f"{where}: shows other columns than the document")
    return kept


def part_names_sound(block, components):
    for part in components:
        name = part["id"]
        if not PART.fullmatch(name) or "__" in name or name.endswith("_"):
            raise InputError(f"{BLOCKS}/{block['name']}.json: the part '{name}' needs small letters, digits and '_', a letter first, at most 48")


def document_of(block, components):
    part_names_sound(block, components)
    sources = {}
    for source in [block["join"]] if "join" in block else block["sources"]:
        sources[source["name"]] = {"read": source["read"]}
        if source.get("arguments"):
            sources[source["name"]]["args"] = source["arguments"]
        if "rows" in source:
            sources[source["name"]]["rows"] = source["rows"]
    screen = {"title": block["title"], "icon": block.get("icon", "home"), "sources": sources}
    whole = {"surfaceId": block["name"], "catalogId": CATALOG, "metadata": {"extensions": {"simple_screen": screen}},
             "components": components}
    text = json.dumps(whole, ensure_ascii=False, separators=(",", ":"))
    if len(text.encode()) > DOCUMENT_BYTES or len(components) > DOCUMENT_PARTS:
        raise InputError(f"{BLOCKS}/{block['name']}.json: the document has {len(text.encode())} bytes and {len(components)} parts, "
                         f"at most {DOCUMENT_BYTES} and {DOCUMENT_PARTS}")
    return text


def laid_out(parts):
    """One initialiser over as many lines as its parts need."""
    lines = ["    {" + parts[0]]
    for part in parts[1:]:
        if len(lines[-1]) + len(part) + 6 > LINE_BYTES:
            lines[-1] += ","
            lines.append("     " + part)
        else:
            lines[-1] += ", " + part
    lines[-1] += "},"
    return lines


def held_lines(start, held):
    """An array on one line, or its entries on lines of their own when one line is too short."""
    line = start + ", ".join(held) + "};"
    if len(line.encode()) <= LINE_BYTES:
        return [line]
    lines = ["   "]
    for entry in held:
        if len(lines[-1].encode()) + len(entry.encode()) + 2 > LINE_BYTES:
            lines.append("   ")
        lines[-1] += f" {entry},"
    return [start] + lines + ["};"]


def held_entry(entry):
    if isinstance(entry, str):
        return literal(entry)
    if isinstance(entry, dict):
        return "{" + ", ".join(f".{key} = {literal(word)}" for key, word in entry.items()) + "}"
    return "{" + ", ".join(literal(word) for word in entry) + "}"


def source_lines(block, name):
    before, rows = [], []
    for source in block["sources"]:
        if "join" in block:
            asked = [{"argument": entry[0], "parameter": entry[1]} for entry in source.get("given", [])]
            source = source | {"given": asked + [{"argument": key, "fixed": str(value)} for key, value in source.get("arguments", {}).items()]}
        parts = [f".name = {literal(source['name'])}", f".look = &club_look_{source['read'].replace('.', '_')}"]
        for key, kind in (("from", "face_from"), ("given", "face_given"), ("also", "char *const")):
            if not source.get(key):
                continue
            label = f"{name}_{source['name']}_{key}"
            held = [held_entry(entry) for entry in source[key]]
            before += held_lines(f"static const {kind} {label}[] = {{", held)
            parts += [f".{key} = {label}", f".{key}_count = {len(source[key])}"]
        if source.get("only"):
            parts.append(".only = true")
        if source.get("extra"):
            parts.append(".extra = true")
        rows += laid_out(parts)
    return before + ([f"static const face_source {name}_sources[] = {{"] + rows + ["};"] if rows else [])


def drawn_row(block, lock, name):
    parts = [f".name = {literal(block['name'])}", f".document = {name}_document"]
    parts += [f".{key} = {name}_{key}" for key in ("narrow", "pressed") if key in block]
    parts.append(f".sources = {name}_sources" if block["sources"] else ".sources = NULL")
    if "join" in block:
        parts += [f".join = {block['join']['fill']}", f".joined = &{block['join']['table']}"]
    return laid_out(parts + [f".number = {lock.numbers['block'][block['name']]}", f".source_count = {len(block['sources'])}"])


def drawn_parts(blocks, lock):
    """The blocks with a document, in the order of their numbers, in parts of at most FILE_LINES lines."""
    parts, used = [], FILE_LINES
    for block in sorted(blocks.values(), key=lambda block: lock.numbers["block"][block["name"]]):
        if "document" not in block:
            continue
        name = f"face_block_{block['name']}"
        text = document_lines(f"{name}_document", document_of(block, block["document"]))
        for key in ("narrow", "pressed"):
            if key in block:
                text += document_lines(f"{name}_{key}", document_of(block, other_parts(block, key)))
        text += source_lines(block, name) + [""]
        if used + len(text) + 2 > FILE_LINES:
            parts.append([])
            used = 20
        parts[-1].append((block, text))
        used += len(text) + 2
    return parts


def drawn_file(part, number, lock):
    headers = {"apps/club/face/looks.h"} | {block["join"]["header"] for block, _ in part if "join" in block}
    lines = [f'#include "{DRAWN_HEADER}"', "", "#include <stddef.h>", ""] + [f'#include "{header}"' for header in sorted(headers)] + [""]
    for _, text in part:
        lines += text
    lines.append(f"const screenblock_drawn face_blocks_{number}[FACE_BLOCKS_{number}] = {{")
    for block, _ in part:
        lines += drawn_row(block, lock, f"face_block_{block['name']}")
    return "".join(line + "\n" for line in lines + ["};"])


def drawn_header(parts):
    guard = "APPS_CLUB_FACE_DRAWN_FACE_BLOCKS_H"
    counts = [f"FACE_BLOCKS_{number} = {len(part)}" for number, part in enumerate(parts, 1)]
    counts.append("FACE_BLOCKS_ALL = " + " + ".join(f"FACE_BLOCKS_{number}" for number in range(1, len(parts) + 1)))
    lines = [f"#ifndef {guard}", f"#define {guard}", "", '#include "lib/view/screenblock/screenblock_drawn.h"', "", "enum {"]
    lines += [f"    {count}," for count in counts] + ["};", ""]
    lines += [f"extern const screenblock_drawn face_blocks_{number}[FACE_BLOCKS_{number}];" for number in range(1, len(parts) + 1)]
    return "".join(line + "\n" for line in lines + ["", "#endif"])


def gone_of(root):
    gone = {"renames": [], "gone": []}
    if os.path.exists(os.path.join(root, GONE)):
        gone = shaped(read_json(root, GONE), {"renames": list, "gone": list}, {}, GONE)
    for row in gone["renames"]:
        shaped(row, {"old": str, "new": str}, {}, f"{GONE}: renames")
    for row in gone["gone"]:
        shaped(row, {"name": str, "title": str}, {}, f"{GONE}: gone")
    return gone


def outputs(root):
    """What every written file has to be: path to text, or to None for a file that must go."""
    blocks = sources_in(root, BLOCKS, BLOCK_KEYS, BLOCK_MAY)
    pages = sources_in(root, PAGES, PAGE_KEYS, {})
    gone = gone_of(root)
    names = {row["old"] for row in gone["renames"]} | {row["name"] for row in gone["gone"]}
    if not blocks or not pages or names & set(blocks) or {row["new"] for row in gone["renames"]} - set(blocks):
        raise InputError(f"{BLOCKS}, {PAGES}: no block or no page, or not in agreement with {GONE}")
    for block in blocks.values():
        check_block(block, pages)
    for page in pages.values():
        check_page(page, blocks)
    lock = grown_lock(root, blocks, pages, names)
    parts = drawn_parts(blocks, lock)
    folder, form = os.path.split(DRAWN)
    there = os.path.join(root, folder)
    old = [name for name in (os.listdir(there) if os.path.isdir(there) else []) if re.fullmatch(form.replace("{}", "[0-9]+").replace(".", "\\."), name)]
    files = {f"{folder}/{name}": None for name in old}
    files |= {LOCK: lock.text(), HELD: lock.text(), WORDS.format(1): words_file(blocks, pages, gone, lock)}
    files[DRAWN_HEADER] = drawn_header(parts) if parts else None
    return files | {DRAWN.format(number): drawn_file(part, number, lock) for number, part in enumerate(parts, 1)}


def differing(root, files):
    found = []
    for path, text in files.items():
        there = os.path.exists(os.path.join(root, path))
        if there != (text is not None) or (there and read_text(root, path) != text):
            found.append(path)
    return found


def write_file(root, path, text):
    whole = os.path.join(root, path)
    if text is None:
        os.remove(whole)
        return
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
