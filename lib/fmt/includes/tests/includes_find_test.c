#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/includes/tests/includes_kit.h"

enum { LONG_NAME = 252, LONGEST_PATH = 255 };

static const includes_kit_file g_tree[] = {
    {"lib/a/a.h", ""}, {"lib/a/src/a.h", ""}, {"lib/a/src/part.h", ""},        {"part.h", ""},
    {"top.h", ""},     {"a.h", ""},           {"gate/ctest/ctest.h", ""}, {NULL, NULL},
};

static includes_path g_path;
static bool g_climbed;

static const char *find(const char *folder, const char *name, includes_kind kind) {
    includes_port port = includes_kit_port(g_tree);
    includes_row row = {core_str_from_cstr(name), 1, kind};
    if (!includes_find(&port, core_str_from_cstr(folder), &row, &g_path)) return "none";
    return strlen(g_path.bytes) == g_path.length ? g_path.bytes : "no end";
}

static const char *quoted(const char *folder, const char *name) {
    return find(folder, name, INCLUDES_QUOTED);
}

static void t_next_to_the_file_comes_first(ctest_t *test) {
    CHECK_EQ_STR(test, quoted("lib/a/src", "part.h"), "lib/a/src/part.h");
    CHECK_EQ_STR(test, find("lib/a/src", "part.h", INCLUDES_ANGLED), "part.h");
}

static void t_then_from_the_roots(ctest_t *test) {
    CHECK_EQ_STR(test, quoted("lib/a/src", "lib/a/a.h"), "lib/a/a.h");
    CHECK_EQ_STR(test, quoted("lib/a", "ctest/ctest.h"), "gate/ctest/ctest.h");
    CHECK_EQ_STR(test, find("lib/a", "stdint.h", INCLUDES_ANGLED), "none");
    CHECK_EQ_STR(test, quoted("", "top.h"), "top.h");
}

static void t_points_are_worked_out(ctest_t *test) {
    CHECK_EQ_STR(test, quoted("lib/a/src", "../a.h"), "lib/a/a.h");
    CHECK_EQ_STR(test, quoted("lib/a/src", "./../src//part.h"), "lib/a/src/part.h");
    CHECK_EQ_STR(test, quoted("lib", "a/src/../a.h"), "lib/a/a.h");
    CHECK_EQ_STR(test, quoted("lib", "../a.h"), "a.h");
}

static bool watch(void *context, core_str_t path) {
    bool *asked = context;
    *asked = true;
    if (core_str_find(path, core_str_from_cstr("..")) != CORE_NPOS || path.len == 0 || path.ptr[0] == '/') g_climbed = true;
    return false;
}

static void t_nothing_leaves_the_tree(ctest_t *test) {
    static const char *const names[] = {"../../../top.h", "/top.h", ".", "../..", "x"};
    bool asked = false;
    includes_port port = includes_kit_port(g_tree);
    port.context = &asked;
    port.has = watch;
    g_climbed = false;
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        includes_row row = {core_str_from_cstr(names[index]), 1, INCLUDES_QUOTED};
        CHECK(test, !includes_find(&port, core_str_from_cstr("lib/a"), &row, &g_path));
    }
    CHECK(test, asked && !g_climbed);
    CHECK_EQ_STR(test, quoted("lib/a", "../../../top.h"), "none");
    CHECK_EQ_STR(test, quoted("lib/a", "/top.h"), "none");
    CHECK_EQ_STR(test, quoted("lib/a", "."), "none");
}

static bool below_aaa(void *context, core_str_t path) {
    (void)context;
    return core_str_starts_with(path, core_str_from_cstr("aaa/"));
}

static void t_a_path_has_255_bytes(ctest_t *test) {
    static char name[LONG_NAME];
    includes_port port = includes_kit_port(g_tree);
    includes_row row = {{name, LONG_NAME - 1}, 1, INCLUDES_QUOTED};
    port.has = below_aaa;
    memset(name, 'b', sizeof name);
    CHECK(test, includes_find(&port, core_str_from_cstr("aaa"), &row, &g_path));
    CHECK_EQ_U64(test, g_path.length, LONGEST_PATH);
    row.name.len = LONG_NAME;
    CHECK(test, !includes_find(&port, core_str_from_cstr("aaa"), &row, &g_path));
}

CTEST_SUITE("includes_find",
            {"next_to_the_file_comes_first", t_next_to_the_file_comes_first},
            {"then_from_the_roots", t_then_from_the_roots},
            {"points_are_worked_out", t_points_are_worked_out},
            {"nothing_leaves_the_tree", t_nothing_leaves_the_tree},
            {"a_path_has_255_bytes", t_a_path_has_255_bytes})
