#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_quiet_an_hour_then_a_day(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{QUIET_HOUR, POST_NOW, QUIET_DAY, POST_NOW}}), "");
}

static void club_life_quiet_25_days(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{QUIET_25_DAYS, POST_NOW}}), "");
}

static void club_life_quiet_a_waiting_post_through_a_quiet_time_and_a_restart(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, RESTART, QUIET_HOUR, QUIET_DAY}}), "");
}

CTEST_SUITE("club_life_quiet",
            {"an_hour_then_a_day", club_life_quiet_an_hour_then_a_day},
            {"25_days", club_life_quiet_25_days},
            {"a_waiting_post_through_a_quiet_time_and_a_restart", club_life_quiet_a_waiting_post_through_a_quiet_time_and_a_restart})
