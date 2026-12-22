#include <string.h>

#include "ctest/ctest.h"
#include "tools/e2e/app/src/new_lines.h"

enum { ROOM_BYTES = 512 };

static char split_room[ROOM_BYTES];
static char joined_room[ROOM_BYTES];
static char changed[ROOM_BYTES];

static const char one_reply[] =
    "1 0 {\"tools\":[{\"name\":\"a\",\"description\":\"A.\\\\u000a- b: B.\\\\u000a- c: C.\",\"inputSchema\":{\"properties\":"
    "{\"action\":{\"type\":\"string\"},\"day\":{\"type\":\"string\"}}}},{\"name\":\"d\"}]}\n2 0 end\n";

static const char one_reply_in_lines[] =
    "1 0 {\"tools\":[\n {\"name\":\"a\",\"description\":\"A.\n \\\\u000a- b: B.\n \\\\u000a- c: C.\n \",\"inputSchema\":{\"properties\":"
    "{\"action\":{\"type\":\"string\"},\n \"day\":{\"type\":\"string\"}}}},\n {\"name\":\"d\"}]}\n2 0 end\n";

static bool split_into(const char *text, size_t capacity) {
    core_buf_t into;
    return core_buf_init(&into, split_room, capacity) && new_lines_split(core_str_from_cstr(text), &into);
}

static bool join_into(const char *lines, size_t capacity) {
    core_buf_t into;
    return core_buf_init(&into, joined_room, capacity) && new_lines_join(core_str_from_cstr(lines), &into);
}

static void t_a_tool_an_action_and_an_argument_each_start_a_line(ctest_t *test) {
    CHECK(test, split_into(one_reply, ROOM_BYTES));
    CHECK_EQ_STR(test, split_room, one_reply_in_lines);
}

static void t_joined_lines_are_the_reply_byte_for_byte(ctest_t *test) {
    CHECK(test, join_into(one_reply_in_lines, ROOM_BYTES));
    CHECK_EQ_STR(test, joined_room, one_reply);
}

static void t_a_changed_byte_in_the_lines_is_a_changed_byte_in_the_reply(ctest_t *test) {
    for (size_t index = 0; index < sizeof one_reply - 1u; index++) {
        memcpy(changed, one_reply, sizeof one_reply);
        changed[index] = changed[index] == '#' ? '%' : '#';
        if (split_into(changed, ROOM_BYTES)) CHECK(test, strcmp(split_room, one_reply_in_lines) != 0);
    }
}

static void t_a_text_that_holds_the_break_itself_is_refused(ctest_t *test) {
    CHECK(test, !split_into("one\n two", ROOM_BYTES));
    CHECK(test, split_into("one\ntwo \n", ROOM_BYTES));
    CHECK_EQ_STR(test, split_room, "one\ntwo \n");
}

static void t_a_text_that_does_not_fit_is_refused(ctest_t *test) {
    CHECK(test, split_into("},\"a", 7));
    CHECK_EQ_STR(test, split_room, "},\n \"a");
    CHECK(test, !split_into("},\"a", 6));
    CHECK(test, join_into("ab\n c", 4));
    CHECK(test, !join_into("ab\n c", 3));
}

static void t_nothing_to_read_or_nowhere_to_write_is_refused(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, split_room, sizeof split_room));
    CHECK(test, !new_lines_split((core_str_t){NULL, 1}, &into));
    CHECK(test, !new_lines_join((core_str_t){NULL, 1}, &into));
    CHECK(test, new_lines_split((core_str_t){NULL, 0}, &into));
    CHECK(test, !new_lines_split(core_str_from_cstr("a"), NULL));
    CHECK(test, !new_lines_join(core_str_from_cstr("a"), NULL));
}

CTEST_SUITE("new_lines",
            {"a_tool_an_action_and_an_argument_each_start_a_line", t_a_tool_an_action_and_an_argument_each_start_a_line},
            {"joined_lines_are_the_reply_byte_for_byte", t_joined_lines_are_the_reply_byte_for_byte},
            {"a_changed_byte_in_the_lines_is_a_changed_byte_in_the_reply",
             t_a_changed_byte_in_the_lines_is_a_changed_byte_in_the_reply},
            {"a_text_that_holds_the_break_itself_is_refused", t_a_text_that_holds_the_break_itself_is_refused},
            {"a_text_that_does_not_fit_is_refused", t_a_text_that_does_not_fit_is_refused},
            {"nothing_to_read_or_nowhere_to_write_is_refused", t_nothing_to_read_or_nowhere_to_write_is_refused})
