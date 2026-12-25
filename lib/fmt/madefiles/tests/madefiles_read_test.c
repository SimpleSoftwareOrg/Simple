#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/madefiles/madefiles.h"

#define GOOD_LINE "a\t//x:a\n"

enum { TEXT_ROOM = 8192, LINE_ROOM = 32, DIRTY = 0x5A };

static madefiles_table g_table;
static const madefiles_table g_empty;
static char g_text[TEXT_ROOM];
static size_t g_used;

static void add_text(core_str_t text) {
    memcpy(g_text + g_used, text.ptr, text.len);
    g_used += text.len;
}

static void add_many(char sign, size_t count) {
    memset(g_text + g_used, sign, count);
    g_used += count;
}

static core_str_t long_line(size_t path, const char *middle, size_t target) {
    g_used = 0;
    add_many('p', path);
    add_text(core_str_from_cstr(middle));
    add_many('t', target);
    add_many('\n', 1);
    return (core_str_t){g_text, g_used};
}

static core_str_t many_lines(uint32_t count, const char *end) {
    g_used = 0;
    for (uint32_t number = 0; number < count; number++) {
        char line[LINE_ROOM];
        (void)snprintf(line, sizeof line, "f%u\t//x:t%u\n", number, number);
        add_text(core_str_from_cstr(line));
    }
    add_text(core_str_from_cstr(end));
    return (core_str_t){g_text, g_used};
}

static void refused_text(ctest_t *test, core_str_t text, madefiles_fault fault, uint32_t line) {
    madefiles_refusal refusal;
    memset(&g_table, DIRTY, sizeof g_table);
    refusal = madefiles_read(text, &g_table);
    CHECK_EQ_U64(test, refusal.fault, fault);
    CHECK_EQ_U64(test, refusal.line, line);
    CHECK(test, memcmp(&g_table, &g_empty, sizeof g_table) == 0);
}

static void refused(ctest_t *test, const char *text, madefiles_fault fault, uint32_t line) {
    refused_text(test, core_str_from_cstr(text), fault, line);
}

static void accepted(ctest_t *test, core_str_t text, uint32_t count) {
    madefiles_refusal refusal;
    memset(&g_table, DIRTY, sizeof g_table);
    refusal = madefiles_read(text, &g_table);
    CHECK_EQ_U64(test, refusal.fault, MADEFILES_GOOD);
    CHECK_EQ_U64(test, refusal.line, 0);
    CHECK_EQ_U64(test, g_table.count, count);
}

static bool row_is(uint32_t index, const char *path, const char *target) {
    const madefiles_row *row = &g_table.rows[index];
    return core_str_eq(row->path, core_str_from_cstr(path)) && core_str_eq(row->target, core_str_from_cstr(target));
}

static void t_a_table_is_read_line_by_line(ctest_t *test) {
    accepted(test, core_str_from_cstr("docs/list.md\t//docs:list\ngen/\t//gen:all\ngen/notes.md\t-\ngen/wire/\t//gen:wire\n"), 4);
    CHECK(test, row_is(0, "docs/list.md", "//docs:list"));
    CHECK(test, row_is(1, "gen/", "//gen:all"));
    CHECK(test, row_is(2, "gen/notes.md", "-"));
    CHECK(test, row_is(3, "gen/wire/", "//gen:wire"));
}

static void t_an_empty_text_has_no_lines(ctest_t *test) {
    accepted(test, (core_str_t){NULL, 0}, 0);
    accepted(test, core_str_from_cstr(""), 0);
}

static void t_a_line_without_a_tab_is_named(ctest_t *test) {
    refused(test, GOOD_LINE "b //x:b\n", MADEFILES_NO_TAB, 2);
    refused(test, GOOD_LINE "\n", MADEFILES_NO_TAB, 2);
}

static void t_a_target_must_be_there(ctest_t *test) {
    refused(test, GOOD_LINE "b\t\n", MADEFILES_BAD_TARGET, 2);
    refused(test, "b\t-x\n", MADEFILES_BAD_TARGET, 1);
    refused(test, "b\t--\n", MADEFILES_BAD_TARGET, 1);
    refused(test, "b\t//x:b \n", MADEFILES_BAD_TARGET, 1);
    refused(test, "b\t//x:\tb\n", MADEFILES_BAD_TARGET, 1);
    refused(test, GOOD_LINE "b\t//x:b\r\n", MADEFILES_BAD_TARGET, 2);
    refused(test, "b\t//x:b\x7F\n", MADEFILES_BAD_TARGET, 1);
    refused(test, "b\t\xD0\xB6\n", MADEFILES_BAD_TARGET, 1);
}

static void t_a_line_that_was_cut_is_refused(ctest_t *test) {
    refused(test, GOOD_LINE "b\t//x:b", MADEFILES_CUT, 2);
    refused(test, GOOD_LINE "b", MADEFILES_CUT, 2);
}

static void t_a_path_stays_inside_the_repository(ctest_t *test) {
    static const char *const lines[] = {
        "b/../c\t//x:b\n", "..\t//x:b\n",  "../\t//x:b\n",  "./b\t//x:b\n", "b/.\t//x:b\n",   "/b\t//x:b\n",    "/\t//x:b\n",
        "b//c\t//x:b\n",   "b//\t//x:b\n", "b/./\t//x:b\n", "\t//x:b\n",    "b\x01\t//x:b\n", "b\x1F\t//x:b\n", "b\x7F\t//x:b\n",
    };
    refused(test, GOOD_LINE "../b\t//x:b\n", MADEFILES_BAD_PATH, 2);
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        refused(test, lines[index], MADEFILES_BAD_PATH, 1);
    }
}

static void t_unusual_paths_are_good(ctest_t *test) {
    static const char *const lines[] = {
        "...\t//x:a\n", "..b/c..\t//x:a\n", "b c\t//x:b\n", "\xD0\xB6/\xD0\xB6\t//x:b\n", "b\t-\n", "b\t!~\n",
    };
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        accepted(test, core_str_from_cstr(lines[index]), 1);
    }
}

static void t_a_zero_byte_is_refused(ctest_t *test) {
    static const char text[] = GOOD_LINE "b\0c\t//x:b\n";
    refused_text(test, (core_str_t){text, sizeof text - 1u}, MADEFILES_BAD_PATH, 2);
}

static void t_the_same_path_twice_is_refused(ctest_t *test) {
    refused(test, GOOD_LINE "c\t//x:c\n" GOOD_LINE, MADEFILES_TWICE, 3);
    refused(test, GOOD_LINE "c\t//x:c\na\t-\n", MADEFILES_TWICE, 3);
}

static void t_a_file_and_a_folder_are_two_paths(ctest_t *test) {
    accepted(test, core_str_from_cstr("a/\t//x:a\n" GOOD_LINE), 2);
}

static void t_the_longest_path_and_target(ctest_t *test) {
    accepted(test, long_line(MADEFILES_PATH_MOST, "\t", 1), 1);
    refused_text(test, long_line(MADEFILES_PATH_MOST + 1, "\t", 1), MADEFILES_BAD_PATH, 1);
    accepted(test, long_line(MADEFILES_PATH_MOST, "/\t", 1), 1);
    refused_text(test, long_line(MADEFILES_PATH_MOST + 1, "/\t", 1), MADEFILES_BAD_PATH, 1);
    accepted(test, long_line(1, "\t", MADEFILES_TARGET_MOST), 1);
    refused_text(test, long_line(1, "\t", MADEFILES_TARGET_MOST + 1), MADEFILES_BAD_TARGET, 1);
}

static void t_two_hundred_and_fifty_six_lines(ctest_t *test) {
    accepted(test, many_lines(MADEFILES_LINES, ""), MADEFILES_LINES);
    refused_text(test, many_lines(MADEFILES_LINES + 1, ""), MADEFILES_TOO_MANY, MADEFILES_LINES + 1);
    refused_text(test, many_lines(MADEFILES_LINES, "x"), MADEFILES_TOO_MANY, MADEFILES_LINES + 1);
}

CTEST_SUITE("madefiles_read",
            {"a_table_is_read_line_by_line", t_a_table_is_read_line_by_line},
            {"an_empty_text_has_no_lines", t_an_empty_text_has_no_lines},
            {"a_line_without_a_tab_is_named", t_a_line_without_a_tab_is_named},
            {"a_target_must_be_there", t_a_target_must_be_there},
            {"a_line_that_was_cut_is_refused", t_a_line_that_was_cut_is_refused},
            {"a_path_stays_inside_the_repository", t_a_path_stays_inside_the_repository},
            {"unusual_paths_are_good", t_unusual_paths_are_good},
            {"a_zero_byte_is_refused", t_a_zero_byte_is_refused},
            {"the_same_path_twice_is_refused", t_the_same_path_twice_is_refused},
            {"a_file_and_a_folder_are_two_paths", t_a_file_and_a_folder_are_two_paths},
            {"the_longest_path_and_target", t_the_longest_path_and_target},
            {"two_hundred_and_fifty_six_lines", t_two_hundred_and_fifty_six_lines})
