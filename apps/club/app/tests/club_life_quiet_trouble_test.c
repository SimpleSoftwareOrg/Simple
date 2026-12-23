#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_quiet_trouble_a_refused_key_after_a_quiet_day(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{QUIET_DAY, SIDE_SAYS_401, POST_NOW}}), "");
}

static void club_life_quiet_trouble_a_lost_answer_after_25_quiet_days(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{QUIET_25_DAYS, SIDE_LOSES_ANSWERS, POST_NOW, SIDE_WELL, POST_NOW}}), "");
}

static void club_life_quiet_trouble_five_failures_after_a_quiet_day_and_a_restart(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{QUIET_DAY, SIDE_SAYS_503, POST_NOW, POST_NOW, POST_NOW,
                                                       POST_NOW, POST_NOW, RESTART}}), "");
}

CTEST_SUITE("club_life_quiet_trouble",
            {"a_refused_key_after_a_quiet_day", club_life_quiet_trouble_a_refused_key_after_a_quiet_day},
            {"a_lost_answer_after_25_quiet_days", club_life_quiet_trouble_a_lost_answer_after_25_quiet_days},
            {"five_failures_after_a_quiet_day_and_a_restart", club_life_quiet_trouble_five_failures_after_a_quiet_day_and_a_restart})
