"""ramlimit.py PROGRAM... --limits FILE [--before PROGRAM]: the fixed memory of a program against what its service may use.

Fixed memory is the size in memory, not in the file, of all writable parts of a program file (ELF, 64 bits, smallest byte first).
Exit 0: every program fits. Exit 1: one needs more, or no limit is named for it. Exit 2: usage, or a file cannot be read.
"""

import collections
import pathlib
import re
import struct
import sys

FITS, OVER, BROKEN = 0, 1, 2
MARK = b"\x7fELF\x02\x01\x01"
PROGRAM_TYPES = (2, 3)
LOADED, WRITABLE = 1, 2
SYMBOL_TABLE, VARIABLES = 2, (1, 5)
TOO_MANY = 0xFFFF
MOST_SHOWN = 10
USAGE = "usage: ramlimit.py PROGRAM... --limits FILE [--before PROGRAM]"
NUMBER = re.compile("[0-9]{1,15}")
HEAD = struct.Struct("<16sHHIQQQIHHHHHH")
PART = struct.Struct("<IIQQQQQQ")
SECTION = struct.Struct("<IIQQQQIIQQ")
SYMBOL = struct.Struct("<IBBHQQ")

Head = collections.namedtuple("Head", "mark type machine version entry parts_at sections_at flags size part_size part_count section_size section_count names")
Part = collections.namedtuple("Part", "type flags offset address physical file_size memory_size align")
Section = collections.namedtuple("Section", "name type flags address offset size link info align entry_size")
Symbol = collections.namedtuple("Symbol", "name kind other section address size")
Limit = collections.namedtuple("Limit", "bytes reserve")
Program = collections.namedtuple("Program", "name fixed variables")


class InputError(Exception):
    """A file cannot be read or is not what it must be."""


def read_file(path):
    try:
        return pathlib.Path(path).read_bytes()
    except OSError as error:
        raise InputError(f"{path}: cannot be read ({type(error).__name__})") from error


def piece(data, offset, size):
    if offset + size > len(data):
        raise InputError(f"it is cut off: {offset + size} bytes are needed, it has {len(data)}")
    return data[offset : offset + size]


def rows(data, offset, count, form, row):
    return [row(*fields) for fields in form.iter_unpack(piece(data, offset, count * form.size))]


def read_head(data):
    head = Head(*HEAD.unpack(piece(data, 0, HEAD.size)))
    if not head.mark.startswith(MARK) or head.type not in PROGRAM_TYPES:
        raise InputError("it is no program of 64 bits")
    if head.part_size != PART.size or head.part_count in (0, TOO_MANY):
        raise InputError("it has no list of parts that this program can read")
    if head.sections_at and (head.section_size != SECTION.size or head.section_count == 0):
        raise InputError("it has no list of sections that this program can read")
    return head


def writable_parts(data, head):
    loaded = [part for part in rows(data, head.parts_at, head.part_count, PART, Part) if part.type == LOADED]
    for part in loaded:
        piece(data, part.offset, part.file_size)
        if part.memory_size < part.file_size:
            raise InputError("a part is smaller in memory than in the file")
    return [part for part in loaded if part.flags & WRITABLE]


def text_at(names, offset):
    end = names.find(b"\0", offset)
    if end < 0:
        raise InputError("a name has no end")
    return names[offset:end].decode("ascii", "backslashreplace")


def variables_of(data, head, parts):
    """(bytes, name) of each variable in writable memory, the largest first; None without a symbol table."""
    sections = rows(data, head.sections_at, head.section_count, SECTION, Section) if head.sections_at else []
    tables = [section for section in sections if section.type == SYMBOL_TABLE]
    if not tables:
        return None
    if tables[0].link >= len(sections) or tables[0].size % SYMBOL.size:
        raise InputError("its symbol table cannot be read")
    strings = sections[tables[0].link]
    names = piece(data, strings.offset, strings.size)
    found = {}
    for symbol in rows(data, tables[0].offset, tables[0].size // SYMBOL.size, SYMBOL, Symbol):
        inside = any(part.address <= symbol.address < part.address + part.memory_size for part in parts)
        if symbol.kind & 15 in VARIABLES and symbol.size and inside:
            name = text_at(names, symbol.name)
            found[symbol.address, symbol.size] = min(name, found.get((symbol.address, symbol.size), name))
    return sorted(((size, name) for (_, size), name in found.items()), key=lambda row: (-row[0], row[1]))


def read_program(path):
    data = read_file(path)
    try:
        head = read_head(data)
        parts = writable_parts(data, head)
        return Program(pathlib.Path(path).name, sum(part.memory_size for part in parts), variables_of(data, head, parts))
    except InputError as error:
        raise InputError(f"{path}: {error}") from error


def read_limits(path):
    try:
        text = read_file(path).decode("utf-8")
    except UnicodeDecodeError as error:
        raise InputError(f"{path}: cannot be read as UTF-8") from error
    limits = {}
    for number, line in enumerate(text.split("\n"), 1):
        line = line.removesuffix("\r")
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != 3 or not fields[0] or not all(map(NUMBER.fullmatch, fields[1:])) or not int(fields[1]):
            raise InputError(f"{path}:{number}: a name, the limit and the reserve in bytes are needed, with tabs between them")
        if fields[0] in limits:
            raise InputError(f"{path}:{number}: '{fields[0]}' has a line already")
        limits[fields[0]] = Limit(int(fields[1]), int(fields[2]))
    return limits


def judge(program, limit):
    """(exit code, the lines that say it)"""
    if limit is None:
        return OVER, [f"{program.name}: red, no limit is named; {program.fixed} bytes are fixed"]
    needed = program.fixed + limit.reserve
    said = f"{program.fixed} fixed and {limit.reserve} in reserve are {needed} bytes"
    if needed <= limit.bytes:
        return FITS, [f"{program.name}: green, {said}, {limit.bytes - needed} below the limit of {limit.bytes}"]
    return OVER, [f"{program.name}: red, {said}, {needed - limit.bytes} over the limit of {limit.bytes}", *largest(program)]


def largest(program):
    if program.variables is None:
        return ["  it has no symbol table, so no variable can be named"]
    return [f"  {size} {name}" for size, name in program.variables[:MOST_SHOWN]]


def by_name(program):
    sizes = collections.Counter()
    for size, name in program.variables or ():
        sizes[name] += size
    return sizes


def grown(before, now):
    lines = [f"{now.name}: {now.fixed - before.fixed:+d} bytes fixed since the older program, {before.fixed} then and {now.fixed} now"]
    if before.variables is None or now.variables is None:
        return lines + ["  one of the two has no symbol table, so no variable can be named"]
    old = by_name(before)
    rows_grown = sorted((old[name] - size, name) for name, size in by_name(now).items() if size > old[name])
    return lines + [f"  +{-less} {name}, {old[name]} then" for less, name in rows_grown[:MOST_SHOWN]]


def arguments(words):
    programs, options = [], {}
    words = list(words)
    while words:
        word = words.pop(0)
        if not word.startswith("--"):
            programs.append(word)
        elif word in ("--limits", "--before") and words and word not in options:
            options[word] = words.pop(0)
        else:
            raise InputError(USAGE)
    if not programs or "--limits" not in options or ("--before" in options and len(programs) != 1):
        raise InputError(USAGE)
    return programs, options


def one_program(path, limits, before):
    program = read_program(path)
    code, lines = judge(program, limits.get(program.name))
    return code, lines + (grown(read_program(before), program) if before is not None else [])


def main(words):
    programs, options = arguments(words)
    limits, worst = read_limits(options["--limits"]), FITS
    for path in programs:
        try:
            code, lines = one_program(path, limits, options.get("--before"))
            print("\n".join(lines))
        except InputError as error:
            code = BROKEN
            print(f"ramlimit: {error}", file=sys.stderr)
        worst = max(worst, code)
    return worst


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except InputError as error:
        print(f"ramlimit: {error}", file=sys.stderr)
        sys.exit(BROKEN)
