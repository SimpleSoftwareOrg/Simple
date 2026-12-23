#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_mark_destination(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{NEW_EVENT, POST_THE_EVENT, NEW_DESTINATION, QUIET_HOUR}}), "");
}

static void club_life_mark_destination_of_a_written_post(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, NEW_DESTINATION, QUIET_HOUR, QUIET_HOUR}}), "");
}

static void club_life_mark_route_off(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{NEW_EVENT, POST_THE_EVENT, ROUTE_OFF, QUIET_HOUR}}), "");
}

static void club_life_mark_zone(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{NEW_EVENT, POST_THE_EVENT, NEW_ZONE, QUIET_HOUR}}), "");
}

static void club_life_mark_zone_of_a_written_post(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{POST_IN_AN_HOUR, NEW_ZONE, QUIET_HOUR, QUIET_HOUR}}), "");
}

CTEST_SUITE("club_life_mark",
            {"destination", club_life_mark_destination},
            {"destination_of_a_written_post", club_life_mark_destination_of_a_written_post},
            {"route_off", club_life_mark_route_off},
            {"zone", club_life_mark_zone},
            {"zone_of_a_written_post", club_life_mark_zone_of_a_written_post})
