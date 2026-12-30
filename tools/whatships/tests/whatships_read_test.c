#include <stddef.h>

#include "ctest/ctest.h"
#include "tools/whatships/tests/whatships_kit.h"

static whatships_shot shot;

static uint32_t line_refused(const char *rows) {
    return whatships_read(whatships_kit_text(0, rows), &shot);
}

static uint32_t raw_line_refused(const char *text) {
    return whatships_read(core_str_from_cstr(text), &shot);
}

static void t_a_whole_file_is_read(ctest_t *test) {
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\nroom 7\npart - lib/x:x b\npart tally lib/x:x b\napp edge c\nroom 0\n"), 0);
    CHECK_EQ_U64(test, shot.app_count, 2);
    CHECK_EQ_U64(test, shot.part_count, 2);
    CHECK_EQ_U64(test, shot.apps[0].room_bytes, 12);
    CHECK_EQ_U64(test, shot.apps[0].systems, 1);
    CHECK_EQ_U64(test, shot.apps[0].digest.bytes[31], 0xaa);
    CHECK_EQ_U64(test, shot.apps[1].first, 2);
    CHECK_EQ_U64(test, shot.apps[1].count, 0);
}

static void t_a_file_that_was_cut_off_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, raw_line_refused(""), 1);
    CHECK_EQ_U64(test, raw_line_refused("ships 1 0123456789012345678901234567890123456789"), 1);
    CHECK_EQ_U64(test, raw_line_refused("ships 1 0123456789012345678901234567890123456789\n"), 2);
    CHECK_EQ_U64(test, raw_line_refused("ships 1 0123456789012345678901234567890123456789\nend\n"), 2);
    CHECK_EQ_U64(test, line_refused("app demo a\n"), 3);
}

static void t_a_wrong_first_line_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, raw_line_refused("ships 2 0123456789012345678901234567890123456789\n"), 1);
    CHECK_EQ_U64(test, raw_line_refused("ships 1 012345678901234567890123456789012345678A\n"), 1);
    CHECK_EQ_U64(test, raw_line_refused("ships 1 01234567890123456789012345678901234567\n"), 1);
}

static void t_a_wrong_row_is_named_by_its_line(ctest_t *test) {
    CHECK_EQ_U64(test, line_refused("room 5\n"), 2);
    CHECK_EQ_U64(test, line_refused("app demo 0\n"), 2);
    CHECK_EQ_U64(test, line_refused("app demo g\n"), 2);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom -5\n"), 3);
    CHECK_EQ_U64(test, line_refused("app demo a\npart - lib/x:x b\n"), 3);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\npart - lib/x b\n"), 4);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\npart - //lib/x:x b\n"), 4);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\npart  lib/x:x b\n"), 4);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\npart - lib/x:x b\nroom 5\n"), 5);
}

static void t_rows_out_of_order_are_refused(ctest_t *test) {
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\napp club b\n"), 4);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\napp demo b\n"), 4);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\npart - lib/x:x b\npart - lib/x:x b\n"), 5);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 5\npart tally lib/x:x b\npart - lib/y:y b\n"), 5);
}

static void t_a_sum_of_rooms_never_wraps(ctest_t *test) {
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 18446744073709551614\nroom 1\n"), 0);
    CHECK_EQ_U64(test, shot.apps[0].room_bytes, UINT64_MAX);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 18446744073709551615\nroom 1\n"), 4);
    CHECK_EQ_U64(test, line_refused("app demo a\nroom 18446744073709551616\n"), 3);
}

CTEST_SUITE("whatships_read",
            {"a_whole_file_is_read", t_a_whole_file_is_read},
            {"a_file_that_was_cut_off_is_refused", t_a_file_that_was_cut_off_is_refused},
            {"a_wrong_first_line_is_refused", t_a_wrong_first_line_is_refused},
            {"a_wrong_row_is_named_by_its_line", t_a_wrong_row_is_named_by_its_line},
            {"rows_out_of_order_are_refused", t_rows_out_of_order_are_refused},
            {"a_sum_of_rooms_never_wraps", t_a_sum_of_rooms_never_wraps})
