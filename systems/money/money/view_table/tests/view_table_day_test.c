#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"

static void mark_day(int32_t day, uint8_t state) {
    table_test_book.days[0] = (uint16_t)((uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u +
                                         (state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u));
    table_test_book.n_days = state == 0 ? 0 : 1;
}

static void setup_day_table(void) {
    table_test_reset();
    (void)table_test_line("Music", MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    table_test_vat(0u, 0u, MONEY_COSTS_INCOME_ALL);
    table_test_sales_add(TABLE_TEST_FIRST + 2, 1600, 0);
}

static void t_open_and_till_days_have_no_row_but_night_day_does(ctest_t *test) {
    const char *nights;
    setup_day_table();
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 10);
    nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 10, VIEW_TABLE_PART_NIGHTS);
    CHECK(test, !table_test_says(nights, "2027-01-03"));
    mark_day(TABLE_TEST_FIRST + 2, MONEY_COSTS_DAY_IS_TILL);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 10);
    nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 10, VIEW_TABLE_PART_NIGHTS);
    CHECK(test, !table_test_says(nights, "2027-01-03"));
    mark_day(TABLE_TEST_FIRST + 2, MONEY_COSTS_DAY_IS_NIGHT);
    table_test_reckon(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 10);
    nights = table_test_written(TABLE_TEST_FIRST, TABLE_TEST_FIRST + 10, VIEW_TABLE_PART_NIGHTS);
    CHECK(test, table_test_says(nights, "2027-01-03"));
}

CTEST_SUITE("view_table_day",
            {"open_and_till_days_have_no_row_but_night_day_does",
             t_open_and_till_days_have_no_row_but_night_day_does})
