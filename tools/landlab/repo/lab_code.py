"""The files of the made-up project: 24 small C packages in three levels, a table made by a program, and one protected file."""

import hashlib
import string

MASK = 0xFFFFFFFF
BASES, MIDS, TOPS, ROWS = 8, 8, 6, 16

HEADER = string.Template("""#ifndef LAB_${NAME}_H
#define LAB_${NAME}_H

#include <stdint.h>

uint32_t ${name}_of(uint32_t number);
${more}
#endif
""")

BASE = string.Template("""#include "lib/base/$name/$name.h"

uint32_t ${name}_of(uint32_t number) { return number * ${times}u + ${plus}u; }

uint32_t ${name}_part(void) { return ${part}u; }
""")

JOINED = string.Template("""#include "lib/$level/$name/$name.h"

#include "lib/$below/$left/$left.h"
#include "lib/$below/$right/$right.h"

uint32_t ${name}_of(uint32_t number) { return $sum; }
""")

TEST = string.Template("""#include "ctest/ctest.h"
#include "lib/$level/$name/$name.h"
${includes}
static void t_known_values(ctest_t *test) {
    CHECK_EQ_U64(test, ${name}_of(${first}u), ${first_value}u);
    CHECK_EQ_U64(test, ${name}_of(${second}u), ${second_value}u);
}
${functions}
CTEST_SUITE("$name", { "known_values", t_known_values }${rows})
""")

PACKAGE = string.Template("""load("@gate//rules:c.bzl", "c_library", "c_test")

c_library(
    name = "$name",
    srcs = ["$name.c"],
    headers = ["$name.h"],
    deps = [$deps],
    visibility = ["PUBLIC"],
)

c_test(name = "${name}_test", srcs = ["${name}_test.c"], deps = [":$name"$more_deps])
""")

ONE_TEST = string.Template("""#include "ctest/ctest.h"
$includes
static void t_$name(ctest_t *test) { CHECK(test, $holds); }

CTEST_SUITE("$name", { "$name", t_$name })
""")

TURN_HEADER = """#ifndef LAB_TURN_H
#define LAB_TURN_H

#include <stdbool.h>
#include <stdint.h>

bool turn_is_red(const char *name, uint32_t reds, uint32_t runs);

#endif
"""

TURN = """#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#include "lib/lab/turn/turn.h"

enum { TURN_PATH_BYTES = 256, TURN_FILE_MODE = 0644 };

static uint32_t turn_next(const char *name) {
    char path[TURN_PATH_BYTES];
    int length = snprintf(path, sizeof path, "/landlab/%s", name);
    int file = length > 0 && length < TURN_PATH_BYTES ? open(path, O_WRONLY | O_APPEND | O_CREAT, TURN_FILE_MODE) : -1;
    off_t place = 0;
    if (file < 0) return 0;
    if (write(file, "x", 1) == 1) place = lseek(file, 0, SEEK_CUR);
    (void)close(file);
    return place > 0 ? (uint32_t)place : 0;
}

bool turn_is_red(const char *name, uint32_t reds, uint32_t runs) {
    uint32_t turn = turn_next(name);
    return turn != 0 && turn * reds % runs < reds;
}
"""

TABLE_HEADER = string.Template("""#ifndef LAB_TABLE_H
#define LAB_TABLE_H

#include <stdint.h>

enum { TABLE_ROWS = 16, TABLE_FACTOR = $factor };

extern const uint32_t table_rows[TABLE_ROWS];

#endif
""")

TABLE_MAKE = """#include <inttypes.h>
#include <stdio.h>

#include "lib/gen/table/table.h"

int main(void) {
    (void)printf("#include \\"lib/gen/table/table.h\\"\\n\\nconst uint32_t table_rows[TABLE_ROWS] = {\\n");
    for (uint32_t row = 0; row < TABLE_ROWS; row++) (void)printf("    %" PRIu32 "u,\\n", row * row * TABLE_FACTOR);
    return printf("};\\n") == 3 ? 0 : 1;
}
"""

TABLE_TEST = """#include "ctest/ctest.h"
#include "lib/gen/table/table.h"

static void t_the_table_is_fresh(ctest_t *test) {
    for (uint32_t row = 0; row < TABLE_ROWS; row++) CHECK_EQ_U64(test, table_rows[row], row * row * TABLE_FACTOR);
}

CTEST_SUITE("table_fresh", { "the_table_is_fresh", t_the_table_is_fresh })
"""

TABLE_PACKAGE = """load("@gate//rules:c.bzl", "c_binary", "c_library", "c_test")

c_library(name = "rule", srcs = [], headers = ["table.h"], visibility = ["PUBLIC"])

c_library(name = "table", srcs = ["table_rows.c"], exported_deps = [":rule"], visibility = ["PUBLIC"])

c_binary(name = "make", srcs = ["make_main.c"], deps = [":rule"])

c_test(name = "table_fresh_test", srcs = ["table_fresh_test.c"], deps = [":table"])
"""


def c_test_line(name, deps):
    return '\nc_test(name = "%s", srcs = ["%s.c"], deps = [%s])\n' % (name, name, ", ".join('"%s"' % dep for dep in deps))


def include(level, name):
    return '#include "lib/%s/%s/%s.h"\n' % (level, name, name)


def label(level, name):
    return "//lib/%s/%s:%s" % (level, name, name)


class Lab:
    """All values come from the number, by a digest and never by chance, so they are the same with every Python."""

    def __init__(self, number):
        self.number = number

    def drawn(self, name, most):
        """A number from 1 to most."""
        return int.from_bytes(hashlib.sha256(b"%d/%s" % (self.number, name.encode())).digest()[:8], "big") % most + 1

    def value(self, level, place, number):
        if level == "base":
            return (number * self.drawn("times%d" % place, 9999) + self.drawn("plus%d" % place, 9999)) & MASK
        below = "base" if level == "mid" else "mid"
        left = self.value(below, place, number)
        if level == "mid":
            return left ^ self.value(below, place % BASES + 1, (number + 1) & MASK)
        return (left + self.value(below, place % MIDS + 1, number)) & MASK

    def library(self, level, place, part=0):
        name = "%s_%d" % (level, place)
        if level == "base":
            return BASE.substitute(name=name, times=self.drawn("times%d" % place, 9999), plus=self.drawn("plus%d" % place, 9999), part=part)
        below = "base" if level == "mid" else "mid"
        left, right = "%s_%d" % (below, place), "%s_%d" % (below, place % 8 + 1)
        words = "%s_of(number) ^ %s_of(number + 1u)" if level == "mid" else "%s_of(number) + %s_of(number)"
        return JOINED.substitute(level=level, name=name, below=below, left=left, right=right, sum=words % (left, right))

    def test(self, level, place, includes="", functions="", rows="", wrong=0):
        name = "%s_%d" % (level, place)
        first, second = self.drawn(name + "first", 999), self.drawn(name + "second", 999999)
        return TEST.substitute(level=level, name=name, includes=includes, functions=functions, rows=rows, first=first, second=second,
                               first_value=(self.value(level, place, first) + wrong) & MASK, second_value=self.value(level, place, second))

    def package(self, level, place, more=()):
        name = "%s_%d" % (level, place)
        below = {"base": None, "mid": "base", "top": "mid"}[level]
        deps = [label(below, "%s_%d" % (below, one)) for one in (place, place % 8 + 1)] if below else []
        return PACKAGE.substitute(name=name, deps=", ".join('"%s"' % dep for dep in deps), more_deps="".join(', "%s"' % dep for dep in more))

    def folder(self, level, place):
        """The four files of one package."""
        name = "%s_%d" % (level, place)
        parts = place in (6, 7) and level == "mid"
        more = "uint32_t %s_part(void);\n" % name if level == "base" else ""
        extra = {"includes": include("base", "base_7"), "rows": ', { "parts", t_parts }',
                 "functions": "\nstatic void t_parts(ctest_t *test) { CHECK_EQ_U64(test, base_7_part(), 0u); }\n"} if parts else {}
        return {"BUCK": self.package(level, place, [label("base", "base_7")] if parts else []),
                name + ".h": HEADER.substitute(name=name, NAME=name.upper(), more=more),
                name + ".c": self.library(level, place), name + "_test.c": self.test(level, place, **extra)}

    def table(self, factor):
        rows = "".join("    %du,\n" % (row * row * factor) for row in range(ROWS))
        return '#include "lib/gen/table/table.h"\n\nconst uint32_t table_rows[TABLE_ROWS] = {\n%s};\n' % rows

    def files(self):
        """Every file of the good state that is not copied, by path."""
        found = {}
        for level, count in (("base", BASES), ("mid", MIDS), ("top", TOPS)):
            for place in range(1, count + 1):
                for name, text in self.folder(level, place).items():
                    found["lib/%s/%s_%d/%s" % (level, level, place, name)] = text
        found.update(self.special())
        return found

    def special(self):
        factor = self.drawn("factor", 999)
        old = ONE_TEST.substitute(name="old_count_test", includes=include("lab", "turn"), holds='!turn_is_red("old-count", 1u, 20u)')
        pair = ONE_TEST.substitute(name="pair_test", includes=include("base", "base_1") + include("base", "base_8"),
                                   holds="base_1_part() + base_8_part() < 2u")
        turn = ONE_TEST.substitute(name="turn_test", includes=include("lab", "turn"), holds='!turn_is_red("no-such-folder/x", 1u, 1u)')
        return {
            "lib/base/base_3/BUCK": self.package("base", 3) + c_test_line("old_count_test", [label("lab", "turn")]),
            "lib/base/base_3/old_count_test.c": old,
            "lib/top/top_6/BUCK": self.package("top", 6) + c_test_line("pair_test", [label("base", "base_1"), label("base", "base_8")]),
            "lib/top/top_6/pair_test.c": pair,
            "lib/lab/turn/BUCK": PACKAGE.substitute(name="turn", deps="", more_deps=""),
            "lib/lab/turn/turn.h": TURN_HEADER, "lib/lab/turn/turn.c": TURN, "lib/lab/turn/turn_test.c": turn,
            "lib/gen/table/BUCK": TABLE_PACKAGE, "lib/gen/table/table.h": TABLE_HEADER.substitute(factor=factor),
            "lib/gen/table/table_rows.c": self.table(factor), "lib/gen/table/make_main.c": TABLE_MAKE,
            "lib/gen/table/table_fresh_test.c": TABLE_TEST,
            "tools/madefiles.tsv": "lib/gen/table/table_rows.c\t//lib/gen/table:make\n",
            "tools/allowed.txt": "lib/top/top_1\n", "tools/guard/files.tsv": "tools/allowed.txt\tlines_open\n",
            "README.md": "# A made-up project\n\nIt was made by a program to try the landing order. Nothing in it is of use.\n"}
