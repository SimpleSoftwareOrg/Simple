#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_event_times/tests/posting_event_times_kit.h"

enum {
    FULL_FILL_SEQ = 1000,
    FULL_LATER_SEQ = 2000,
    FULL_DAY_S = 86400,
    FULL_FACTS = 3,
    FULL_MANY = 1200,
    FULL_HUGE = 3000,
    FULL_AHEAD_EVERY = 25
};

typedef struct full_step {
    uint32_t number;
    uint32_t fact;
} full_step;

static full_step full_steps[FULL_HUGE * FULL_FACTS];
static const int64_t full_now_us = (int64_t)TIMES_KIT_NOW_S * 1000000;

static uint64_t full_seq(const full_step *step) {
    return (uint64_t)step->number * FULL_FACTS + step->fact;
}

static int64_t full_time(uint64_t source_seq) {
    return full_now_us - (int64_t)(source_seq * 7919u % FULL_DAY_S) * 1000000;
}

static bool full_is_ahead(uint32_t number) {
    return number % FULL_AHEAD_EVERY == 0;
}

static bool full_is_removed(uint32_t number) {
    return number % 3u == 0 && !full_is_ahead(number);
}

static bool full_take(const full_step *step) {
    int64_t past = TIMES_KIT_NOW_S - FULL_DAY_S - (int64_t)step->number;
    int64_t ahead = TIMES_KIT_NOW_S + FULL_DAY_S + (int64_t)step->number;
    uint64_t source_seq = full_seq(step);
    times_kit_at(full_time(source_seq));
    if (step->fact == 0) return times_kit_set(step->number, source_seq, full_is_ahead(step->number) ? past : ahead);
    if (step->fact == 1) return times_kit_put(step->number, POSTING_EVENT_NAME, source_seq);
    if (full_is_removed(step->number)) return times_kit_put(step->number, POSTING_EVENT_REMOVED, source_seq);
    return times_kit_set(step->number, source_seq, full_is_ahead(step->number) ? ahead : past);
}

static uint32_t full_order(uint32_t events) {
    uint32_t count = 0;
    times_kit_reset();
    posting_event_times_see(&times_kit_state, full_now_us);
    for (uint32_t number = 1; number <= events; number++) {
        for (uint32_t fact = 0; fact < FULL_FACTS; fact++) {
            full_steps[count] = (full_step){.number = number, .fact = fact};
            count += 1u;
        }
    }
    return count;
}

static void full_shuffle(uint32_t count, uint64_t seed) {
    uint64_t mixed = seed;
    for (uint32_t left = count; left > 1; left--) {
        full_step kept = full_steps[left - 1u];
        uint32_t other;
        mixed = mixed * 6364136223846793005ull + 1442695040888963407ull;
        other = (uint32_t)((mixed >> 33) % left);
        full_steps[left - 1u] = full_steps[other];
        full_steps[other] = kept;
    }
}

static uint32_t full_count_wrong(uint32_t events, bool only_ended) {
    uint32_t wrong = 0;
    for (uint32_t number = 1; number <= events; number++) {
        posting_event_phase phase = times_kit_phase(number);
        if (full_is_ahead(number)) {
            if (!only_ended && phase != POSTING_EVENT_UPCOMING) wrong += 1u;
        } else if (phase == POSTING_EVENT_UPCOMING) {
            wrong += 1u;
        }
    }
    return wrong;
}

static uint32_t full_repeat_older(uint32_t events) {
    uint32_t taken = 0;
    for (uint32_t number = 1; number <= events; number++) {
        full_step older = {.number = number, .fact = 0};
        if (!full_is_ahead(number) && full_take(&older)) taken += 1u;
    }
    return taken;
}

static void t_history_past_the_table_in_random_order_ends_right(ctest_t *test) {
    for (uint64_t seed = 1; seed <= 20; seed++) {
        uint32_t count = full_order(FULL_MANY);
        full_shuffle(count, seed);
        for (uint32_t index = 0; index < count; index++) (void)full_take(&full_steps[index]);
        CHECK_EQ_U64(test, full_count_wrong(FULL_MANY, false), 0);
        CHECK_EQ_U64(test, full_repeat_older(FULL_MANY), 0);
        CHECK_EQ_U64(test, full_count_wrong(FULL_MANY, false), 0);
        CHECK_EQ_U64(test, times_kit_state.has_floor, 0);
    }
}

static void t_history_past_both_tables_in_log_order_ends_right(ctest_t *test) {
    uint32_t count = full_order(FULL_HUGE);
    for (uint32_t index = 0; index < count; index++) (void)full_take(&full_steps[index]);
    CHECK_EQ_U64(test, times_kit_state.gone_count, 1024);
    CHECK_EQ_U64(test, times_kit_state.has_floor, 1);
    CHECK_EQ_U64(test, full_count_wrong(FULL_HUGE, false), 0);
    CHECK_EQ_U64(test, full_repeat_older(FULL_HUGE), 0);
    CHECK_EQ_U64(test, full_count_wrong(FULL_HUGE, false), 0);
}

static void t_history_past_both_tables_in_random_order_revives_nothing(ctest_t *test) {
    for (uint64_t seed = 1; seed <= 10; seed++) {
        uint32_t count = full_order(FULL_HUGE);
        full_shuffle(count, seed);
        for (uint32_t index = 0; index < count; index++) {
            if (full_steps[index].fact == 2) (void)full_take(&full_steps[index]);
        }
        CHECK_EQ_U64(test, full_repeat_older(FULL_HUGE), 0);
        CHECK_EQ_U64(test, full_count_wrong(FULL_HUGE, true), 0);
    }
}

static void full_fill(uint32_t rows, int64_t end_utc) {
    times_kit_reset();
    times_kit_at(full_now_us);
    posting_event_times_see(&times_kit_state, full_now_us);
    for (uint32_t number = 1; number <= rows; number++) (void)times_kit_set(number, FULL_FILL_SEQ, end_utc + number);
}

static void t_the_ended_event_with_the_earliest_end_goes_first(ctest_t *test) {
    full_fill(512, TIMES_KIT_NOW_S - FULL_DAY_S);
    CHECK(test, times_kit_set(600, FULL_LATER_SEQ, INT64_MAX));
    CHECK(test, !times_kit_holds(1, POSTING_EVENT_CORE));
    CHECK(test, times_kit_holds(2, POSTING_EVENT_CORE));
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
    CHECK(test, !times_kit_news(1, POSTING_EVENT_CORE, FULL_FILL_SEQ - 1));
    CHECK(test, times_kit_news(1, POSTING_EVENT_CORE, FULL_FILL_SEQ));
    CHECK(test, !times_kit_news(1, POSTING_EVENT_NAME, FULL_LATER_SEQ));
}

static void t_an_ended_event_never_takes_the_row_of_an_upcoming_one(ctest_t *test) {
    full_fill(512, TIMES_KIT_NOW_S);
    CHECK(test, times_kit_set(600, FULL_LATER_SEQ, TIMES_KIT_NOW_S - 1));
    CHECK(test, times_kit_put(601, POSTING_EVENT_REMOVED, FULL_LATER_SEQ));
    CHECK(test, !times_kit_put(602, POSTING_EVENT_NAME, FULL_LATER_SEQ));
    CHECK_EQ_U64(test, full_count_wrong(0, false), 0);
    for (uint32_t number = 1; number <= 512; number++) CHECK(test, times_kit_holds(number, POSTING_EVENT_CORE));
    CHECK_EQ_U64(test, times_kit_phase(600), POSTING_EVENT_ENDED);
    CHECK_EQ_U64(test, times_kit_phase(601), POSTING_EVENT_ENDED);
    CHECK_EQ_U64(test, times_kit_state.refused, 1);
}

static void t_a_refused_event_that_was_gone_stays_gone(ctest_t *test) {
    full_fill(512, TIMES_KIT_NOW_S);
    CHECK(test, times_kit_put(600, POSTING_EVENT_REMOVED, FULL_LATER_SEQ - 10));
    CHECK(test, !times_kit_set(600, FULL_LATER_SEQ, INT64_MAX));
    CHECK_EQ_U64(test, times_kit_state.refused, 1);
    CHECK_EQ_U64(test, times_kit_state.gone_count, 1);
    CHECK(test, !times_kit_news(600, POSTING_EVENT_CORE, FULL_LATER_SEQ - 11));
}

static void t_an_upcoming_event_takes_the_row_of_one_without_a_set(ctest_t *test) {
    full_fill(511, TIMES_KIT_NOW_S);
    CHECK(test, times_kit_put(700, POSTING_EVENT_NAME, FULL_LATER_SEQ));
    CHECK(test, times_kit_set(600, FULL_LATER_SEQ, INT64_MAX));
    CHECK(test, !times_kit_holds(700, POSTING_EVENT_NAME));
    CHECK_EQ_U64(test, times_kit_phase(600), POSTING_EVENT_UPCOMING);
}

static void t_a_tick_after_a_fact_ahead_keeps_the_rows_of_upcoming_events(ctest_t *test) {
    full_fill(512, TIMES_KIT_NOW_S + FULL_DAY_S);
    posting_event_times_see(&times_kit_state, full_now_us + INT64_C(300) * FULL_DAY_S * 1000000);
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_ENDED);
    posting_event_times_tick(&times_kit_state, full_now_us);
    CHECK_EQ_U64(test, times_kit_phase(1), POSTING_EVENT_UPCOMING);
    CHECK(test, times_kit_set(600, FULL_LATER_SEQ, TIMES_KIT_NOW_S - 1));
    CHECK(test, !times_kit_holds(600, POSTING_EVENT_CORE));
    for (uint32_t number = 1; number <= 512; number++) CHECK(test, times_kit_holds(number, POSTING_EVENT_CORE));
}

static void t_two_wrong_far_future_times_keep_the_latest_ends(ctest_t *test) {
    full_fill(512, TIMES_KIT_NOW_S);
    posting_event_times_see(&times_kit_state, INT64_MAX - 1);
    posting_event_times_see(&times_kit_state, INT64_MAX);
    CHECK(test, times_kit_set(600, FULL_LATER_SEQ, TIMES_KIT_NOW_S + FULL_DAY_S));
    CHECK(test, times_kit_set(601, FULL_LATER_SEQ, TIMES_KIT_NOW_S - FULL_DAY_S));
    CHECK(test, !times_kit_holds(601, POSTING_EVENT_CORE));
    CHECK(test, times_kit_holds(600, POSTING_EVENT_CORE));
    CHECK(test, !times_kit_holds(1, POSTING_EVENT_CORE));
    for (uint32_t number = 2; number <= 512; number++) CHECK(test, times_kit_holds(number, POSTING_EVENT_CORE));
}

CTEST_SUITE("posting_event_times_full",
            {"history_past_the_table_in_random_order_ends_right", t_history_past_the_table_in_random_order_ends_right},
            {"history_past_both_tables_in_log_order_ends_right", t_history_past_both_tables_in_log_order_ends_right},
            {"history_past_both_tables_in_random_order_revives_nothing",
             t_history_past_both_tables_in_random_order_revives_nothing},
            {"the_ended_event_with_the_earliest_end_goes_first", t_the_ended_event_with_the_earliest_end_goes_first},
            {"an_ended_event_never_takes_the_row_of_an_upcoming_one", t_an_ended_event_never_takes_the_row_of_an_upcoming_one},
            {"a_refused_event_that_was_gone_stays_gone", t_a_refused_event_that_was_gone_stays_gone},
            {"an_upcoming_event_takes_the_row_of_one_without_a_set", t_an_upcoming_event_takes_the_row_of_one_without_a_set},
            {"a_tick_after_a_fact_ahead_keeps_the_rows_of_upcoming_events",
             t_a_tick_after_a_fact_ahead_keeps_the_rows_of_upcoming_events},
            {"two_wrong_far_future_times_keep_the_latest_ends", t_two_wrong_far_future_times_keep_the_latest_ends})
