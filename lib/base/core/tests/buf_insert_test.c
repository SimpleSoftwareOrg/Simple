/* Tests for core_buf_insert of core/buf.h. Public header only. */
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"

enum { ROOM = 16, SENT = 'Z' };

static char room[ROOM + 1];

static core_buf_t filled(const char *text, size_t cap) {
    core_buf_t buf = {0};
    memset(room, SENT, sizeof room);
    core_buf_start(&buf, room, cap);
    core_buf_put_str(&buf, core_str_from_cstr(text));
    return buf;
}

static void t_bytes_go_in_at_the_front_inside_and_at_the_end(ctest_t *test) {
    core_buf_t buf = filled("bd", ROOM);
    core_buf_insert(&buf, 0, "a", 1);
    core_buf_insert(&buf, 2, "c", 1);
    core_buf_insert(&buf, 4, "ef", 2);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "abcdef");
    CHECK_EQ_U64(test, core_buf_len(&buf), 6);
    CHECK(test, !core_buf_overflow(&buf));
    core_buf_put_char(&buf, 'g');
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "abcdefg");
}

static void t_a_long_rest_moves_whole_over_itself(ctest_t *test) {
    core_buf_t buf = filled("0123456789", ROOM);
    core_buf_insert(&buf, 1, "ab", 2);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "0ab123456789");
}

static void t_the_last_byte_of_room_is_the_nul(ctest_t *test) {
    core_buf_t buf = filled("ad", 5);
    core_buf_insert(&buf, 1, "bc", 2);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "abcd");
    CHECK(test, !core_buf_overflow(&buf));
    CHECK_EQ_U64(test, (unsigned char)room[5], SENT);
    core_buf_insert(&buf, 1, "x", 1);
    CHECK(test, core_buf_overflow(&buf));
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "abcd");
}

static void refuses(ctest_t *test, size_t at, const void *bytes, size_t len) {
    core_buf_t buf = filled("ab", ROOM);
    core_buf_insert(&buf, at, bytes, len);
    CHECK(test, core_buf_overflow(&buf));
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "ab");
    core_buf_insert(&buf, 0, "c", 1);
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "ab");
}

static void t_a_refused_insert_changes_nothing_and_stays_known(ctest_t *test) {
    refuses(test, 3, "c", 1);
    refuses(test, 3, NULL, 0);
    refuses(test, 0, NULL, 1);
    refuses(test, 0, "0123456789abcdef", ROOM);
    refuses(test, 0, "c", SIZE_MAX);
}

static void t_nothing_goes_in_without_bytes_or_without_a_buffer(ctest_t *test) {
    core_buf_t buf = filled("ab", ROOM);
    core_buf_t none = {0};
    core_buf_insert(&buf, 2, NULL, 0);
    CHECK(test, !core_buf_overflow(&buf));
    CHECK_EQ_STR(test, core_buf_cstr(&buf), "ab");
    core_buf_insert(&none, 0, "a", 1);
    CHECK(test, core_buf_overflow(&none));
    core_buf_insert(NULL, 0, "a", 1);
}

CTEST_SUITE("core_buf_insert",
            {"bytes_go_in_at_the_front_inside_and_at_the_end", t_bytes_go_in_at_the_front_inside_and_at_the_end},
            {"a_long_rest_moves_whole_over_itself", t_a_long_rest_moves_whole_over_itself},
            {"the_last_byte_of_room_is_the_nul", t_the_last_byte_of_room_is_the_nul},
            {"a_refused_insert_changes_nothing_and_stays_known", t_a_refused_insert_changes_nothing_and_stays_known},
            {"nothing_goes_in_without_bytes_or_without_a_buffer", t_nothing_goes_in_without_bytes_or_without_a_buffer})
