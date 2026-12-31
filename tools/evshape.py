#!/usr/bin/env python3
"""The shape of the boundary between a program and an application that it loads as one file (lib/drv/rootapp/README.md).

From root_config on it follows every field, pointer, parameter and result through the headers that both sides include, so the list of
what both sides read is never kept by hand. The states that the program finds by the name of a selector are further starts: the calls of
root_state_named say which. With the types go the names and values of all enums of their headers, and of every constant that they name.

`write` writes lib/drv/rootapp/rootapp_shape.h: four numbers over the text of all these declarations (they see two swapped fields, a changed
parameter, another value of an enum) and a fold of the sizes (it sees another compiler or another width). Place, length and packing of a
field follow from the two.

An order changed only inside what the program keeps for itself is not in these numbers, so no source of an application that is built as a file
may include HOST_ONLY, on whatever way.

check: exit 0 when the file is the one that `write` would write, 1 when it is not, 2 when a header cannot be understood.
"""

import argparse
import collections
import hashlib
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import evborders  # noqa: E402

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
# Where the program finds a state by the name of a selector, and who reads it when no sizeof says so.
READERS = "lib/drv"
HOST_ONLY = "lib/drv/rootsetup/rootsetup.h"
APPLICATIONS = ("apps", "systems")
READERS_START = "root"
STATE_CALLS = {"kept->state_bytes": "only the function of the application that comes with it reads this state",
               "watch->plan->state_bytes": "only the functions of the application that come with it read this state",
               "uint32_t bytes": "the function itself"}
DIRECT_READERS = {"lib/drv/rootsetup/src/rootsetup_console.c": "root_state_named itself",
                  "lib/drv/rootserve/src/rootserve_settings.c": "the state goes to the function of the application that comes with the setting",
                  "lib/drv/rootpages/src/rootpages_ports.c": "the state goes to the page of the application, which compares the bytes with its own type"}
# The header that the shape includes for a state whose own header a driver package may not use.
INSTEAD = {"lib/view/declare/declare.h": "lib/mod/endpoints/catalog/endpoints_complete.h"}
# What a uint8_t means: the enum whose values it holds (its name, or one of its values when it has none), or None for a plain number.
CODES = {"credfile_entry.kind": "credfile_kind", "credfile_entry.key_len": None, "drv_inlet.last_rc": "evhost_rc", "drv_watch.interest": "DRV_WATCH_READ",
         "drv_watch.ready": "DRV_WATCH_READ", "evlink.import_state": None, "exports_source.make": None, "pageserve_ask.line": None,
         "pageserve_person.standing": "pageserve_standing", "pageserve_press.has_who": None, "ports_kfs_dirent_t.name_len": None,
         "pageline_person.standing": "pageline_standing",
         "root_binding.driver": "root_driver", "root_club_page.need_of": "ROOT_PAGE_NEED_NONE", "root_config.driver_count": None,
         "root_driver_spec.driver_id": "root_driver", "root_driver_spec.slot": None, "root_page_link.need": "ROOT_PAGE_NEED_NONE",
         "root_page_times.days_unread": None,
         "root_setting_fn": "root_setting_verdict",
         "declare_endpoint.verbs": "HTTPROUTE_POST", "declare_endpoint.serve": "ENDPOINTS_SERVE_MCP", "declare_server.has_directory": None,
         "declare_server.service_tool_count": None, "declare_server.desk_tool_count": None, "declare_server.inbox_tool_count": None,
         "declare_server.audited_refusal_tool_count": None,
         "declare_tool.annotations": "DECLARE_READ_ONLY", "endpoints_action.accepted": None, "endpoints_family.accepted": None,
         "endpoints_tool.annotations": "DECLARE_READ_ONLY", "endpoints_tool.accepted": None, "endpoints_server.has_directory": None,
         "endpoints_server.accepted": None, "endpoints_rows.endpoint_count": None, "endpoints_endpoint.path_bytes": None,
         "endpoints_endpoint.verbs": "HTTPROUTE_POST", "endpoints_endpoint.serve": "ENDPOINTS_SERVE_MCP", "endpoints_endpoint.accepted": None,
         "signin_pace.start_fresh": None, "signin_pace.ok_fresh": None, "signin_pace.failure_fresh": None, "signin_pace.failures": None,
         "signin_pace.asked": None, "signin_pace.reason": "SIGNIN_SCHEDULE", "signin_pace.n_keys": None, "signin_pace.n_skipped": None,
         "signin_pace.hold_slots": None, "signin_store.age_known": None, "keyset_key_t.kid_len": None,
         "timelife.kind": "TIMELIFE_START",
         "timelife.ended": "timerow_end",
         "timesums_name.text_bytes": None,
         "timesums_name.kind": "timerow_kind",
         # An outcome of lib/mod/outcall, which only the module that wrote it reads again.
         "signin_pace.last_outcome": None}
TEXTS = 4
COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
DIRECTIVE = re.compile(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", re.M)
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', re.M)
PIECE = re.compile(r'[A-Za-z_]\w*|\d\w*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|<<|>>|[^\s\w]')
NAME = re.compile(r"[A-Za-z_]\w*\Z")

STATE_CALL = re.compile(r"\broot_state_named\(((?:[^()]|\([^()]*\))*)\)")
SIZEOF = re.compile(r"sizeof\((\w+)\)\Z")

Declared = collections.namedtuple("Declared", "kind name tag words place")


class ShapeError(Exception):
    pass


def read(root, path):
    try:
        with open(os.path.join(root, path), encoding="utf-8") as file:
            return file.read()
    except OSError as error:
        raise ShapeError(f"{path}: {error.strerror}") from error


def headers(root, starts):
    found, waiting = {}, list(starts)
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


def enum_of(row):
    """The words of an enum with values, its names (its own, or none) and its constants; or None."""
    rest = row[1:] if row[:1] == ["typedef"] else row
    if rest[:1] != ["enum"] or "{" not in rest:
        return None
    words, constants, depth, fresh = body(rest), [], 0, True
    for word in words:
        if fresh and depth == 0 and NAME.match(word):
            constants.append(word)
        fresh = word == "," and depth == 0
        depth += (word == "(") - (word == ")")
    return words, [word for word in (rest[1], rest[-1]) if NAME.match(word)], constants


class Headers:
    """All that the headers below some starts declare."""

    def __init__(self, root, starts):
        self.types, self.enums, self.constants, self.enum_names = {}, collections.defaultdict(list), {}, {}
        for path, text in sorted(headers(root, starts).items()):
            for row in statements(text):
                self.take(path, row)

    def take(self, path, row):
        given = enum_of(row)
        if given:
            words, names, constants = given
            enum = (constants[0], tuple(words))
            self.enums[path].append(enum)
            self.constants.update((constant, enum) for constant in constants)
            self.enum_names.update((name, enum) for name in names)
        one = named(row, path)
        if one is None:
            return
        for name in {one.name, one.tag if one.kind != "alias" else ""} - {""}:
            if name in self.types and self.types[name].words != one.words:
                raise ShapeError(f"{path}: {name} is declared in {self.types[name].place}, too, and in other words")
            self.types[name] = one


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


def reachable(types, start):
    found, waiting, tokens = {}, [(start, "the start")], set()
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
    return found, tokens


def bytes_in(one):
    """The names of what a declaration holds or gives as a single uint8_t."""
    words = one.words + [";"]
    for at, word in enumerate(words):
        if word != "uint8_t":
            continue
        rest = [near for near in words[at + 1:at + 5] if near not in ("(", "*")]
        name = rest[0] if NAME.match(rest[0]) else ""
        pointer, array = words[at + 1] == "*", rest[1:2] == ["["]
        if not pointer and not array and not name.startswith("reserved"):
            yield f"{one.name}.{name}" if name else one.name


def enums_for(all_of, found, used):
    """All enums of the headers that declare a type of the boundary, those that a uint8_t holds, and those of every constant named in these."""
    waiting = [enum for path in sorted({one.place for one in found.values()}) for enum in all_of.enums[path]]
    for one in found.values():
        for name in bytes_in(one):
            if name not in CODES:
                raise ShapeError(f"{name} is a uint8_t: say in CODES which enum it holds, or None for a number")
            used.add(name)
            code = CODES[name]
            enum = code and (all_of.enum_names.get(code) or all_of.constants.get(code))
            if code and not enum:
                raise ShapeError(f"{name} holds {code}, and no header of the boundary has this enum")
            waiting.extend([enum] if enum else [])
        waiting.extend(all_of.constants[word] for word in one.words if word in all_of.constants)
    taken = set()
    while waiting:
        enum = waiting.pop()
        if enum not in taken:
            taken.add(enum)
            waiting.extend(all_of.constants[word] for word in enum[1] if word in all_of.constants)
    return taken


def sources(root):
    for folder in sorted(os.listdir(os.path.join(root, READERS))) if os.path.isdir(os.path.join(root, READERS)) else []:
        inside = os.path.join(READERS, folder, "src")
        if folder.startswith(READERS_START) and os.path.isdir(os.path.join(root, inside)):
            yield from (f"{inside}/{name}" for name in sorted(os.listdir(os.path.join(root, inside))) if name.endswith(".c"))


def named_states(root):
    """(type, source) of every state that the program finds by the name of a selector."""
    found = {}
    for path in sources(root):
        text = COMMENT.sub(" ", read(root, path))
        if re.search(r"\bevhost_state\(", text) and path not in DIRECT_READERS:
            raise ShapeError(f"{path}: evhost_state reads a state by name; use root_state_named, or say in DIRECT_READERS who reads it")
        for arguments in STATE_CALL.findall(text):
            size = " ".join(arguments.rsplit(",", 1)[-1].split())
            match = SIZEOF.match(size)
            if match:
                found.setdefault(match.group(1), path)
            elif size not in STATE_CALLS:
                raise ShapeError(f"{path}: root_state_named with {size}: write sizeof the type, or say in STATE_CALLS who reads this state")
    return sorted(found.items())


def shared_targets(root):
    """The targets that are built as one file, each as (package, name), and a reader of the targets of a package."""
    parsed = {}

    def targets_of(package):
        if package not in parsed:
            parsed[package] = {target.name: target for target in evborders.parse_buck(root, package)}
        return parsed[package]

    found = []
    for top in APPLICATIONS:
        for folder, _, names in sorted(os.walk(os.path.join(root, top))):
            package = os.path.relpath(folder, root)
            if "BUCK" in names and "c_shared(" in read(root, f"{package}/BUCK"):
                found.extend((package, name) for name, target in targets_of(package).items() if target.rule == "c_shared")
    return found, targets_of


def way_to_the_host(root, path, seen):
    """The includes that lead from a file of an application to HOST_ONLY; or None. A header of the library stands for itself."""
    waiting = [(path, [path])]
    while waiting:
        here, way = waiting.pop()
        for header in INCLUDE.findall(read(root, here)):
            if header == HOST_ONLY:
                return way + [header]
            if header not in seen and os.path.exists(os.path.join(root, header)):
                seen.add(header)
                waiting.append((header, way + [header]))
    return None


def host_readers(root):
    """Every source of an application that is built as a file and can look into what only the program knows."""
    waiting, targets_of = shared_targets(root)
    done, found = set(waiting), []
    while waiting:
        package, name = waiting.pop()
        target = targets_of(package).get(name)
        if target is None:
            continue
        for source in (target.srcs or []) if package.startswith(tuple(f"{top}/" for top in APPLICATIONS)) else []:
            way = way_to_the_host(root, f"{package}/{source}", set())
            found.extend([way] if way else [])
        near = {evborders.label_target(label, package) for label, _ in target.deps} - {None} - done
        near = {one for one in near if one[0].startswith(tuple(f"{top}/" for top in APPLICATIONS))}
        done |= near
        waiting.extend(near)
    return sorted(found)


def everything(root):
    """The types and the enums of the boundary, from all starts."""
    types, enums, tokens, used, states = {}, set(), set(), set(), named_states(root)
    readers = Headers(root, sorted({header for _, path in states for header in INCLUDE.findall(read(root, path))}))
    for start, all_of in [(START_TYPE, Headers(root, [START_HEADER]))] + [(state, readers) for state, _ in states]:
        found, met = reachable(all_of.types, start)
        enums |= enums_for(all_of, found, used)
        tokens |= met
        for name, one in found.items():
            if name in types and types[name].words != one.words:
                raise ShapeError(f"{one.place}: {name} is declared in {types[name].place}, too, and in other words")
            types[name] = one
    for name in sorted(set(TOKENS) - tokens):
        raise ShapeError(f"{name} is in the list of what is only handed back, and nothing of the boundary names it without a declaration")
    for name in sorted(set(CODES) - used):
        raise ShapeError(f"{name} is in CODES, and the boundary has no such uint8_t")
    return types, enums


def shape(root):
    types, enums = everything(root)
    places = sorted({START_HEADER} | {INSTEAD.get(types[state].place, types[state].place) for state, _ in named_states(root)})
    found = sorted(types.items())
    rows = [f"{one.kind} {name}: {' '.join(one.words)}\n" for name, one in found] + sorted(f"values: {' '.join(words)}\n" for _, words in enums)
    sized = [(name, f"struct {one.tag}" if one.kind == "struct" and one.tag else name) for name, one in found if one.kind in ("struct", "union")]
    digest = hashlib.sha256("".join(rows).encode()).digest()
    return rows, sized, [int.from_bytes(digest[at * 4:at * 4 + 4], "big") >> 1 for at in range(TEXTS)], places


def header(root):
    rows, sized, text, places = shape(root)
    lines = ["#ifndef LIB_DRV_ROOTAPP_ROOTAPP_SHAPE_H", "#define LIB_DRV_ROOTAPP_ROOTAPP_SHAPE_H", ""]
    lines += [f'#include "{place}"' for place in places]
    lines += ["", "enum { ROOTAPP_FOLD = 131, ROOTAPP_PRIME = 1000003 };", "", "enum {"]
    lines += [f"    ROOTAPP_TEXT_{at} = {number}," for at, number in enumerate(text)] + [f"    ROOTAPP_TEXTS = {TEXTS},"]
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
        ways = host_readers(options.root)
    except (ShapeError, evborders.InputError) as error:
        print(f"evshape: {error}", file=sys.stderr)
        return 2
    if ways:
        print("\n".join(f"host-only {way[0]}:1: a file of an application reads {way[-1]} by {' -> '.join(way[1:-1]) or 'itself'}" for way in ways))
        return 1
    if given != wanted:
        print(f"shape {SHAPE_FILE}:1: what an application in a file and its program both read has changed; run python3 -I -B tools/evshape.py write")
        return 1
    print(f"evshape check: {wanted.count('sizeof(')} structs that both sides read, reached from {START_TYPE}; the file is current")
    return 0


if __name__ == "__main__":
    sys.exit(main())
