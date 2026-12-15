#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync_next/icash_sync_next.h"

enum { RECEIPT = 7001, NOW_S = 1800000000, LAST_PLACE = 1 };

static icash_sync_sync sync;
static outside_money_money money;
static outside_venue_venue venue;

static void emptied(void) {
    memset(&sync, 0, sizeof sync);
}

static void t_a_streak_stops_at_the_largest_byte(ctest_t *test) {
    CHECK_EQ_U64(test, icash_sync_up(0), 1);
    CHECK_EQ_U64(test, icash_sync_up(UINT8_MAX - 1), UINT8_MAX);
    CHECK_EQ_U64(test, icash_sync_up(UINT8_MAX), UINT8_MAX);
}

static void t_every_count_has_its_own_fresh_bit(ctest_t *test) {
    for (uint32_t count = 0; count < ICASH_SYNC_COUNTS; count++) {
        emptied();
        icash_sync_set_count(&sync, count, 60);
        CHECK_EQ_U64(test, sync.fresh, 1u << count);
        CHECK_EQ_U64(test, sync.left_s[count], 60);
    }
    for (uint32_t count = 0; count < ICASH_SYNC_COUNTS; count++) icash_sync_set_count(&sync, count, 60);
    CHECK_EQ_U64(test, sync.fresh, (1u << ICASH_SYNC_COUNTS) - 1u);
    sync.fresh = UINT16_MAX;
    icash_sync_set_count(&sync, 0, 60);
    icash_sync_set_count(&sync, ICASH_SYNC_COUNTS, 60);
    CHECK_EQ_U64(test, sync.fresh, UINT16_MAX);
}

static void t_an_outcome_past_the_last_is_unknown(ctest_t *test) {
    CHECK_EQ_U64(test, icash_sync_outcome_of(0), 0);
    CHECK_EQ_U64(test, icash_sync_outcome_of(OUTCALL_OUTCOME_LOST), OUTCALL_OUTCOME_LOST);
    CHECK_EQ_U64(test, icash_sync_outcome_of(OUTCALL_OUTCOME_LOST + 1), OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, icash_sync_outcome_of(UINT8_MAX), OUTCALL_OUTCOME_UNKNOWN);
}

static void check_popped(ctest_t *test, uint32_t head, uint32_t length) {
    icash_sync_queue_pop(&sync);
    CHECK_EQ_U64(test, sync.queue_head, head);
    CHECK_EQ_U64(test, sync.queue_len, length);
}

static void t_a_pop_wraps_the_head_and_bounds_the_length(ctest_t *test) {
    emptied();
    check_popped(test, 0, 0);
    sync.queue_len = 1;
    check_popped(test, 1, 0);
    sync.queue_head = ICASH_SYNC_QUEUE_CAP - LAST_PLACE;
    sync.queue_len = ICASH_SYNC_QUEUE_CAP;
    check_popped(test, 0, ICASH_SYNC_QUEUE_CAP - 1);
    sync.queue_head = UINT16_MAX;
    sync.queue_len = UINT16_MAX;
    check_popped(test, 0, ICASH_SYNC_QUEUE_CAP - 1);
}

static void t_the_fetched_ring_wraps_at_its_last_place(ctest_t *test) {
    emptied();
    sync.fetched_next = ICASH_SYNC_FETCHED_CAP - LAST_PLACE;
    icash_sync_remember(&sync, RECEIPT, 1);
    CHECK_EQ_U64(test, sync.fetched[ICASH_SYNC_FETCHED_CAP - LAST_PLACE].receipt, RECEIPT);
    CHECK_EQ_U64(test, sync.fetched_next, 0);
    sync.fetched_next = UINT16_MAX;
    icash_sync_remember(&sync, RECEIPT, 1);
    CHECK_EQ_U64(test, sync.fetched_next, 0);
}

static uint32_t page_flags(ctest_t *test, uint16_t operation) {
    const icash_sync_world world = {&money, &venue};
    const icash_sync_clock clock = {NOW_S, 1, 0};
    icash_started chosen;
    icash_arg arg;
    memset(&chosen, 0, sizeof chosen);
    CHECK(test, icash_sync_pick(&sync, &world, &clock, &chosen));
    CHECK_EQ_U64(test, chosen.operation, operation);
    memcpy(&arg, chosen.arg, sizeof arg);
    return arg.flags;
}

static void t_a_page_carries_each_flag_alone_and_both(ctest_t *test) {
    emptied();
    sync.pull_active = 1;
    sync.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    CHECK_EQ_U64(test, page_flags(test, ICASH_OP_ITEMS), 0);
    sync.sort_off = UINT8_MAX;
    CHECK_EQ_U64(test, page_flags(test, ICASH_OP_ITEMS), ICASH_ARG_SORT_OFF);
    sync.pull_unsorted = UINT8_MAX;
    CHECK_EQ_U64(test, page_flags(test, ICASH_OP_ITEMS), ICASH_ARG_SORT_OFF | ICASH_ARG_UNSORTED);
    sync.pull_phase = ICASH_SYNC_PHASE_GROUPS;
    CHECK_EQ_U64(test, page_flags(test, ICASH_OP_GROUPS), ICASH_ARG_UNSORTED);
}

static void t_an_open_page_carries_the_unsorted_flag(ctest_t *test) {
    emptied();
    sync.open_active = 1;
    CHECK_EQ_U64(test, page_flags(test, ICASH_OP_OPEN), 0);
    sync.open_unsorted = UINT8_MAX;
    CHECK_EQ_U64(test, page_flags(test, ICASH_OP_OPEN), ICASH_ARG_UNSORTED);
}

CTEST_SUITE("icash_sync_next",
            {"a_streak_stops_at_the_largest_byte", t_a_streak_stops_at_the_largest_byte},
            {"every_count_has_its_own_fresh_bit", t_every_count_has_its_own_fresh_bit},
            {"an_outcome_past_the_last_is_unknown", t_an_outcome_past_the_last_is_unknown},
            {"a_pop_wraps_the_head_and_bounds_the_length", t_a_pop_wraps_the_head_and_bounds_the_length},
            {"the_fetched_ring_wraps_at_its_last_place", t_the_fetched_ring_wraps_at_its_last_place},
            {"a_page_carries_each_flag_alone_and_both", t_a_page_carries_each_flag_alone_and_both},
            {"an_open_page_carries_the_unsorted_flag", t_an_open_page_carries_the_unsorted_flag})
