#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

enum { FILLED = 0xEE };

static monthcheck_list list;

static int32_t first_month(void) {
    monthcheck_inputs inputs = monthcheck_world_inputs();
    return monthcheck_first_month(&inputs);
}

static void t_the_months_of_2000_to_2099_are_numbered_in_order(ctest_t *test) {
    int32_t month_day = world_day("2000-01-01");
    for (int32_t number = 0; number < 1200; number++) {
        CHECK_EQ_I64(test, monthcheck_month_index(month_day), number);
        month_day = eutime_month_next(month_day);
    }
    CHECK_EQ_I64(test, month_day, world_day("2100-01-01"));
    CHECK_EQ_I64(test, monthcheck_month_index(month_day), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("1999-12-01")), -1);
}

static void t_a_day_inside_a_month_has_no_number(ctest_t *test) {
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2026-11-02")), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2026-11-30")), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(world_day("2099-12-31")), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(0), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(INT32_MIN), -1);
    CHECK_EQ_I64(test, monthcheck_month_index(INT32_MAX), -1);
}

static bool filled(const uint8_t *bytes, uint32_t from, uint32_t until) {
    for (uint32_t index = from; index < until; index++) {
        if (bytes[index] != FILLED) return false;
    }
    return true;
}

static void t_a_month_takes_four_bytes_of_a_subject_the_low_one_first(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    memset(subject, FILLED, sizeof subject);
    monthcheck_subject_month(subject, 1, 0x01020304);
    CHECK(test, filled(subject, 0, 1) && filled(subject, 5, 16));
    CHECK_EQ_U64(test, subject[1], 4);
    CHECK_EQ_U64(test, subject[2], 3);
    CHECK_EQ_U64(test, subject[3], 2);
    CHECK_EQ_U64(test, subject[4], 1);
}

static void t_a_month_never_leaves_its_subject(ctest_t *test) {
    uint8_t subject[BOOKS_SUBJECT_BYTES + 4];
    memset(subject, FILLED, sizeof subject);
    monthcheck_subject_month(subject, 14, 0x01020304);
    CHECK(test, filled(subject, 0, 14) && filled(subject, 16, 20));
    CHECK_EQ_U64(test, subject[14], 4);
    CHECK_EQ_U64(test, subject[15], 3);
}

static void t_the_books_begin_with_the_account_opened_first(ctest_t *test) {
    world_reset();
    CHECK_EQ_I64(test, first_month(), 0);
    CHECK(test, world_account("2026-10-15", NULL) == 1);
    CHECK_EQ_I64(test, first_month(), world_day("2026-10-01"));
    CHECK(test, world_account("2026-12-01", NULL) == 2);
    CHECK_EQ_I64(test, first_month(), world_day("2026-10-01"));
    CHECK(test, world_account("2026-09-30", NULL) == 3);
    CHECK_EQ_I64(test, first_month(), world_day("2026-09-01"));
    CHECK(test, world_account("2026-11-01", NULL) == 4);
    CHECK_EQ_I64(test, first_month(), world_day("2026-09-01"));
}

static void t_an_account_without_an_opening_day_does_not_begin_the_books(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-10-15", NULL) == 1 && world_account("2026-11-15", NULL) == 2);
    world_now()->bankbook.book.accounts[0].opened_day = 0;
    CHECK_EQ_I64(test, first_month(), world_day("2026-11-01"));
    world_now()->bankbook.book.accounts[1].opened_day = 0;
    CHECK_EQ_I64(test, first_month(), 0);
}

static void check_target_days(ctest_t *test) {
    static const char *const days[MONTHCHECK_ITEMS] = {"2026-12-03", "2026-12-08", "2026-12-05",
                                                       "2026-12-09", "2026-12-09", "2026-12-05",
                                                       "2026-12-05", "2026-12-09", "2026-12-10"};
    for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) {
        CHECK_EQ_I64(test, list.items[index].target_day, world_day(days[index]));
    }
}

static void t_each_item_has_its_day_in_the_next_month(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, world_check("2026-11-01", "2026-12-20", &list));
    check_target_days(test);
    world_reset();
    CHECK(test, world_account("2026-12-01", NULL) == 1);
    CHECK(test, world_check("2026-11-01", "2026-12-20", &list));
    check_target_days(test);
}

static void t_a_month_before_the_books_asks_for_nothing(ctest_t *test) {
    world_reset();
    CHECK(test, world_account("2026-12-01", NULL) == 1);
    CHECK(test, world_check("2026-11-01", "2026-12-20", &list));
    for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) {
        CHECK_EQ_U64(test, list.items[index].state, MONTHCHECK_BEFORE_BOOKS);
        CHECK_EQ_U64(test, list.items[index].code, MONTHCHECK_CODE_NONE);
    }
    CHECK_EQ_I64(test, list.month_day, world_day("2026-11-01"));
    CHECK_EQ_U64(test, list.ready, 0);
    CHECK_EQ_U64(test, list.closed, 0);
    CHECK_EQ_U64(test, list.changed, 0);
}

CTEST_SUITE("monthcheck_calendar",
            {"the_months_of_2000_to_2099_are_numbered_in_order", t_the_months_of_2000_to_2099_are_numbered_in_order},
            {"a_day_inside_a_month_has_no_number", t_a_day_inside_a_month_has_no_number},
            {"a_month_takes_four_bytes_of_a_subject_the_low_one_first",
             t_a_month_takes_four_bytes_of_a_subject_the_low_one_first},
            {"a_month_never_leaves_its_subject", t_a_month_never_leaves_its_subject},
            {"the_books_begin_with_the_account_opened_first", t_the_books_begin_with_the_account_opened_first},
            {"an_account_without_an_opening_day_does_not_begin_the_books",
             t_an_account_without_an_opening_day_does_not_begin_the_books},
            {"each_item_has_its_day_in_the_next_month", t_each_item_has_its_day_in_the_next_month},
            {"a_month_before_the_books_asks_for_nothing", t_a_month_before_the_books_asks_for_nothing})
