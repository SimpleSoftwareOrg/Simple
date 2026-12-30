#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/reqtime/row/timerow.h"

static timerow made_row(void) {
    timerow row;
    memset(&row, 0, sizeof row);
    row.kind = TIMEROW_CALL;
    row.ended = TIMEROW_WHOLE;
    row.status = 200;
    row.began_us = 1800000000123456;
    row.whole_us = 4200;
    timerow_name(&row, core_str_from_cstr("calendar.upcoming"));
    timerow_seal(&row);
    return row;
}

static void t_a_sealed_row_is_read_back(ctest_t *test) {
    const timerow row = made_row();
    unsigned char bytes[TIMEROW_BYTES];
    timerow found;
    memcpy(bytes, &row, sizeof bytes);
    CHECK(test, timerow_read(bytes, &found));
    CHECK_EQ_MEM(test, &found, sizeof found, &row, sizeof row);
    CHECK_EQ_STR(test, timerow_kind_name(found.kind), "call");
    CHECK_EQ_STR(test, timerow_end_name(found.ended), "whole");
}

static void t_a_row_with_any_byte_changed_is_no_row(ctest_t *test) {
    const timerow row = made_row();
    timerow found;
    for (size_t place = 0; place < TIMEROW_BYTES; place++) {
        unsigned char bytes[TIMEROW_BYTES];
        memcpy(bytes, &row, sizeof bytes);
        bytes[place] ^= 1u;
        CHECK(test, !timerow_read(bytes, &found));
    }
}

static void t_a_name_with_a_foreign_sign_is_other(ctest_t *test) {
    static const char *const foreign[] = {"a b", "someone@example.org", "Name", "a\"b", "a,b", "a\nb"};
    timerow row = made_row();
    for (size_t index = 0; index < sizeof foreign / sizeof foreign[0]; index++) {
        timerow_name(&row, core_str_from_cstr(foreign[index]));
        CHECK_EQ_MEM(test, row.name, row.name_bytes, "other", 5);
    }
}

static void t_a_long_name_is_cut_and_an_old_one_leaves_nothing(ctest_t *test) {
    static const char LONG[] = "abcdefghijklmnopqrstuvwxyz0123456789-more";
    timerow row = made_row();
    timerow_name(&row, core_str_from_cstr(LONG));
    CHECK_EQ_MEM(test, row.name, row.name_bytes, LONG, TIMEROW_NAME_BYTES);
    timerow_name(&row, core_str_from_cstr("x"));
    CHECK_EQ_U64(test, row.name_bytes, 1);
    for (size_t place = 1; place < TIMEROW_NAME_BYTES; place++) CHECK(test, row.name[place] == 0);
}

static void t_a_sealed_row_of_no_known_kind_is_no_row(ctest_t *test) {
    static unsigned char bytes[TIMEROW_BYTES];
    static timerow found;
    timerow row = made_row();
    row.kind = TIMEROW_KINDS;
    timerow_seal(&row);
    memcpy(bytes, &row, sizeof bytes);
    CHECK(test, !timerow_read(bytes, &found));
    row = made_row();
    row.name_bytes = TIMEROW_NAME_BYTES + 1;
    timerow_seal(&row);
    memcpy(bytes, &row, sizeof bytes);
    CHECK(test, !timerow_read(bytes, &found));
    CHECK_EQ_STR(test, timerow_kind_name(TIMEROW_KINDS), "other");
    CHECK_EQ_STR(test, timerow_end_name(0), "other");
}

CTEST_SUITE("timerow",
            {"a_sealed_row_is_read_back", t_a_sealed_row_is_read_back},
            {"a_row_with_any_byte_changed_is_no_row", t_a_row_with_any_byte_changed_is_no_row},
            {"a_name_with_a_foreign_sign_is_other", t_a_name_with_a_foreign_sign_is_other},
            {"a_long_name_is_cut_and_an_old_one_leaves_nothing", t_a_long_name_is_cut_and_an_old_one_leaves_nothing},
            {"a_sealed_row_of_no_known_kind_is_no_row", t_a_sealed_row_of_no_known_kind_is_no_row})
