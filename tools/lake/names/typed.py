"""typed.py NAMES LAKE --full|--bare: prints SQL, one view for each kind of event with real columns out of the payload bytes.

NAMES is the output of a names program. LAKE is the folder of tools/lake/parquet. --bare leaves out every column that
harmless.txt does not name. Exit codes: 0 done, 1 usage, 2 NAMES, LAKE or harmless.txt cannot be used.
"""

import collections
import glob
import os
import re
import sys

DONE, USAGE, INPUT = range(3)
HERE = os.path.dirname(os.path.abspath(__file__))
SIZE = {"u8": 1, "u16": 2, "u32": 4, "u64": 8, "i8": 1, "i16": 2, "i32": 4, "i64": 8, "char": 1}
SQL_TYPE = {"u8": "UTINYINT", "u16": "USMALLINT", "u32": "UINTEGER", "u64": "UBIGINT",
            "i8": "TINYINT", "i16": "SMALLINT", "i32": "INTEGER", "i64": "BIGINT"}
HEAD = (("system", "USMALLINT"), ("kind", "USMALLINT"), ("seq", "UBIGINT"), ("cause", "UBIGINT"), ("time_us", "BIGINT"),
        ("received", "BOOLEAN"), ("origin_system", "USMALLINT"), ("origin_seq", "UBIGINT"))
WORDS = r"[a-z][a-z0-9_.]*"
NUMBER = r"0|[1-9][0-9]{0,9}"
KIND = re.compile(r"kind\t(%s)\t(%s)\t(%s)\t(%s)\t(%s)\t(internal|external)\t(%s)\t(none|text|records)\t(%s)\t(%s)\t([A-Za-z0-9_./-]+)" % (
    NUMBER, NUMBER, WORDS, WORDS, WORDS, NUMBER, NUMBER, NUMBER))
FIELD = re.compile(r"(field|record)\t(%s)\t(%s)\t(%s)\t(%s)\t(plain|reserved|part|count)" % (WORDS, "|".join(SIZE), NUMBER, NUMBER))
HARMLESS = re.compile(r"(%s) (%s) (field|record) (%s)" % (WORDS, WORDS, WORDS))

Field = collections.namedtuple("Field", "name scalar place count role")
Kind = collections.namedtuple("Kind", "system number system_name scope entry fixed tail tail_most record_bytes folder fields records")


class Stop(Exception):
    """The run ends here with a message."""


def read_names(text):
    """The kinds of a listing, in its order."""
    lines = text.split("\n")
    if not re.fullmatch(r"lakenames\t1\t" + WORDS, lines[0]) or lines[-1] != "":
        raise Stop("the names begin with another line, or their last line is cut off")
    kinds = []
    for number, line in enumerate(lines[1:-1], 2):
        kind, field = KIND.fullmatch(line), FIELD.fullmatch(line)
        if kind:
            system, code, name, scope, entry, _, fixed, tail, most, record, folder = kind.groups()
            kinds.append(Kind(int(system), int(code), name, scope, entry, int(fixed), tail, int(most), int(record), folder, [], []))
        elif field and kinds:
            part, name, scalar, place, count, role = field.groups()
            rows = kinds[-1].fields if part == "field" else kinds[-1].records
            rows.append(Field(name, scalar, int(place), int(count), role))
        else:
            raise Stop("line %d of the names is damaged" % number)
    return kinds


def read_harmless(text):
    """(scope, entry, part, field) of each figure that is no content of people."""
    marked = set()
    for number, line in enumerate(text.split("\n"), 1):
        found = HARMLESS.fullmatch(line)
        if found:
            marked.add(found.groups())
        elif line and not line.startswith("#"):
            raise Stop("line %d of harmless.txt is damaged" % number)
    return marked


def is_content(kind, part, field, harmless):
    """A new field is content until somebody marks it. The length of a text is always content."""
    marked = (kind.scope, kind.entry, part, field.name) in harmless
    if marked and (field.role == "part" or field.scalar == "char"):
        raise Stop("%s %s is a text or the length of one: it cannot be harmless" % (kind.entry, field.name))
    return not marked


def literal(text):
    return "'" + text.replace("'", "''") + "'"


def quoted(name):
    return '"' + name.replace(".", "_") + '"'


def value_of(field, begin):
    """SQL for one field. `begin` says where its part begins in the payload: a number, or SQL."""
    def at(more):
        return str(begin + field.place + more) if isinstance(begin, int) else "%s + %d" % (begin, field.place + more)
    if field.scalar == "char":
        return "lake_word(bytes, %s, %d)" % (at(0), field.count)
    if field.scalar == "u8" and field.count > 1:
        return "lake_blob(bytes, %s, %d)" % (at(0), field.count)
    values = ["lake_%s(bytes, %s)" % (field.scalar, at(index * SIZE[field.scalar])) for index in range(field.count)]
    return values[0] if field.count == 1 else "[%s]" % ", ".join(values)


def tail_texts(kind):
    """(name, SQL) of each part of a text: a part begins where the one before ends."""
    begin = str(kind.fixed)
    for field in kind.fields:
        if field.role == "part":
            length = "CAST(%s AS BIGINT)" % value_of(field, 0)
            yield field.name + "_text", "lake_text(bytes, %s, %s)" % (begin, length)
            begin += " + " + length


def tail_records(kind, records):
    """A list with one struct for each record."""
    count = next(field for field in kind.fields if field.role == "count")
    most = kind.tail_most // kind.record_bytes
    begin = "%d + item * %d" % (kind.fixed, kind.record_bytes)
    inside = ", ".join("%s: %s" % (literal(field.name.replace(".", "_")), value_of(field, begin)) for field in records)
    return "list_transform(range(0, least(CAST(%s AS BIGINT), %d)), lambda item: {%s})" % (value_of(count, 0), most, inside)


def columns_of(kind, harmless):
    """(name, SQL) of each column out of the payload. `harmless` is None for all of them."""
    def shown(part, fields):
        return [field for field in fields if field.role != "reserved" and (harmless is None or not is_content(kind, part, field, harmless))]
    fields, records = shown("field", kind.fields), shown("record", kind.records)
    columns = [(field.name, value_of(field, 0)) for field in fields]
    if harmless is None:
        columns += tail_texts(kind)
    if records and any(field.role == "count" for field in fields):
        columns.append(("tail_records", tail_records(kind, records)))
    return columns


def view_of(kind, lake, harmless):
    """A kind without a file has a view without rows, so a question about it is answered with 0 and not with an error."""
    pattern = os.path.join(lake, str(kind.system), str(kind.number), "*", "*.parquet")
    rows = "FROM lake_none"
    if glob.glob(pattern):
        rows += " UNION ALL BY NAME FROM read_parquet(%s, union_by_name = true)" % literal(pattern)
    columns = ["%s AS head_%s" % (name, name) for name, _ in HEAD] + ["nullif(version, 0) AS head_version"]
    names = [name.partition(" AS ")[2] for name in columns]
    for name, value in columns_of(kind, harmless):
        columns.append("%s AS %s" % (value, quoted(name)))
        names.append(quoted(name).strip('"'))
    if len(names) != len(set(names)):
        raise Stop("two columns of %s have one name" % kind.entry)
    return "CREATE VIEW %s AS\nSELECT\n    %s\nFROM (SELECT *, CASE WHEN octet_length(payload) >= %d THEN hex(payload) END AS bytes FROM (%s));\n" % (
        view_name(kind), ",\n    ".join(columns), kind.fixed, rows)


def view_name(kind):
    """shop.till, till.wide: "shop"."till__till_wide"."""
    return "%s.%s" % (quoted(kind.system_name), quoted(kind.scope.rpartition(".")[2] + "__" + kind.entry))


def macros():
    """Little-endian numbers out of hexadecimal digits. Behind the end of the bytes there is no value."""
    for scalar in ("u8", "u16", "u32", "u64"):
        digits = " || ".join("substr(bytes, 2 * (place) + %d, 2)" % (2 * index + 1) for index in reversed(range(SIZE[scalar])))
        yield "CREATE MACRO lake_%s(bytes, place) AS TRY_CAST('0x' || %s AS %s);\n" % (scalar, digits, SQL_TYPE[scalar])
    for scalar in ("i8", "i16", "i32", "i64"):
        whole = 1 << 8 * SIZE[scalar]
        plain = "CAST(lake_%s(bytes, place) AS HUGEINT)" % scalar.replace("i", "u")
        yield "CREATE MACRO lake_%s(bytes, place) AS CAST(%s - CASE WHEN %s >= %d THEN %d ELSE 0 END AS %s);\n" % (
            scalar, plain, plain, whole // 2, whole, SQL_TYPE[scalar])
    yield "CREATE MACRO lake_blob(bytes, place, count) AS unhex(substr(bytes, 2 * (place) + 1, 2 * (count)));\n"
    yield ("CREATE MACRO lake_text(bytes, place, count) AS "
           "coalesce(try(decode(lake_blob(bytes, place, count))), CAST(lake_blob(bytes, place, count) AS VARCHAR));\n")
    yield ("CREATE MACRO lake_word(bytes, place, count) AS "
           "lake_text(regexp_replace(substr(bytes, 2 * (place) + 1, 2 * (count)), '(00)+$', ''), 0, count);\n")


def sql_of(kinds, lake, harmless):
    none = ", ".join("CAST(NULL AS %s) AS %s" % (kind, name) for name, kind in HEAD + (("payload", "BLOB"), ("version", "UINTEGER")))
    names = [view_name(kind) for kind in kinds]
    if len(names) != len(set(names)):
        raise Stop("two kinds have one view name")
    schemas = sorted({kind.system_name for kind in kinds})
    return "".join(list(macros()) + ["CREATE VIEW lake_none AS SELECT %s WHERE false;\n" % none] +
                   ["CREATE SCHEMA IF NOT EXISTS %s;\n" % quoted(name) for name in schemas] +
                   [view_of(kind, lake, harmless) for kind in kinds])


def read_file(path):
    try:
        with open(path, encoding="ascii") as stream:
            return stream.read()
    except (OSError, UnicodeDecodeError):
        raise Stop("%s cannot be read" % os.path.basename(path)) from None


def main(arguments):
    if len(arguments) != 3 or arguments[2] not in ("--full", "--bare"):
        print("usage: typed.py NAMES LAKE --full|--bare", file=sys.stderr)
        return USAGE
    try:
        lake = os.path.abspath(arguments[1])
        if not os.path.isdir(lake) or re.search(r"[*?\[]", lake):
            raise Stop("LAKE is no folder, or its path holds *, ? or [")
        harmless = read_harmless(read_file(os.path.join(HERE, "harmless.txt"))) if arguments[2] == "--bare" else None
        sys.stdout.write(sql_of(read_names(read_file(arguments[0])), lake, harmless))
    except Stop as stop:
        print("typed: %s" % stop, file=sys.stderr)
        return INPUT
    return DONE


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
