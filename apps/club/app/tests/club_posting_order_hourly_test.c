#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum { CLUB_HOURLY_MOVE_BEYOND_THE_WINDOW = 11, CLUB_HOURLY_DAYS_UNTIL_INSIDE = 3, CLUB_HOURLY_DAYS_AHEAD = 300 };

static void club_hourly_set_wall(int64_t wall) {
    hostsim_wall_set(&club_sim_host, wall);
}

static void club_hourly_one_post_goes_out_once(ctest_t *test) {
    CHECK_EQ_U64(test, club_order_sends(), 0);
    CHECK_EQ_U64(test, club_order_approve_all(), 1);
    CHECK(test, club_order_wait(CLUB_ORDER_DAY_S));
    CHECK_EQ_U64(test, club_order_sends(), 1);
    CHECK(test, club_sim_stopped());
}

static void club_hourly_t_a_clock_moved_between_two_ticks_does_not_end_them(ctest_t *test) {
    int64_t began;
    CHECK(test, club_order_start(club_sim_root(0)));
    CHECK(test, club_order_setup(true));
    began = club_order_wall();
    club_order_world_set(CLUB_ORDER_UNTOUCHED, CLUB_HOURLY_MOVE_BEYOND_THE_WINDOW, "published");
    CHECK(test, club_order_publish());
    CHECK(test, club_order_wait(CLUB_ORDER_HOUR_S));
    club_hourly_set_wall(began + CLUB_HOURLY_DAYS_AHEAD * (int64_t)CLUB_ORDER_DAY_S);
    CHECK(test, club_order_wait(2 * CLUB_ORDER_HOUR_S));
    CHECK(test, !club_order_approvable(CLUB_ORDER_UNTOUCHED));
    club_hourly_set_wall(began + CLUB_HOURLY_DAYS_UNTIL_INSIDE * (int64_t)CLUB_ORDER_DAY_S);
    CHECK(test, club_order_wait(2 * CLUB_ORDER_HOUR_S));
    CHECK(test, club_order_approvable(CLUB_ORDER_UNTOUCHED));
    club_hourly_one_post_goes_out_once(test);
}

CTEST_SUITE("club_posting_order_hourly",
            {"a_clock_moved_between_two_ticks_does_not_end_them", club_hourly_t_a_clock_moved_between_two_ticks_does_not_end_them})
