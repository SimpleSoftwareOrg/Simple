#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/tests/checkfigures_kit.h"

enum { ROWS = 8, FIRST = 1000 };

static void fill(ctest_t *test, uint32_t rows) {
    for (uint32_t index = 0; index < rows; index++) {
        CHECK_EQ_U64(test, checkfigures_kit_put_check(FIRST + index, index % 3), CHECKFIGURES_APPLIED);
    }
}

static void refused(ctest_t *test, checkfigures_rc answer, checkfigures_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, checkfigures_kit_unchanged());
}

static void t_a_full_table_refuses_and_changes_nothing(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    fill(test, ROWS);
    CHECK_EQ_U64(test, checkfigures_count(rows, ROWS), ROWS);
    checkfigures_kit_remember();
    refused(test, checkfigures_kit_put_check(FIRST + ROWS, 0), CHECKFIGURES_FULL);
    refused(test, checkfigures_kit_put_check(FIRST, 1), CHECKFIGURES_FULL);
    refused(test, checkfigures_kit_miss(), CHECKFIGURES_FULL);
    refused(test, checkfigures_kit_put_check(FIRST, 0), CHECKFIGURES_REPEATED);
}

static void t_a_full_table_still_counts_what_it_knows(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    fill(test, ROWS);
    month.check = FIRST;
    month.corner = 0;
    month.runs = 401;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_miss(rows, ROWS, FIRST, 0), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_row(FIRST, 0).runs, 401);
    CHECK_EQ_U64(test, checkfigures_kit_row(FIRST, 0).misses, 1);
}

static void t_a_check_has_a_row_for_each_corner(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    checkfigures_kit_put_check(CHECKFIGURES_KIT_CHECK, CHECKFIGURES_KIT_CORNER);
    checkfigures_kit_put_check(CHECKFIGURES_KIT_CHECK, UINT32_MAX);
    checkfigures_kit_put_check(CHECKFIGURES_KIT_CHECK + 1, CHECKFIGURES_KIT_CORNER);
    checkfigures_kit_miss();
    checkfigures_kit_back();
    CHECK_EQ_U64(test, checkfigures_count(rows, ROWS), 3);
    CHECK_EQ_U64(test, checkfigures_kit_look().misses, 1);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 400);
    CHECK_EQ_U64(test, checkfigures_kit_row(CHECKFIGURES_KIT_CHECK, UINT32_MAX).misses, 0);
    CHECK_EQ_U64(test, checkfigures_kit_row(CHECKFIGURES_KIT_CHECK, UINT32_MAX).back_runs, 0);
    CHECK_EQ_U64(test, checkfigures_kit_row(CHECKFIGURES_KIT_CHECK + 1, CHECKFIGURES_KIT_CORNER).misses, 0);
    CHECK(test, checkfigures_find(rows, ROWS, CHECKFIGURES_KIT_CHECK, 0) == NULL);
    CHECK(test, checkfigures_find(rows, ROWS, 0, 0) == NULL);
}

static void t_a_row_answers_only_for_its_check_and_corner(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(1);
    checkfigures_kit_put_check(FIRST, 3);
    checkfigures_kit_remember();
    CHECK(test, checkfigures_find(rows, 1, FIRST, 3) == rows);
    CHECK(test, checkfigures_find(rows, 1, FIRST, 4) == NULL);
    CHECK(test, checkfigures_find(rows, 1, FIRST + 1, 3) == NULL);
    refused(test, checkfigures_miss(rows, 1, FIRST, 4), CHECKFIGURES_FULL);
    refused(test, checkfigures_back(rows, 1, FIRST, 4), CHECKFIGURES_NO_SUCH_ROW);
}

static void t_rows_stand_in_the_order_they_came(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    for (uint32_t index = 0; index < ROWS; index++) {
        CHECK_EQ_U64(test, checkfigures_count(rows, ROWS), index);
        checkfigures_kit_put_check(FIRST - index, index);
    }
    for (uint32_t index = 0; index < ROWS; index++) CHECK_EQ_U64(test, rows[index].check, FIRST - index);
}

static void t_a_table_without_rows_is_full(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(0);
    checkfigures_kit_remember();
    refused(test, checkfigures_kit_put_check(FIRST, 0), CHECKFIGURES_FULL);
    refused(test, checkfigures_kit_miss(), CHECKFIGURES_FULL);
    refused(test, checkfigures_kit_back(), CHECKFIGURES_NO_SUCH_ROW);
    CHECK_EQ_U64(test, checkfigures_count(rows, 0), 0);
}

static void t_the_largest_table_holds_65535_rows(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(CHECKFIGURES_KIT_ROWS);
    fill(test, CHECKFIGURES_ROWS_MOST);
    CHECK_EQ_U64(test, checkfigures_count(rows, CHECKFIGURES_KIT_ROWS), CHECKFIGURES_ROWS_MOST);
    CHECK_EQ_U64(test, checkfigures_kit_put_check(FIRST - 1, 0), CHECKFIGURES_FULL);
    CHECK_EQ_U64(test, rows[CHECKFIGURES_ROWS_MOST].check, 0);
    for (uint32_t index = 0; index < CHECKFIGURES_ROWS_MOST; index++) {
        CHECK_EQ_U64(test, checkfigures_kit_row(FIRST + index, index % 3).check, FIRST + index);
    }
    CHECK(test, checkfigures_kit_outside_untouched());
}

static void t_nothing_is_written_outside_the_rows(ctest_t *test) {
    for (uint32_t capacity = 1; capacity <= ROWS; capacity++) {
        checkfigures_kit_begin(capacity);
        fill(test, capacity);
        CHECK_EQ_U64(test, checkfigures_kit_put_check(FIRST + capacity, 0), CHECKFIGURES_FULL);
        CHECK(test, checkfigures_kit_outside_untouched());
    }
}

CTEST_SUITE("checkfigures_table",
            {"a_full_table_refuses_and_changes_nothing", t_a_full_table_refuses_and_changes_nothing},
            {"a_full_table_still_counts_what_it_knows", t_a_full_table_still_counts_what_it_knows},
            {"a_check_has_a_row_for_each_corner", t_a_check_has_a_row_for_each_corner},
            {"a_row_answers_only_for_its_check_and_corner", t_a_row_answers_only_for_its_check_and_corner},
            {"rows_stand_in_the_order_they_came", t_rows_stand_in_the_order_they_came},
            {"a_table_without_rows_is_full", t_a_table_without_rows_is_full},
            {"the_largest_table_holds_65535_rows", t_the_largest_table_holds_65535_rows},
            {"nothing_is_written_outside_the_rows", t_nothing_is_written_outside_the_rows})
