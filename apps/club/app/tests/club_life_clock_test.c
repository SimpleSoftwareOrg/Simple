#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_clock_300_days_ahead_for_one_event(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{CLOCK_300_DAYS_AHEAD, NEW_EVENT, CLOCK_RIGHT}}), "");
}

static void club_life_clock_300_days_ahead_and_quiet(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{CLOCK_300_DAYS_AHEAD, NEW_EVENT, QUIET_HOUR, CLOCK_RIGHT,
                                                       QUIET_DAY, POST_NOW}}), "");
}

static void club_life_clock_300_days_ahead_and_a_restart(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{CLOCK_300_DAYS_AHEAD, NEW_EVENT, RESTART, CLOCK_RIGHT, RESTART}}), "");
}

static void club_life_clock_an_hour_back_and_quiet(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{CLOCK_AN_HOUR_BACK, NEW_EVENT, POST_NOW, CLOCK_RIGHT,
                                                       QUIET_HOUR, POST_NOW}}), "");
}

static void club_life_clock_unknown_and_a_restart(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{CLOCK_UNKNOWN, NEW_EVENT, RESTART, QUIET_HOUR, CLOCK_RIGHT,
                                                       POST_NOW}}), "");
}

static void club_life_clock_unknown_and_no_key(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{KEY_GONE, POST_NOW, CLOCK_UNKNOWN, KEY_BACK, CLOCK_RIGHT}}), "");
}

CTEST_SUITE("club_life_clock",
            {"300_days_ahead_for_one_event", club_life_clock_300_days_ahead_for_one_event},
            {"300_days_ahead_and_quiet", club_life_clock_300_days_ahead_and_quiet},
            {"300_days_ahead_and_a_restart", club_life_clock_300_days_ahead_and_a_restart},
            {"an_hour_back_and_quiet", club_life_clock_an_hour_back_and_quiet},
            {"unknown_and_a_restart", club_life_clock_unknown_and_a_restart},
            {"unknown_and_no_key", club_life_clock_unknown_and_no_key})
