#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/week_batch/week_batch.h"

static week_batch_state week_batch_state_refusal_state;

static void week_batch_state_refusal_reset(void) {
    week_batch_init(&week_batch_state_refusal_state);
}

static ev_head week_batch_state_refusal_head(uint16_t kind, uint32_t length) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = length;
    return head;
}

static editorial_week_batch_released week_batch_state_refusal_released(void) {
    editorial_week_batch_released event;
    memset(&event, 0, sizeof event);
    event.week_day = 100;
    event.total = 1u;
    event.left_out = 0u;
    event.channel = 1u;
    return event;
}

static void week_batch_state_refusal_clean(ctest_t *test, uint32_t unapplied) {
    CHECK_EQ_U64(test, week_batch_count(&week_batch_state_refusal_state), 0);
    CHECK_EQ_U64(test, week_batch_unapplied(&week_batch_state_refusal_state), unapplied);
    CHECK(test, week_batch_find_record(&week_batch_state_refusal_state, 1u, 100) == NULL);
}

static void week_batch_state_refusal_released_refused(ctest_t *test, editorial_week_batch_released event) {
    ev_head head = week_batch_state_refusal_head(EDITORIAL_WEEK_BATCH_RELEASED, 12u);
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, &head, &event));
    week_batch_state_refusal_clean(test, 1u);
}

static void t_week_batch_state_refusal_fold_null_state(ctest_t *test) {
    ev_head head = week_batch_state_refusal_head(EDITORIAL_WEEK_BATCH_RELEASED, 12u);
    editorial_week_batch_released event = week_batch_state_refusal_released();
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(NULL, &head, &event));
    week_batch_state_refusal_clean(test, 0u);
}

static void t_week_batch_state_refusal_fold_null_head(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, NULL, &event));
    week_batch_state_refusal_clean(test, 0u);
}

static void t_week_batch_state_refusal_fold_missing_payload(ctest_t *test) {
    ev_head head = week_batch_state_refusal_head(EDITORIAL_WEEK_BATCH_RELEASED, 12u);
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, &head, NULL));
    week_batch_state_refusal_clean(test, 0u);
}

static void t_week_batch_state_refusal_fold_unknown_kind(ctest_t *test) {
    ev_head head = week_batch_state_refusal_head(0xFFFFu, 0u);
    editorial_week_batch_released event = week_batch_state_refusal_released();
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, &head, &event));
    week_batch_state_refusal_clean(test, 1u);
}

static void t_week_batch_state_refusal_fold_short_released(ctest_t *test) {
    ev_head head = week_batch_state_refusal_head(EDITORIAL_WEEK_BATCH_RELEASED, 11u);
    editorial_week_batch_released event = week_batch_state_refusal_released();
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, &head, &event));
    week_batch_state_refusal_clean(test, 1u);
}

static void t_week_batch_state_refusal_fold_long_released(ctest_t *test) {
    ev_head head = week_batch_state_refusal_head(EDITORIAL_WEEK_BATCH_RELEASED, 13u);
    editorial_week_batch_released event = week_batch_state_refusal_released();
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, &head, &event));
    week_batch_state_refusal_clean(test, 1u);
}

static void t_week_batch_state_refusal_fold_released_channel_zero(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.channel = 0u;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_channel_seventeen(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.channel = 17u;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_week_day_negative(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.week_day = -1;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_week_day_too_large(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.week_day = 84006;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_total_zero(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.total = 0u;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_total_too_large(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.total = 2049u;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_left_out_above_total(ctest_t *test) {
    editorial_week_batch_released event = week_batch_state_refusal_released();
    event.left_out = 2u;
    week_batch_state_refusal_released_refused(test, event);
}

static void t_week_batch_state_refusal_fold_released_complete_left_out_zero(ctest_t *test) {
    ev_head head = week_batch_state_refusal_head(EDITORIAL_WEEK_BATCH_RELEASED, 12u);
    editorial_week_batch_released event = week_batch_state_refusal_released();
    const week_batch_record *record;
    week_batch_state_refusal_reset();
    CHECK(test, week_batch_fold(&week_batch_state_refusal_state, &head, &event));
    record = week_batch_find_record(&week_batch_state_refusal_state, 1u, 100);
    CHECK(test, record != NULL);
    if (record != NULL) {
        CHECK_EQ_U64(test, record->incomplete, 0);
        CHECK_EQ_U64(test, record->released, 1);
    }
    CHECK_EQ_U64(test, week_batch_count(&week_batch_state_refusal_state), 1);
    CHECK_EQ_U64(test, week_batch_unapplied(&week_batch_state_refusal_state), 0);
}

static void week_batch_state_refusal_clock_refused(ctest_t *test, uint16_t kind, uint32_t length,
                                                   const void *payload) {
    ev_head head = week_batch_state_refusal_head(kind, length);
    week_batch_state_refusal_reset();
    CHECK(test, !week_batch_fold(&week_batch_state_refusal_state, &head, payload));
    CHECK_EQ_U64(test, week_batch_count(&week_batch_state_refusal_state), 0);
    CHECK_EQ_U64(test, week_batch_unapplied(&week_batch_state_refusal_state), 1);
    CHECK_EQ_U64(test, week_batch_state_refusal_state.wake_s, 0);
}

static void t_week_batch_state_refusal_fold_short_wake(ctest_t *test) {
    clock_wake wake = {.after_s = 5u, .from_s = 0u};
    week_batch_state_refusal_clock_refused(test, EDITORIAL_CLOCK_WAKE, 7u, &wake);
}

static void t_week_batch_state_refusal_fold_long_wake(ctest_t *test) {
    clock_wake wake = {.after_s = 5u, .from_s = 0u};
    week_batch_state_refusal_clock_refused(test, EDITORIAL_CLOCK_WAKE, 9u, &wake);
}

static void t_week_batch_state_refusal_fold_short_tick(ctest_t *test) {
    clock_tick tick = {.missed = 1u, .at_s = 50u, .asked_s = 50u, .reserved = 0u};
    week_batch_state_refusal_clock_refused(test, EDITORIAL_CLOCK_TICK, 15u, &tick);
}

static void t_week_batch_state_refusal_fold_long_tick(ctest_t *test) {
    clock_tick tick = {.missed = 1u, .at_s = 50u, .asked_s = 50u, .reserved = 0u};
    week_batch_state_refusal_clock_refused(test, EDITORIAL_CLOCK_TICK, 17u, &tick);
}

static void t_week_batch_state_refusal_count_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, week_batch_count(NULL), 0);
}

static void t_week_batch_state_refusal_unapplied_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, week_batch_unapplied(NULL), 0);
}

static void t_week_batch_state_refusal_is_released_null_state(ctest_t *test) {
    CHECK(test, !week_batch_is_released(NULL, 1u, 100));
}

static void t_week_batch_state_refusal_find_record_null_state(ctest_t *test) {
    CHECK(test, week_batch_find_record(NULL, 1u, 100) == NULL);
}

CTEST_SUITE("week_batch_state_refusal",
            {"fold_null_state", t_week_batch_state_refusal_fold_null_state},
            {"fold_null_head", t_week_batch_state_refusal_fold_null_head},
            {"fold_missing_payload", t_week_batch_state_refusal_fold_missing_payload},
            {"fold_unknown_kind", t_week_batch_state_refusal_fold_unknown_kind},
            {"fold_short_released", t_week_batch_state_refusal_fold_short_released},
            {"fold_long_released", t_week_batch_state_refusal_fold_long_released},
            {"fold_released_channel_zero", t_week_batch_state_refusal_fold_released_channel_zero},
            {"fold_released_channel_seventeen", t_week_batch_state_refusal_fold_released_channel_seventeen},
            {"fold_released_week_day_negative", t_week_batch_state_refusal_fold_released_week_day_negative},
            {"fold_released_week_day_too_large", t_week_batch_state_refusal_fold_released_week_day_too_large},
            {"fold_released_total_zero", t_week_batch_state_refusal_fold_released_total_zero},
            {"fold_released_total_too_large", t_week_batch_state_refusal_fold_released_total_too_large},
            {"fold_released_left_out_above_total",
             t_week_batch_state_refusal_fold_released_left_out_above_total},
            {"fold_released_complete_left_out_zero",
             t_week_batch_state_refusal_fold_released_complete_left_out_zero},
            {"fold_short_wake", t_week_batch_state_refusal_fold_short_wake},
            {"fold_long_wake", t_week_batch_state_refusal_fold_long_wake},
            {"fold_short_tick", t_week_batch_state_refusal_fold_short_tick},
            {"fold_long_tick", t_week_batch_state_refusal_fold_long_tick},
            {"count_null_state", t_week_batch_state_refusal_count_null_state},
            {"unapplied_null_state", t_week_batch_state_refusal_unapplied_null_state},
            {"is_released_null_state", t_week_batch_state_refusal_is_released_null_state},
            {"find_record_null_state", t_week_batch_state_refusal_find_record_null_state})
