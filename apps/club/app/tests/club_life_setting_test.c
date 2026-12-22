#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_setting_picture_base(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{NEW_EVENT_WITH_A_PICTURE, POST_THE_EVENT, NEW_PICTURE_BASE, QUIET_HOUR}}), "");
}

CTEST_SUITE("club_life_setting",
            {"picture_base", club_life_setting_picture_base})
