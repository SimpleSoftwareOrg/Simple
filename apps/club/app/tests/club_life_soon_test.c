#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_soon_clock_back_then_right_leaves_at_once(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{CLOCK_AN_HOUR_BACK, POST_NOW, CLOCK_RIGHT}}), "");
}

CTEST_SUITE("club_life_soon",
            {"clock_back_then_right_leaves_at_once", club_life_soon_clock_back_then_right_leaves_at_once})
