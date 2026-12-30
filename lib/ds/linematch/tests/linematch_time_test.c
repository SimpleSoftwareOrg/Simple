#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/linematch/tests/linematch_kit.h"

enum { LETTERS = 100000, NASTY_STEPS = 11, FIRST_LETTERS = 1000 };

static char line[LETTERS + 1];

static bool visits(size_t length, uint64_t *visited) {
    uint64_t before = linematch_kit_memory()->visited;
    bool found = linematch_kit_find((core_str_t){line, length}, 0);
    *visited = linematch_kit_memory()->visited - before;
    return found;
}

static void t_a_nasty_pattern_ends_in_time(ctest_t *test) {
    uint64_t visited = 0;
    memset(line, 'a', LETTERS);
    line[LETTERS] = 'b';
    CHECK_EQ_U64(test, linematch_kit_read("(a*)*b", "E"), LINEMATCH_GOOD);
    CHECK_EQ_U64(test, linematch_kit_program()->step_count, NASTY_STEPS);
    CHECK(test, !visits(LETTERS, &visited));
    CHECK_EQ_U64(test, visited, 900008);
    CHECK(test, visits(LETTERS + 1, &visited));
    CHECK_EQ_U64(test, linematch_kit_memory()->found[0], 0);
    CHECK_EQ_U64(test, linematch_kit_memory()->found[1], LETTERS + 1);
    CHECK_EQ_U64(test, visited, 900018);
    CHECK(test, visited <= (uint64_t)NASTY_STEPS * (LETTERS + 2));
}

static void t_no_step_is_walked_twice_at_one_place(ctest_t *test) {
    uint64_t visited = 0;
    memcpy(line, "aa", 2);
    CHECK_EQ_U64(test, linematch_kit_read("(\\ba)+$", "E"), LINEMATCH_GOOD);
    CHECK(test, !visits(2, &visited));
    CHECK_EQ_U64(test, visited, 10);
}

static void t_a_beginning_text_is_looked_for_first(ctest_t *test) {
    uint64_t visited = 0;
    memset(line, 'x', FIRST_LETTERS);
    memcpy(line + FIRST_LETTERS, "needle", 6);
    CHECK_EQ_U64(test, linematch_kit_read("needle", "E"), LINEMATCH_GOOD);
    CHECK(test, visits(FIRST_LETTERS + 6, &visited));
    CHECK_EQ_U64(test, linematch_kit_memory()->found[0], FIRST_LETTERS);
    CHECK_EQ_U64(test, linematch_kit_memory()->found[1], FIRST_LETTERS + 6);
    CHECK(test, visited < 100);
    CHECK(test, !visits(FIRST_LETTERS, &visited));
    CHECK_EQ_U64(test, visited, 0);
}

static void expect_place(ctest_t *test, const char *pattern, uint32_t begin, uint32_t end) {
    CHECK_EQ_U64(test, linematch_kit_read(pattern, "E"), LINEMATCH_GOOD);
    CHECK(test, linematch_kit_find(core_str_from_cstr("baa"), 0));
    CHECK_EQ_U64(test, linematch_kit_memory()->found[0], begin);
    CHECK_EQ_U64(test, linematch_kit_memory()->found[1], end);
}

static void t_a_long_life_mixes_nothing(ctest_t *test) {
    expect_place(test, "a+", 1, 3);
    expect_place(test, "b", 0, 1);
    expect_place(test, "a+", 1, 3);
}

CTEST_SUITE("linematch_time", {"a_nasty_pattern_ends_in_time", t_a_nasty_pattern_ends_in_time},
            {"no_step_is_walked_twice_at_one_place", t_no_step_is_walked_twice_at_one_place},
            {"a_beginning_text_is_looked_for_first", t_a_beginning_text_is_looked_for_first},
            {"a_long_life_mixes_nothing", t_a_long_life_mixes_nothing})
