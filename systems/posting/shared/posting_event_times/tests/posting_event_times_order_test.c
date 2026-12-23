#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_event_times/tests/posting_event_times_kit.h"

enum { ORDER_TIMES = 6, ORDER_FACTS = 24, ORDER_EVENTS = 3, ORDER_SEEDS = 200, ORDER_GONE = 1537 };

static const int64_t order_times[ORDER_TIMES] = {
    INT64_MIN, 0, (int64_t)TIMES_KIT_NOW_S * 1000000, (int64_t)TIMES_KIT_NOW_S * 1000000 + 1,
    (int64_t)(TIMES_KIT_NOW_S + INT64_C(1577836800)) * 1000000, INT64_MAX};

static uint64_t order_mixed;
static uint32_t order_facts[ORDER_FACTS];
static posting_event_row order_first[ORDER_EVENTS];

static uint32_t order_random(uint32_t bound) {
    order_mixed = order_mixed * 6364136223846793005ull + 1442695040888963407ull;
    return (uint32_t)((order_mixed >> 33) % bound);
}

static void order_check_pair(ctest_t *test, int64_t first_us, int64_t second_us) {
    times_kit_reset();
    times_kit_at(first_us);
    CHECK(test, times_kit_set(1, 10, INT64_MAX));
    times_kit_at(second_us);
    CHECK(test, !times_kit_news(1, POSTING_EVENT_CORE, 9));
    CHECK(test, !times_kit_set(1, 9, INT64_MAX - 1));
    CHECK(test, !times_kit_news(1, POSTING_EVENT_REMOVED, 9));
    CHECK(test, times_kit_set(1, 11, INT64_MAX - 2));
    CHECK_EQ_I64(test, times_kit_state.rows[0].end_utc, INT64_MAX - 2);
}

static void order_check_removal(ctest_t *test) {
    CHECK(test, times_kit_put(1, POSTING_EVENT_REMOVED, 12));
    CHECK(test, !times_kit_holds(1, POSTING_EVENT_CORE));
    CHECK(test, !times_kit_set(1, 11, INT64_MAX));
}

static void t_the_higher_number_wins_with_any_pair_of_times(ctest_t *test) {
    for (uint32_t pair = 0; pair < ORDER_TIMES * ORDER_TIMES; pair++) {
        order_check_pair(test, order_times[pair / ORDER_TIMES], order_times[pair % ORDER_TIMES]);
        order_check_removal(test);
    }
}

static void t_the_highest_number_counts_what_is_not_kept(ctest_t *test) {
    times_kit_reset();
    CHECK_EQ_U64(test, times_kit_state.highest_seq, 0);
    CHECK(test, times_kit_set(1, 5, INT64_MAX));
    CHECK(test, !times_kit_set(1, 4, INT64_MAX));
    CHECK_EQ_U64(test, times_kit_state.highest_seq, 5);
    for (uint32_t number = 2; number <= 512; number++) CHECK(test, times_kit_set(number, 5, INT64_MAX));
    CHECK(test, !times_kit_set(600, 9, INT64_MAX));
    CHECK_EQ_U64(test, times_kit_state.refused, 1);
    CHECK_EQ_U64(test, times_kit_state.highest_seq, 9);
    CHECK(test, times_kit_news(1, POSTING_EVENT_CORE, 9));
    CHECK_EQ_U64(test, times_kit_state.highest_seq, 9);
    CHECK(test, times_kit_put(601, POSTING_EVENT_REMOVED, 10));
    CHECK(test, !times_kit_put(601, POSTING_EVENT_NAME, 12));
    CHECK_EQ_U64(test, times_kit_state.highest_seq, 12);
}

static void order_shuffle(void) {
    for (uint32_t left = ORDER_FACTS; left > 1; left--) {
        uint32_t other = order_random(left);
        uint32_t kept = order_facts[left - 1u];
        order_facts[left - 1u] = order_facts[other];
        order_facts[other] = kept;
    }
}

static void order_deliver(void) {
    times_kit_reset();
    for (uint32_t index = 0; index < ORDER_FACTS; index++) {
        uint32_t fact = order_facts[index];
        uint32_t kind = (fact * 5u) % 7u;
        times_kit_at(order_times[order_random(ORDER_TIMES)]);
        if (kind == POSTING_EVENT_CORE) (void)times_kit_set(fact % ORDER_EVENTS, fact + 1u, INT64_MAX - (int64_t)fact);
        else (void)times_kit_put(fact % ORDER_EVENTS, (posting_event_fact_kind)kind, fact + 1u);
    }
}

static posting_event_row order_row(uint32_t number) {
    uint8_t event_id[16];
    times_kit_id(event_id, number);
    for (uint32_t index = 0; index < ORDER_EVENTS; index++) {
        if (memcmp(times_kit_state.rows[index].event_id, event_id, 16) == 0) return times_kit_state.rows[index];
    }
    return (posting_event_row){.used = 0};
}

static void t_any_order_of_delivery_keeps_the_same_facts(ctest_t *test) {
    order_mixed = 44;
    for (uint32_t fact = 0; fact < ORDER_FACTS; fact++) order_facts[fact] = fact;
    order_deliver();
    for (uint32_t number = 0; number < ORDER_EVENTS; number++) order_first[number] = order_row(number);
    for (uint32_t seed = 0; seed < ORDER_SEEDS; seed++) {
        order_shuffle();
        order_deliver();
        for (uint32_t number = 0; number < ORDER_EVENTS; number++) {
            posting_event_row row = order_row(number);
            CHECK_EQ_U64(test, row.used, 1);
            CHECK_EQ_I64(test, memcmp(&row, &order_first[number], sizeof row), 0);
        }
        CHECK_EQ_U64(test, times_kit_state.highest_seq, ORDER_FACTS);
    }
}

static void order_fill_gone(uint32_t ahead_first, uint32_t ahead_last) {
    times_kit_reset();
    posting_event_times_see(&times_kit_state, order_times[2]);
    for (uint32_t number = 1; number <= ORDER_GONE; number++) {
        times_kit_at(number >= ahead_first && number <= ahead_last ? order_times[4] : order_times[2]);
        (void)times_kit_put(number, POSTING_EVENT_REMOVED, number);
    }
}

static void order_check_new_event(ctest_t *test) {
    CHECK_EQ_U64(test, times_kit_state.gone_count, 1024);
    CHECK_EQ_U64(test, times_kit_state.has_floor, 1);
    CHECK(test, times_kit_state.floor_seq < ORDER_GONE);
    times_kit_at(order_times[3]);
    CHECK(test, times_kit_news(5000, POSTING_EVENT_CORE, ORDER_GONE + 1));
    CHECK(test, times_kit_set(5000, ORDER_GONE + 1, INT64_MAX));
    CHECK(test, times_kit_holds(5000, POSTING_EVENT_CORE));
    CHECK_EQ_U64(test, times_kit_phase(5000), POSTING_EVENT_UPCOMING);
    CHECK(test, !times_kit_news(6000, POSTING_EVENT_CORE, 0));
}

static void t_far_future_times_in_a_full_gone_table_let_a_new_event_in(ctest_t *test) {
    order_fill_gone(1, 1);
    order_check_new_event(test);
    order_fill_gone(700, 700);
    order_check_new_event(test);
    order_fill_gone(1, ORDER_GONE);
    order_check_new_event(test);
}

CTEST_SUITE("posting_event_times_order",
            {"the_higher_number_wins_with_any_pair_of_times", t_the_higher_number_wins_with_any_pair_of_times},
            {"the_highest_number_counts_what_is_not_kept", t_the_highest_number_counts_what_is_not_kept},
            {"any_order_of_delivery_keeps_the_same_facts", t_any_order_of_delivery_keeps_the_same_facts},
            {"far_future_times_in_a_full_gone_table_let_a_new_event_in",
             t_far_future_times_in_a_full_gone_table_let_a_new_event_in})
