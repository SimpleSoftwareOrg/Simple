#include "ctest/ctest.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/new/tests/nightfake.h"

enum { OCTOBER = 1824944400, MARCH = 1806195600, MINUTE_S = 60, FIRST = -20, LAST = 40, STEP = 10 };

static void check_night(ctest_t *test, int64_t change_utc, int32_t silent_from, int32_t minutes) {
    nightfake_night night = {change_utc, silent_from * MINUTE_S, minutes * MINUTE_S};
    CHECK_EQ_I64(test, nightfake_run(&night), PARITY_NEW_OK);
    CHECK(test, nightfake_had_room());
    CHECK(test, (nightfake_refused() > 0) == (minutes > 0));
    CHECK_EQ_U64(test, nightfake_stored(), NIGHTFAKE_RECEIPTS);
    CHECK_EQ_U64(test, nightfake_stored_once(), NIGHTFAKE_RECEIPTS);
}

static void check_gaps(ctest_t *test, int64_t change_utc, int32_t minutes) {
    for (int32_t from = FIRST; from <= LAST; from += STEP) check_night(test, change_utc, from, minutes);
}

static void t_the_repeated_hour_without_a_gap(ctest_t *test) { check_night(test, OCTOBER, 0, 0); }
static void t_the_repeated_hour_with_a_gap_of_20_minutes(ctest_t *test) { check_gaps(test, OCTOBER, 20); }
static void t_the_repeated_hour_with_a_gap_of_30_minutes(ctest_t *test) { check_gaps(test, OCTOBER, 30); }
static void t_the_repeated_hour_with_a_gap_of_40_minutes(ctest_t *test) { check_gaps(test, OCTOBER, 40); }
static void t_the_lost_hour_without_a_gap(ctest_t *test) { check_night(test, MARCH, 0, 0); }
static void t_the_lost_hour_with_a_gap_of_20_minutes(ctest_t *test) { check_gaps(test, MARCH, 20); }
static void t_the_lost_hour_with_a_gap_of_40_minutes(ctest_t *test) { check_gaps(test, MARCH, 40); }

CTEST_SUITE("new_icash_clock",
            {"the_repeated_hour_without_a_gap", t_the_repeated_hour_without_a_gap},
            {"the_repeated_hour_with_a_gap_of_20_minutes", t_the_repeated_hour_with_a_gap_of_20_minutes},
            {"the_repeated_hour_with_a_gap_of_30_minutes", t_the_repeated_hour_with_a_gap_of_30_minutes},
            {"the_repeated_hour_with_a_gap_of_40_minutes", t_the_repeated_hour_with_a_gap_of_40_minutes},
            {"the_lost_hour_without_a_gap", t_the_lost_hour_without_a_gap},
            {"the_lost_hour_with_a_gap_of_20_minutes", t_the_lost_hour_with_a_gap_of_20_minutes},
            {"the_lost_hour_with_a_gap_of_40_minutes", t_the_lost_hour_with_a_gap_of_40_minutes})
