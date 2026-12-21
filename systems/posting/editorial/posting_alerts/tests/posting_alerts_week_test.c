#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

static posting_alerts_state week_alert_state;

static void week_alert_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.time_us = time_us;
    (void)posting_alerts_fold(&week_alert_state, &head, payload);
}

static const posting_alert_record *week_alert_find(void) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (week_alert_state.records[slot].active != 0u) return &week_alert_state.records[slot];
    }
    return NULL;
}

static void t_week_batch_released_raises_incomplete_alert(ctest_t *test) {
    editorial_week_batch_released event = {.week_day = 20612, .total = 3, .left_out = 1, .channel = 4};
    const posting_alert_record *record;
    posting_alerts_init(&week_alert_state);
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 5000000);
    CHECK_EQ_U64(test, posting_alerts_active(&week_alert_state), 1);
    record = week_alert_find();
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->kind, 12);
    CHECK_EQ_U64(test, record->severity, 2);
    CHECK_EQ_U64(test, record->channel, 4);
    CHECK_EQ_U64(test, record->week_day, 20612);
    CHECK_EQ_U64(test, record->left_out, 1);
    CHECK_EQ_U64(test, record->total, 3);
    CHECK_EQ_STR(test, posting_alerts_kind_name(record->kind), "week_batch_incomplete");
    CHECK_EQ_STR(test, posting_alerts_reason_text(record->kind, record->reason), "week batch released incomplete");
    CHECK_EQ_STR(test, posting_alerts_action(record->kind, record->reason, false).name, "review");
}

static void t_week_batch_released_complete_raises_no_alert(ctest_t *test) {
    editorial_week_batch_released event = {.week_day = 20612, .total = 3, .left_out = 0, .channel = 4};
    posting_alerts_init(&week_alert_state);
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 5000000);
    CHECK_EQ_U64(test, posting_alerts_active(&week_alert_state), 0);
}

static void t_week_batch_released_rejects_bad_counts(ctest_t *test) {
    editorial_week_batch_released event = {.week_day = 20612, .total = 2, .left_out = 3, .channel = 4};
    posting_alerts_init(&week_alert_state);
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 5000000);
    CHECK_EQ_U64(test, posting_alerts_active(&week_alert_state), 0);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&week_alert_state), 1);
    event.left_out = 1;
    event.channel = 0;
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 5000000);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&week_alert_state), 2);
}

static void t_week_batch_alert_repeats_same_week_without_duplicate(ctest_t *test) {
    editorial_week_batch_released event = {.week_day = 20612, .total = 4, .left_out = 2, .channel = 4};
    posting_alerts_init(&week_alert_state);
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 5000000);
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 6000000);
    CHECK_EQ_U64(test, posting_alerts_active(&week_alert_state), 1);
    CHECK_EQ_U64(test, week_alert_find()->count, 2);
    event.channel = 5;
    week_alert_fold(EDITORIAL_WEEK_BATCH_RELEASED, &event, sizeof event, 7000000);
    CHECK_EQ_U64(test, posting_alerts_active(&week_alert_state), 2);
}

CTEST_SUITE("posting_alerts_week",
            {"week_batch_released_raises_incomplete_alert", t_week_batch_released_raises_incomplete_alert},
            {"week_batch_released_complete_raises_no_alert", t_week_batch_released_complete_raises_no_alert},
            {"week_batch_released_rejects_bad_counts", t_week_batch_released_rejects_bad_counts},
            {"week_batch_alert_repeats_same_week_without_duplicate",
             t_week_batch_alert_repeats_same_week_without_duplicate})
