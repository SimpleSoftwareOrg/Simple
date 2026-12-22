#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_restart_no_key_and_a_crash(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{KEY_GONE, POST_NOW, CRASH, KEY_BACK, RESTART}}), "");
}

static void club_life_restart_a_refused_key_and_a_restart(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_SAYS_401, POST_NOW, RESTART, SIDE_WELL, RESTART}}), "");
}

static void club_life_restart_a_lost_answer_and_a_crash(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_LOSES_ANSWERS, POST_NOW, CRASH, SIDE_WELL, POST_NOW}}), "");
}

static void club_life_restart_switched_off_and_a_restart(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SWITCH_OFF, POST_NOW, RESTART, SWITCH_ON}}), "");
}

static void club_life_restart_the_server_is_down_for_half_an_hour(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, SERVER_DOWN_HALF_AN_HOUR,
                                                       SERVER_DOWN_HALF_AN_HOUR, POST_NOW}}), "");
}

CTEST_SUITE("club_life_restart",
            {"no_key_and_a_crash", club_life_restart_no_key_and_a_crash},
            {"a_refused_key_and_a_restart", club_life_restart_a_refused_key_and_a_restart},
            {"a_lost_answer_and_a_crash", club_life_restart_a_lost_answer_and_a_crash},
            {"switched_off_and_a_restart", club_life_restart_switched_off_and_a_restart},
            {"the_server_is_down_for_half_an_hour", club_life_restart_the_server_is_down_for_half_an_hour})
