#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/posts/tests/posts_rows_kit.h"
#include "systems/posting/shared/posting_event_times/tests/posting_dates_kit.h"

enum { POSTS_DATES_SEEDS = 12 };

typedef struct posts_dates_run {
    dates_kit_order order;
    uint32_t seed;
    bool ticks;
} posts_dates_run;

static posts_state posts_dates_other;

static bool posts_dates_tick(void) {
    static unsigned char room[sizeof(clock_tick)];
    ev_head head = {.kind = EDITORIAL_CLOCK_TICK, .len = sizeof room, .seq = 1};
    const ev_selector *selector = &posts_module.selectors[0];
    head.time_us = (int64_t)DATES_KIT_NOW_S * 1000000;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != head.kind) continue;
        selector->folds[index].fold(&test_state, &head, room);
        return true;
    }
    return false;
}

static void posts_dates_history(ctest_t *test, const posts_dates_run *run) {
    test_reset();
    if (run->ticks) CHECK(test, posts_dates_tick());
    dates_kit_start(run->order, run->seed);
    for (uint32_t index = 0; index < DATES_KIT_FACTS; index++) {
        dates_kit_fact fact = dates_kit_at(index);
        posts_rows_set_source(fact.source_seq);
        if (fact.is_set) CHECK(test, posts_rows_event_at(fact.number, fact.end_utc, fact.told_utc));
        else (void)posts_rows_image_at(fact.number, fact.told_utc);
    }
    if (!run->ticks) CHECK(test, posts_dates_tick());
}

static uint32_t posts_dates_held(void) {
    uint32_t held = 0;
    for (uint32_t number = 1; number <= DATES_KIT_EVENTS; number++) {
        int64_t end_utc = 0;
        uint8_t event_id[16];
        if (!dates_kit_is_upcoming(number)) continue;
        test_make_id(event_id, 0xE0, number);
        if (!posting_event_times_end(&test_state.times, event_id, &end_utc)) continue;
        if (end_utc == dates_kit_end(number)) held += 1u;
    }
    return held;
}

static uint32_t posts_dates_rows(void) {
    uint32_t held = 0;
    for (uint32_t number = 1; number <= DATES_KIT_EVENTS; number++) {
        const posts_event_images *row = posts_rows_find(number);
        if (row == NULL || row->count != 1 || !dates_kit_is_upcoming(number)) continue;
        if (row->event_end_s == dates_kit_end(number)) held += 1u;
    }
    return held;
}

static void posts_dates_check(ctest_t *test, const posts_dates_run *run) {
    posts_dates_history(test, run);
    CHECK_EQ_U64(test, posts_dates_held(), DATES_KIT_UPCOMING);
    CHECK_EQ_U64(test, test_state.times.refused, 0);
    posts_dates_other = test_state;
    posts_dates_history(test, run);
    CHECK_EQ_I64(test, memcmp(&test_state, &posts_dates_other, sizeof test_state), 0);
}

static void t_posts_dates_log_order_keeps_every_upcoming_date_and_image(ctest_t *test) {
    posts_dates_run run = {.order = DATES_KIT_LOG, .ticks = true};
    posts_dates_check(test, &run);
    CHECK_EQ_U64(test, posts_dates_rows(), DATES_KIT_UPCOMING);
    CHECK_EQ_U64(test, test_state.unapplied, 0);
}

static void t_posts_dates_any_event_order_keeps_every_upcoming_date_and_image(ctest_t *test) {
    for (uint32_t seed = 1; seed <= POSTS_DATES_SEEDS; seed++) {
        posts_dates_run run = {.order = DATES_KIT_ANY_EVENT, .seed = seed, .ticks = true};
        posts_dates_check(test, &run);
        CHECK_EQ_U64(test, posts_dates_rows(), DATES_KIT_UPCOMING);
        CHECK_EQ_U64(test, test_state.unapplied, 0);
    }
}

static void t_posts_dates_any_fact_order_keeps_every_upcoming_date(ctest_t *test) {
    for (uint32_t seed = 1; seed <= POSTS_DATES_SEEDS; seed++) {
        posts_dates_run run = {.order = DATES_KIT_ANY_FACT, .seed = seed, .ticks = seed % 2 == 0};
        posts_dates_check(test, &run);
    }
}

static void t_posts_dates_history_before_the_first_tick_keeps_every_upcoming_date(ctest_t *test) {
    posts_dates_run run = {.order = DATES_KIT_LOG};
    posts_dates_check(test, &run);
}

CTEST_SUITE("posts_dates",
            {"log_order_keeps_every_upcoming_date_and_image", t_posts_dates_log_order_keeps_every_upcoming_date_and_image},
            {"any_event_order_keeps_every_upcoming_date_and_image",
             t_posts_dates_any_event_order_keeps_every_upcoming_date_and_image},
            {"any_fact_order_keeps_every_upcoming_date", t_posts_dates_any_fact_order_keeps_every_upcoming_date},
            {"history_before_the_first_tick_keeps_every_upcoming_date",
             t_posts_dates_history_before_the_first_tick_keeps_every_upcoming_date})
