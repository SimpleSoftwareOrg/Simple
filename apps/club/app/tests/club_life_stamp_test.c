#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_stamp_one_event_stamped_300_days_ahead(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{NEW_EVENT_STAMPED_300_DAYS_AHEAD}}), "");
}

static void club_life_stamp_one_event_stamped_ahead_and_quiet(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{QUIET_DAY, NEW_EVENT_STAMPED_300_DAYS_AHEAD, QUIET_DAY}}), "");
}

CTEST_SUITE("club_life_stamp",
            {"one_event_stamped_300_days_ahead", club_life_stamp_one_event_stamped_300_days_ahead},
            {"one_event_stamped_ahead_and_quiet", club_life_stamp_one_event_stamped_ahead_and_quiet})
