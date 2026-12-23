#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

static void club_blind_far_future_then_right(ctest_t *test, int64_t ahead) {
    CHECK(test, club_order_start(club_sim_root(0)));
    CHECK(test, club_order_setup(true));
    club_order_world_set(CLUB_ORDER_MOVED, 0, "published");
    CHECK(test, club_order_publish_at(club_order_wall() + ahead));
    club_order_world_set(CLUB_ORDER_UNTOUCHED, 0, "published");
    CHECK(test, club_order_publish());
    CHECK(test, club_order_wait(CLUB_ORDER_DAY_S));
}

static void club_blind_t_300_days_ahead_leaves_the_next_event_a_draft(ctest_t *test) {
    club_blind_far_future_then_right(test, 300 * (int64_t)CLUB_ORDER_DAY_S);
    CHECK(test, club_order_approvable(CLUB_ORDER_UNTOUCHED));
    CHECK(test, club_sim_stopped());
}

static void club_blind_t_50_years_ahead_leaves_the_next_event_a_draft(ctest_t *test) {
    club_blind_far_future_then_right(test, 50 * (int64_t)CLUB_ORDER_YEAR_S);
    CHECK(test, club_order_approvable(CLUB_ORDER_UNTOUCHED));
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_order_blind",
            {"300_days_ahead_leaves_the_next_event_a_draft", club_blind_t_300_days_ahead_leaves_the_next_event_a_draft},
            {"50_years_ahead_leaves_the_next_event_a_draft", club_blind_t_50_years_ahead_leaves_the_next_event_a_draft})
