#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"

static void club_send_open(ctest_t *test) {
    CHECK(test, club_order_start(club_sim_root(0)));
    CHECK(test, club_order_setup(true));
}

static void club_send_list_five(void) {
    for (uint32_t number = CLUB_ORDER_MOVED; number <= CLUB_ORDER_UNTOUCHED; number++) {
        club_order_world_set(number, 0, "published");
    }
}

static void club_send_approve(ctest_t *test) {
    CHECK_EQ_U64(test, club_order_approve_all(), 5);
    CHECK_EQ_U64(test, club_order_sends(), 0);
}

static void club_send_change(ctest_t *test) {
    club_order_world_set(CLUB_ORDER_MOVED, 1, "published");
    club_order_world_set(CLUB_ORDER_CANCELLED, 0, "cancelled");
    club_order_world_set(CLUB_ORDER_HIDDEN, 0, "hidden");
    club_order_world_drop(CLUB_ORDER_REMOVED);
    club_order_world_set(CLUB_ORDER_CREATED, 0, "published");
    CHECK(test, club_order_publish());
}

static void club_send_end(ctest_t *test) {
    CHECK(test, club_order_wait(3 * CLUB_ORDER_HOUR_S));
    CHECK_EQ_U64(test, club_order_sends(), 1);
    CHECK(test, club_order_sent_names(CLUB_ORDER_UNTOUCHED));
    for (uint32_t number = CLUB_ORDER_CREATED; number <= CLUB_ORDER_UNTOUCHED; number++) {
        CHECK(test, club_order_agrees(number));
    }
    CHECK(test, club_order_same_after_restart());
    CHECK_EQ_U64(test, club_order_sends(), 1);
    CHECK(test, club_sim_stopped());
}

static void club_send_far_future(ctest_t *test, int64_t ahead) {
    int64_t wrong;
    club_send_open(test);
    wrong = club_order_wall() + ahead;
    club_order_world_set(CLUB_ORDER_MOVED, 0, "published");
    CHECK(test, club_order_publish_at(wrong));
    club_send_list_five();
    CHECK(test, club_order_publish());
    CHECK(test, club_order_setup(true));
    club_send_approve(test);
    club_send_change(test);
    club_send_end(test);
    CHECK(test, club_order_fact_timed(POSTING_FOREIGN_CALENDAR_EVENT_SET, CLUB_ORDER_MOVED, wrong));
}

static void club_send_t_a_first_fact_fifty_years_ahead_sends_only_the_untouched(ctest_t *test) {
    club_send_far_future(test, 50 * (int64_t)CLUB_ORDER_YEAR_S);
}

static void club_send_t_a_first_fact_300_days_ahead_sends_only_the_untouched(ctest_t *test) {
    int64_t wrong;
    club_send_open(test);
    club_send_list_five();
    CHECK(test, club_order_publish());
    club_send_approve(test);
    wrong = club_order_wall() + 300 * (int64_t)CLUB_ORDER_DAY_S;
    club_order_world_set(CLUB_ORDER_CREATED, 0, "published");
    CHECK(test, club_order_publish_at(wrong));
    club_send_change(test);
    club_send_end(test);
    CHECK(test, club_order_fact_timed(POSTING_FOREIGN_CALENDAR_EVENT_SET, CLUB_ORDER_CREATED, wrong));
}

static void club_send_t_a_clock_a_year_back_sends_no_moved_or_cancelled_event(ctest_t *test) {
    int64_t moved_wall;
    int64_t cancelled_wall;
    club_send_open(test);
    club_send_list_five();
    CHECK(test, club_order_publish());
    club_send_approve(test);
    moved_wall = club_order_wall() - CLUB_ORDER_YEAR_S;
    club_order_world_set(CLUB_ORDER_MOVED, 1, "published");
    CHECK(test, club_order_publish_at(moved_wall));
    cancelled_wall = club_order_wall() - CLUB_ORDER_YEAR_S;
    club_order_world_set(CLUB_ORDER_CANCELLED, 0, "cancelled");
    CHECK(test, club_order_publish_at(cancelled_wall));
    club_send_change(test);
    club_send_end(test);
    CHECK(test, club_order_fact_timed(POSTING_FOREIGN_CALENDAR_EVENT_SET, CLUB_ORDER_MOVED, moved_wall));
    CHECK(test, club_order_fact_timed(POSTING_FOREIGN_CALENDAR_EVENT_SET, CLUB_ORDER_CANCELLED, cancelled_wall));
}

static void club_send_t_a_change_before_the_due_time_keeps_the_post_back(ctest_t *test) {
    club_send_open(test);
    club_send_list_five();
    CHECK(test, club_order_publish());
    club_send_approve(test);
    club_send_change(test);
    club_send_end(test);
}

static void club_send_t_a_change_after_due_but_before_the_call_keeps_it_back(ctest_t *test) {
    club_send_open(test);
    club_send_list_five();
    CHECK(test, club_order_publish());
    club_send_approve(test);
    CHECK(test, club_order_switch(false));
    CHECK(test, club_order_wait(CLUB_ORDER_HOUR_S + 600));
    CHECK_EQ_U64(test, club_order_sends(), 0);
    club_send_change(test);
    CHECK(test, club_order_switch(true));
    club_send_end(test);
}

CTEST_SUITE("club_posting_order_send",
            {"a_first_fact_fifty_years_ahead_sends_only_the_untouched",
             club_send_t_a_first_fact_fifty_years_ahead_sends_only_the_untouched},
            {"a_first_fact_300_days_ahead_sends_only_the_untouched",
             club_send_t_a_first_fact_300_days_ahead_sends_only_the_untouched},
            {"a_clock_a_year_back_sends_no_moved_or_cancelled_event",
             club_send_t_a_clock_a_year_back_sends_no_moved_or_cancelled_event},
            {"a_change_before_the_due_time_keeps_the_post_back", club_send_t_a_change_before_the_due_time_keeps_the_post_back},
            {"a_change_after_due_but_before_the_call_keeps_it_back",
             club_send_t_a_change_after_due_but_before_the_call_keeps_it_back})
