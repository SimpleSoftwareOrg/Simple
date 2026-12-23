#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_stop_the_side_is_broken_once(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_SAYS_503, POST_NOW, SIDE_WELL, POST_NOW}}), "");
}

static void club_life_stop_five_failures_in_a_row(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_LOSES_ANSWERS, POST_NOW, POST_NOW, POST_NOW, POST_NOW,
                                                       POST_NOW, POST_NOW}}), "");
}

static void club_life_stop_switched_off_and_on(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SWITCH_OFF, POST_NOW, SWITCH_ON, POST_NOW}}), "");
}

static void club_life_stop_a_waiting_post_is_taken_back(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{NEW_EVENT, SIDE_SAYS_401, POST_THE_EVENT, POST_NOW,
                                                       WITHDRAW_THE_POST, CANCEL_THE_EVENT}}), "");
}

CTEST_SUITE("club_life_stop",
            {"the_side_is_broken_once", club_life_stop_the_side_is_broken_once},
            {"five_failures_in_a_row", club_life_stop_five_failures_in_a_row},
            {"switched_off_and_on", club_life_stop_switched_off_and_on},
            {"a_waiting_post_is_taken_back", club_life_stop_a_waiting_post_is_taken_back})
