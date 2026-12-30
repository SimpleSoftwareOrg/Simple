#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/tests/textdiff_kit.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { ROOM = 2097152, OTHER_NUMBERS = 100000, FEW_LINES = 3000, LIFT = 9000, TAIL = 10 };

typedef struct expected {
    uint32_t added;
    uint32_t removed;
    const char *head;
} expected;

static char g_rooms[4][ROOM];
static char g_large[TEXTDIFF_BYTES_MOST];

static core_str_t repeat(uint32_t room, uint32_t count, const char *last) {
    core_buf_t into;
    (void)core_buf_init(&into, g_rooms[room], ROOM);
    for (uint32_t line = 0; line < count; line++) core_buf_put_str(&into, core_str_from_cstr("x\n"));
    core_buf_put_str(&into, core_str_from_cstr(last));
    return core_buf_str(&into);
}

static void put_number(core_buf_t *into, uint32_t number) {
    core_buf_put_u64(into, number);
    core_buf_put_char(into, '\n');
}

static core_str_t numbers(uint32_t room, uint32_t first, uint32_t count) {
    core_buf_t into;
    (void)core_buf_init(&into, g_rooms[room], ROOM);
    for (uint32_t line = 0; line < count; line++) put_number(&into, first + line);
    return core_buf_str(&into);
}

static core_str_t swapped_pairs(uint32_t room, uint32_t pairs) {
    core_buf_t into;
    (void)core_buf_init(&into, g_rooms[room], ROOM);
    for (uint32_t line = 0; line < 2u * pairs; line++) put_number(&into, line ^ 1u);
    return core_buf_str(&into);
}

static void check_change(ctest_t *test, core_str_t old_text, core_str_t new_text, const expected *wanted) {
    static const char names[] = "--- a/old\n+++ b/new\n";
    textdiff_ask ask = textdiff_kit_ask(old_text, new_text);
    core_buf_t patch;
    core_buf_t applied;
    (void)core_buf_init(&patch, g_rooms[2], ROOM);
    (void)core_buf_init(&applied, g_rooms[3], ROOM);
    CHECK_EQ_U64(test, textdiff_kit_write(&ask, &patch), TEXTDIFF_CHANGED);
    CHECK_EQ_U64(test, textdiff_kit_counts().added, wanted->added);
    CHECK_EQ_U64(test, textdiff_kit_counts().removed, wanted->removed);
    CHECK(test, core_str_starts_with(core_str_from_cstr(g_rooms[2] + strlen(names)), core_str_from_cstr(wanted->head)));
    CHECK(test, textdiff_kit_apply(old_text, core_buf_str(&patch), &applied));
    CHECK(test, core_str_eq(core_buf_str(&applied), new_text));
}

static void check_refused(ctest_t *test, core_str_t old_text, core_str_t new_text, textdiff_answer wanted) {
    textdiff_ask ask = textdiff_kit_ask(old_text, new_text);
    core_buf_t into;
    (void)core_buf_init(&into, g_rooms[2], ROOM);
    CHECK_EQ_U64(test, textdiff_kit_write(&ask, &into), wanted);
    CHECK_EQ_U64(test, core_buf_len(&into), 0);
    CHECK_EQ_U64(test, textdiff_kit_counts().added, 0);
    CHECK_EQ_U64(test, textdiff_kit_counts().removed, 0);
}

static void t_a_text_has_65536_lines_at_most(ctest_t *test) {
    core_str_t small = core_str_from_cstr("x\n");
    core_str_t most = repeat(0, TEXTDIFF_LINES_MOST, "");
    core_str_t other = repeat(1, TEXTDIFF_LINES_MOST - 1, "y\n");
    check_change(test, most, other, &(expected){1, 1, "@@ -65533,4 +65533,4 @@ x\n x\n x\n x\n-x\n+y\n"});
    most = numbers(0, 0, TEXTDIFF_LINES_MOST);
    other = numbers(1, OTHER_NUMBERS, TEXTDIFF_LINES_MOST);
    check_change(test, most, other, &(expected){TEXTDIFF_LINES_MOST, TEXTDIFF_LINES_MOST, "@@ -1,65536 +1,65536 @@\n"});
    most = repeat(0, TEXTDIFF_LINES_MOST, "x\n");
    check_refused(test, most, small, TEXTDIFF_TOO_MANY_LINES);
    check_refused(test, small, most, TEXTDIFF_TOO_MANY_LINES);
    most = repeat(0, TEXTDIFF_LINES_MOST, "a");
    check_refused(test, most, small, TEXTDIFF_TOO_MANY_LINES);
}

static void t_a_text_of_more_than_16_mib_is_refused(ctest_t *test) {
    core_str_t small = core_str_from_cstr("x\n");
    core_str_t too_long = {.ptr = small.ptr, .len = 16777217};
    core_str_t most = {.ptr = g_large, .len = sizeof g_large};
    textdiff_ask ask = textdiff_kit_ask(small, most);
    static textdiff diff;
    check_refused(test, too_long, small, TEXTDIFF_TOO_LONG);
    check_refused(test, small, too_long, TEXTDIFF_TOO_LONG);
    memset(g_large, 'x', sizeof g_large);
    CHECK_EQ_U64(test, textdiff_begin(&diff, &ask), TEXTDIFF_CHANGED);
    CHECK_EQ_U64(test, textdiff_stat(&diff).added, 1);
}

static void check_swapped(ctest_t *test, uint32_t pairs, uint32_t count) {
    core_str_t old_text = numbers(0, 0, 2u * pairs);
    core_str_t new_text = swapped_pairs(1, pairs);
    check_change(test, old_text, new_text, &(expected){count, count, "@@ -1,"});
}

static void t_behind_the_limit_the_rest_is_removed_and_added(ctest_t *test) {
    check_swapped(test, 512, 512);
    CHECK(test, core_str_starts_with(core_str_from_cstr(g_rooms[2]), core_str_from_cstr("--- a/old\n+++ b/new\n@@ -1,1024 +1,1024 @@\n")));
    check_swapped(test, 513, 514);
    check_swapped(test, 600, 688);
}

static core_str_t pairs_and_a_tail(uint32_t room, uint32_t pairs, uint32_t exchange, const char *last) {
    core_buf_t into;
    (void)core_buf_init(&into, g_rooms[room], ROOM);
    for (uint32_t line = 0; line < 2u * pairs; line++) put_number(&into, line ^ exchange);
    for (uint32_t line = 0; line < TAIL; line++) put_number(&into, OTHER_NUMBERS + line);
    core_buf_put_str(&into, core_str_from_cstr(last));
    return core_buf_str(&into);
}

static void check_tail(ctest_t *test, uint32_t pairs, uint32_t count) {
    core_str_t old_text = pairs_and_a_tail(0, pairs, 0, "old\n");
    core_str_t new_text = pairs_and_a_tail(1, pairs, 1, "new\n");
    check_change(test, old_text, new_text, &(expected){count, count, "@@ -1,"});
}

static void t_equal_lines_are_found_behind_1024_edits(ctest_t *test) {
    check_tail(test, 512, 512 + 1);
    check_tail(test, 513, 512 + 2 + TAIL + 1);
}

static void t_lines_of_one_side_cost_no_work(ctest_t *test) {
    core_str_t old_text = numbers(0, 0, FEW_LINES);
    core_buf_t into;
    (void)core_buf_init(&into, g_rooms[1], ROOM);
    for (uint32_t line = 0; line < FEW_LINES; line++) put_number(&into, line % 2u == 0 ? line + LIFT : line);
    check_change(test, old_text, core_buf_str(&into), &(expected){1500, 1500, "@@ -1,3000 +1,3000 @@\n"});
}

CTEST_SUITE("textdiff_limit", {"a_text_has_65536_lines_at_most", t_a_text_has_65536_lines_at_most},
            {"a_text_of_more_than_16_mib_is_refused", t_a_text_of_more_than_16_mib_is_refused},
            {"behind_the_limit_the_rest_is_removed_and_added", t_behind_the_limit_the_rest_is_removed_and_added},
            {"equal_lines_are_found_behind_1024_edits", t_equal_lines_are_found_behind_1024_edits},
            {"lines_of_one_side_cost_no_work", t_lines_of_one_side_cost_no_work})
