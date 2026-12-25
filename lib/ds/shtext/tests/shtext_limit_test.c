#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shtext/tests/shtext_kit.h"

enum { WHOLE = 1 << 24, HEAVY_SMALL = 1000, HEAVY_LARGE = 20000 };

static shtext_kit_said g_said;
static char g_big[SHTEXT_INPUT + 1];

static void t_the_largest_input_is_read(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    memset(g_big, 'x', sizeof g_big);
    shtext_kit_run(&(shtext_kit_asked){"tr\037-d\037x", {g_big, SHTEXT_INPUT}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.output_length, 0);
    shtext_kit_run(&(shtext_kit_asked){"tr\037-d\037x", {g_big, SHTEXT_INPUT + 1u}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
    shtext_kit_run(&(shtext_kit_asked){"uniq\037-d", {g_big, SHTEXT_INPUT}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.output_length, 0);
    shtext_kit_run(&(shtext_kit_asked){"uniq\037-d", {g_big, SHTEXT_INPUT + 1u}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
}

static void t_a_million_lines_are_sorted(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    memset(g_big, '\n', SHTEXT_LINES + 1u);
    shtext_kit_run(&(shtext_kit_asked){"sort", {g_big, SHTEXT_LINES}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.output_length, SHTEXT_LINES);
    shtext_kit_run(&(shtext_kit_asked){"sort", {g_big, SHTEXT_LINES + 1u}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
}

static void t_the_longest_space_fits(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    g_big[0] = 'a';
    memset(g_big + 1, 'x', SHTEXT_SPACE - 1u);
    shtext_kit_run(&(shtext_kit_asked){"sed\037s/a/bb/", {g_big, SHTEXT_SPACE - 1u}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.output_length, SHTEXT_SPACE);
    shtext_kit_run(&(shtext_kit_asked){"sed\037s/a/bb/", {g_big, SHTEXT_SPACE}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
}

static void t_a_million_finds_in_one_line(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    memset(g_big, 'a', SHTEXT_LINES);
    g_big[SHTEXT_LINES] = '\n';
    shtext_kit_run(&(shtext_kit_asked){"sed\037s/a/b/g", {g_big, SHTEXT_LINES + 1u}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.output_length, SHTEXT_LINES + 1u);
    CHECK(test, g_said.output[0] == 'b' && g_said.output[SHTEXT_LINES - 1u] == 'b' && g_said.output[SHTEXT_LINES] == '\n');
}

static void t_a_heavy_line_is_not_ours(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    memset(g_big, 'x', HEAVY_LARGE);
    shtext_kit_run(&(shtext_kit_asked){"sed\037-E\037s/x*y|x/z/g", {g_big, HEAVY_SMALL}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, g_said.output_length, HEAVY_SMALL);
    CHECK(test, g_said.output[0] == 'z' && g_said.output[HEAVY_SMALL - 1u] == 'z');
    shtext_kit_run(&(shtext_kit_asked){"sed\037-E\037s/x*y|x/z/g", {g_big, HEAVY_LARGE}, WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_NOT_OURS);
}

static void t_a_huge_sort_key_stops_at_line_end(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    shtext_kit_run(&(shtext_kit_asked){"sort\037-k\037999999999999999999", core_str_from_cstr("b\na\n"), WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "a\nb\n");
    shtext_kit_run(&(shtext_kit_asked){"sort\037-t:\037-k\037999999999999999999", core_str_from_cstr("b:1\na:2\n"), WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "a:2\nb:1\n");
}

CTEST_SUITE(
    "shtext_limit",
    {"the_largest_input_is_read", t_the_largest_input_is_read},
    {"a_million_lines_are_sorted", t_a_million_lines_are_sorted},
    {"the_longest_space_fits", t_the_longest_space_fits},
    {"a_million_finds_in_one_line", t_a_million_finds_in_one_line},
    {"a_heavy_line_is_not_ours", t_a_heavy_line_is_not_ours},
    {"a_huge_sort_key_stops_at_line_end", t_a_huge_sort_key_stops_at_line_end}
)
