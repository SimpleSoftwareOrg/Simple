#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_missed_switch_on_a_set_up_club(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_switch(true));
}

static void club_life_missed_switched_off_a_due_post_stands_in_waiting(ctest_t *test) {
    char post[CLUB_LIFE_POST_CHARS];
    club_life_missed_switch_on_a_set_up_club(test);
    CHECK(test, club_life_compose("held", CLUB_LIFE_DAY_S, post));
    CHECK(test, club_life_approve(post));
    CHECK(test, club_life_switch(false));
    CHECK(test, club_life_schedule(post, 120));
    CHECK(test, club_life_pass(240));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0);
    CHECK(test, club_life_told("\"action\":\"waiting\"", post));
}

static void club_life_missed_server_down_for_three_hours(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, SERVER_DOWN_3_HOURS}}), "");
}

static void club_life_missed_clock_ahead_over_the_due_time(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, CLOCK_300_DAYS_AHEAD, QUIET_HOUR, CLOCK_RIGHT, QUIET_HOUR}}), "");
}

static void club_life_missed_clock_unknown_until_too_late(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, CLOCK_UNKNOWN, QUIET_HOUR, QUIET_HOUR, CLOCK_RIGHT}}), "");
}

CTEST_SUITE("club_life_missed",
            {"server_down_for_three_hours", club_life_missed_server_down_for_three_hours},
            {"clock_ahead_over_the_due_time", club_life_missed_clock_ahead_over_the_due_time},
            {"clock_unknown_until_too_late", club_life_missed_clock_unknown_until_too_late},
            {"switched_off_a_due_post_stands_in_waiting", club_life_missed_switched_off_a_due_post_stands_in_waiting})
