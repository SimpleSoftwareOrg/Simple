#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_failure_the_key_is_missing(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{KEY_GONE, POST_NOW}}), "");
}

static void club_life_failure_the_key_is_missing_only_before_the_post_is_due(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, KEY_GONE, KEY_BACK, QUIET_HOUR, POST_NOW}}), "");
}

static void club_life_failure_the_side_refuses_the_key(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_SAYS_401, POST_NOW, POST_NOW}}), "");
}

static void club_life_failure_the_side_forbids_the_channel(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_SAYS_403, POST_NOW}}), "");
}

CTEST_SUITE("club_life_failure",
            {"the_key_is_missing", club_life_failure_the_key_is_missing},
            {"the_key_is_missing_only_before_the_post_is_due", club_life_failure_the_key_is_missing_only_before_the_post_is_due},
            {"the_side_refuses_the_key", club_life_failure_the_side_refuses_the_key},
            {"the_side_forbids_the_channel", club_life_failure_the_side_forbids_the_channel})
