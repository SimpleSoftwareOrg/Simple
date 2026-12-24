#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkfigures/checkfigures.h"
#include "lib/ds/checkfigures/tests/checkfigures_kit.h"

enum { ROWS = 8, FALLING = 9 };

static checkfigures_totals g_smaller[FALLING];

static void refused(ctest_t *test, checkfigures_rc answer, checkfigures_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK(test, checkfigures_kit_unchanged());
}

static void check_month(ctest_t *test, const checkfigures_row *row) {
    CHECK_EQ_U64(test, row->processor_ms, UINT64_C(5000000000));
    CHECK_EQ_U64(test, row->wait_ms, UINT64_C(6000000000));
    CHECK_EQ_U64(test, row->runs, 400);
    CHECK_EQ_U64(test, row->reds, 60);
    CHECK_EQ_U64(test, row->catches, 30);
    CHECK_EQ_U64(test, row->false_alarms, 20);
    CHECK_EQ_U64(test, row->unsteady, 7);
    CHECK_EQ_U64(test, row->left_out, 11);
    CHECK_EQ_U64(test, row->first_day, 100);
    CHECK_EQ_U64(test, row->last_day, 130);
}

static void t_the_same_totals_twice_change_nothing(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_row row;
    checkfigures_kit_begin(ROWS);
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    row = checkfigures_kit_look();
    check_month(test, &row);
    checkfigures_kit_remember();
    refused(test, checkfigures_kit_put(&month), CHECKFIGURES_REPEATED);
}

static void t_smaller_totals_are_refused(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_kit_begin(ROWS);
    checkfigures_kit_put(&month);
    checkfigures_kit_remember();
    for (uint32_t index = 0; index < FALLING; index++) g_smaller[index] = month;
    g_smaller[0].runs--;
    g_smaller[1].reds--;
    g_smaller[2].catches--;
    g_smaller[3].false_alarms--;
    g_smaller[4].unsteady--;
    g_smaller[5].left_out--;
    g_smaller[6].processor_ms--;
    g_smaller[7].wait_ms--;
    g_smaller[8].last_day--;
    for (uint32_t index = 0; index < FALLING; index++) {
        refused(test, checkfigures_kit_put(&g_smaller[index]), CHECKFIGURES_SMALLER);
        g_smaller[index].first_day++;
        refused(test, checkfigures_kit_put(&g_smaller[index]), CHECKFIGURES_SMALLER);
    }
}

static void t_a_day_that_was_not_sent_repairs_itself(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_totals later = month;
    checkfigures_row row;
    checkfigures_kit_begin(ROWS);
    checkfigures_kit_put(&month);
    later.runs = 900;
    later.catches = 31;
    later.last_day = 133;
    CHECK_EQ_U64(test, checkfigures_kit_put(&later), CHECKFIGURES_APPLIED);
    row = checkfigures_kit_look();
    CHECK_EQ_U64(test, row.runs, 900);
    CHECK_EQ_U64(test, row.catches, 31);
    CHECK_EQ_U64(test, row.reds, 60);
    CHECK_EQ_U64(test, row.last_day, 133);
}

static void t_the_first_day_is_the_one_of_the_last_totals(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_kit_begin(ROWS);
    checkfigures_kit_put(&month);
    month.first_day = 98;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().first_day, 98);
    month.first_day = 99;
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().first_day, 99);
}

static void t_a_new_version_starts_again_and_keeps_its_misses(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_totals fresh = {.check = month.check, .version = month.version - 1u, .corner = month.corner, .runs = 2, .first_day = 131, .last_day = 131};
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    checkfigures_row row;
    checkfigures_kit_put(&month);
    CHECK_EQ_U64(test, checkfigures_kit_miss(), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_miss(), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_back(), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_put(&fresh), CHECKFIGURES_NEW_VERSION);
    row = checkfigures_kit_look();
    CHECK_EQ_U64(test, row.version, fresh.version);
    CHECK_EQ_U64(test, row.runs, 2);
    CHECK_EQ_U64(test, row.reds + row.catches + row.false_alarms + row.unsteady + row.left_out, 0);
    CHECK_EQ_U64(test, row.processor_ms + row.wait_ms, 0);
    CHECK_EQ_U64(test, row.first_day, 131);
    CHECK_EQ_U64(test, row.back_runs, 0);
    CHECK_EQ_U64(test, row.misses, 2);
    CHECK_EQ_U64(test, checkfigures_count(rows, ROWS), 1);
}

static void t_the_runs_at_the_return_stay_until_the_next_one(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_kit_begin(ROWS);
    checkfigures_kit_put(&month);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 0);
    CHECK_EQ_U64(test, checkfigures_kit_back(), CHECKFIGURES_APPLIED);
    month.runs = 450;
    checkfigures_kit_put(&month);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 400);
    CHECK_EQ_U64(test, checkfigures_kit_back(), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().back_runs, 450);
    CHECK_EQ_U64(test, checkfigures_kit_look().runs, 450);
}

static void t_a_miss_before_the_first_totals_is_kept(ctest_t *test) {
    checkfigures_totals month = checkfigures_kit_month();
    checkfigures_row row;
    checkfigures_kit_begin(ROWS);
    CHECK_EQ_U64(test, checkfigures_kit_miss(), CHECKFIGURES_APPLIED);
    row = checkfigures_kit_look();
    CHECK_EQ_U64(test, row.misses, 1);
    CHECK_EQ_U64(test, checkfigures_most(&row), CHECKFIGURES_NOT_KNOWN);
    CHECK_EQ_U64(test, checkfigures_kit_put(&month), CHECKFIGURES_APPLIED);
    CHECK_EQ_U64(test, checkfigures_kit_look().misses, 1);
}

static void t_misses_stop_at_the_largest_number(ctest_t *test) {
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    checkfigures_kit_miss();
    rows[0].misses = UINT32_MAX - 1u;
    checkfigures_kit_miss();
    checkfigures_kit_miss();
    CHECK_EQ_U64(test, checkfigures_kit_look().misses, UINT32_MAX);
}

static void t_what_is_missing_is_refused(ctest_t *test) {
    checkfigures_totals no_check = checkfigures_kit_month();
    checkfigures_totals no_version = no_check;
    checkfigures_row *rows = checkfigures_kit_begin(ROWS);
    no_check.check = 0;
    no_version.version = 0;
    checkfigures_kit_remember();
    refused(test, checkfigures_kit_put(&no_check), CHECKFIGURES_INCOMPLETE);
    refused(test, checkfigures_kit_put(&no_version), CHECKFIGURES_INCOMPLETE);
    refused(test, checkfigures_miss(rows, ROWS, 0, 1), CHECKFIGURES_INCOMPLETE);
    refused(test, checkfigures_back(rows, ROWS, 0, 0), CHECKFIGURES_NO_SUCH_ROW);
    refused(test, checkfigures_kit_back(), CHECKFIGURES_NO_SUCH_ROW);
}

CTEST_SUITE("checkfigures_put",
            {"the_same_totals_twice_change_nothing", t_the_same_totals_twice_change_nothing},
            {"smaller_totals_are_refused", t_smaller_totals_are_refused},
            {"a_day_that_was_not_sent_repairs_itself", t_a_day_that_was_not_sent_repairs_itself},
            {"the_first_day_is_the_one_of_the_last_totals", t_the_first_day_is_the_one_of_the_last_totals},
            {"a_new_version_starts_again_and_keeps_its_misses", t_a_new_version_starts_again_and_keeps_its_misses},
            {"the_runs_at_the_return_stay_until_the_next_one", t_the_runs_at_the_return_stay_until_the_next_one},
            {"a_miss_before_the_first_totals_is_kept", t_a_miss_before_the_first_totals_is_kept},
            {"misses_stop_at_the_largest_number", t_misses_stop_at_the_largest_number},
            {"what_is_missing_is_refused", t_what_is_missing_is_refused})
