#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_order_kit.h"
#include "apps/club/app/tests/club_six.h"
#include "ctest/ctest.h"

typedef struct club_past_counts {
    uint32_t history;
    uint32_t all;
} club_past_counts;

static club_order_version club_past_unflagged;

static void club_past_write_first_part(ctest_t *test) {
    CHECK(test, club_order_start(club_six_root()));
    for (uint32_t number = CLUB_ORDER_MOVED; number <= CLUB_ORDER_UNTOUCHED; number++) {
        club_order_world_set(number, 0, "published");
    }
    CHECK(test, club_order_publish());
    club_order_world_set(CLUB_ORDER_MOVED, 1, "published");
    club_order_world_set(CLUB_ORDER_CANCELLED, 0, "cancelled");
    CHECK(test, club_order_publish());
}

static void club_past_hide_and_remove(ctest_t *test) {
    club_order_world_set(CLUB_ORDER_HIDDEN, 0, "hidden");
    club_order_world_drop(CLUB_ORDER_REMOVED);
    club_order_world_set(CLUB_ORDER_CREATED, 0, "published");
    CHECK(test, club_order_publish());
}

static void club_past_write_before_flag(ctest_t *test) {
    club_order_make_unflagged(&club_past_unflagged);
    CHECK(test, club_order_go_to(&club_past_unflagged.root));
    club_order_world_set(CLUB_ORDER_MOVED, 2, "published");
    club_order_world_set(CLUB_ORDER_CANCELLED, 1, "cancelled");
    club_past_hide_and_remove(test);
}

static void club_past_approve_then_change_and_send(ctest_t *test) {
    CHECK(test, club_order_setup(true));
    CHECK(test, !club_order_approvable(CLUB_ORDER_CANCELLED));
    CHECK(test, !club_order_approvable(CLUB_ORDER_HIDDEN));
    CHECK(test, !club_order_approvable(CLUB_ORDER_REMOVED));
    CHECK_EQ_U64(test, club_order_approve_all(), 3);
    club_order_world_set(CLUB_ORDER_MOVED, 3, "published");
    club_order_world_set(CLUB_ORDER_CREATED, 1, "cancelled");
    CHECK(test, club_order_publish());
    CHECK(test, club_order_wait(3 * CLUB_ORDER_HOUR_S));
    CHECK_EQ_U64(test, club_order_sends(), 1);
    CHECK(test, club_order_sent_names(CLUB_ORDER_UNTOUCHED));
}

static void club_past_check_end(ctest_t *test) {
    for (uint32_t number = CLUB_ORDER_CREATED; number <= CLUB_ORDER_UNTOUCHED; number++) {
        CHECK(test, club_order_agrees(number));
    }
    CHECK_EQ_STR(test, club_order_differs(), "");
    CHECK_EQ_U64(test, club_order_sends(), 1);
    CHECK(test, club_sim_stopped());
}

static void club_past_t_old_facts_arriving_after_new_ones_change_nothing(ctest_t *test) {
    club_past_write_first_part(test);
    club_past_write_before_flag(test);
    CHECK(test, club_order_go_to(club_sim_root(0)));
    CHECK(test, club_order_wait(CLUB_ORDER_HOUR_S));
    club_past_approve_then_change_and_send(test);
    club_past_check_end(test);
    CHECK(test, club_order_late_arrival(CLUB_ORDER_MOVED));
    CHECK(test, club_order_late_arrival(CLUB_ORDER_CANCELLED));
}

static uint32_t club_past_stop_after(ctest_t *test, uint32_t wanted) {
    uint32_t seen = 0;
    CHECK(test, club_sim_stopped());
    for (uint64_t point = 90; point < 400 && seen < wanted; point++) {
        CHECK(test, club_order_die_opening(club_sim_root(1), point));
        seen = club_order_posting_facts();
    }
    return seen;
}

static club_past_counts club_past_uninterrupted(ctest_t *test) {
    club_past_counts counts;
    club_past_write_first_part(test);
    club_past_hide_and_remove(test);
    CHECK(test, club_order_go_to(club_sim_root(0)));
    CHECK(test, club_order_wait(CLUB_ORDER_HOUR_S));
    CHECK(test, club_sim_stopped());
    counts.history = club_order_posting_facts();
    CHECK(test, club_order_go_to(club_sim_root(0)));
    club_past_approve_then_change_and_send(test);
    club_past_check_end(test);
    counts.all = club_order_posting_facts();
    CHECK(test, counts.history > 2 && counts.all > counts.history);
    return counts;
}

static void club_past_restart_after(ctest_t *test, uint32_t wanted, club_past_counts counts) {
    uint32_t stopped_at;
    club_past_write_first_part(test);
    club_past_hide_and_remove(test);
    stopped_at = club_past_stop_after(test, wanted);
    CHECK_EQ_U64(test, stopped_at, wanted);
    CHECK(test, stopped_at < counts.history);
    CHECK(test, club_order_go_to(club_sim_root(0)));
    CHECK(test, club_order_wait(CLUB_ORDER_HOUR_S));
    club_past_approve_then_change_and_send(test);
    club_past_check_end(test);
    CHECK_EQ_U64(test, club_order_posting_facts(), counts.all);
}

static void club_past_t_a_restart_after_the_first_history_record_changes_nothing(ctest_t *test) {
    club_past_counts counts = club_past_uninterrupted(test);
    club_past_restart_after(test, 1, counts);
}

static void club_past_t_a_restart_halfway_through_history_changes_nothing(ctest_t *test) {
    club_past_counts counts = club_past_uninterrupted(test);
    club_past_restart_after(test, counts.history / 2, counts);
}

static void club_past_t_a_restart_before_the_last_history_record_changes_nothing(ctest_t *test) {
    club_past_counts counts = club_past_uninterrupted(test);
    club_past_restart_after(test, counts.history - 1, counts);
}

CTEST_SUITE("club_posting_order",
            {"old_facts_arriving_after_new_ones_change_nothing", club_past_t_old_facts_arriving_after_new_ones_change_nothing},
            {"a_restart_after_the_first_history_record_changes_nothing",
             club_past_t_a_restart_after_the_first_history_record_changes_nothing},
            {"a_restart_halfway_through_history_changes_nothing",
             club_past_t_a_restart_halfway_through_history_changes_nothing},
            {"a_restart_before_the_last_history_record_changes_nothing",
             club_past_t_a_restart_before_the_last_history_record_changes_nothing})
