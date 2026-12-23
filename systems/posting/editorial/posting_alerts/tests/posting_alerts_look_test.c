#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum { LOOK_ALERT_CHANNEL = 3, LOOK_ALERT_OTHER = 4 };

static posting_alerts_state look_alert_state;

static void look_alert_fold(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.kind = kind, .len = len, .time_us = INT64_C(1800000000000000)};
    CHECK(test, posting_alerts_fold(&look_alert_state, &head, payload));
}

static void look_alert_raise(ctest_t *test, uint8_t channel, uint8_t reason) {
    channels_alert event = {.failure_count = 96u, .http_status = 401u, .channel = channel, .reason = reason,
                            .stopped = reason <= CHANNELS_ALERT_REPEATED_FAILURE ? 1u : 0u};
    look_alert_fold(test, CHANNELS_ALERT, sizeof event, &event);
}

static void look_alert_confirm(ctest_t *test, uint8_t channel) {
    channels_confirmed event = {.pub_id = {5u}, .confirmed_utc = 1800000000, .channel = channel};
    look_alert_fold(test, CHANNELS_CONFIRMED, sizeof event, &event);
}

static void look_alert_switch(ctest_t *test, uint8_t channel, uint8_t enabled) {
    channels_switch_set event = {.person = 1u, .channel = channel, .enabled = enabled};
    look_alert_fold(test, CHANNELS_SWITCH_SET, sizeof event, &event);
}

static uint32_t look_alert_open(uint8_t kind) {
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &look_alert_state.records[slot];
        if (record->active != 0 && record->kind == kind) found += 1u;
    }
    return found;
}

static void t_look_alert_is_one_row_for_a_channel(ctest_t *test) {
    posting_alerts_init(&look_alert_state);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_LOOK_FAILED);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_LOOK_FAILED);
    look_alert_raise(test, LOOK_ALERT_OTHER, CHANNELS_ALERT_LOOK_FAILED);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_LOOK_FAILED), 2);
    CHECK_EQ_U64(test, posting_alerts_active(&look_alert_state), 2);
    CHECK_EQ_U64(test, look_alert_state.records[0].channel, LOOK_ALERT_CHANNEL);
    CHECK_EQ_U64(test, look_alert_state.records[0].count, 2);
    CHECK_EQ_U64(test, look_alert_state.records[0].severity, POSTING_ALERT_SEVERITY_PERSON);
    CHECK_EQ_U64(test, look_alert_state.unapplied, 0);
}

static void t_look_alert_closes_when_a_look_finds_a_post(ctest_t *test) {
    posting_alerts_init(&look_alert_state);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_LOOK_FAILED);
    look_alert_confirm(test, LOOK_ALERT_OTHER);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_LOOK_FAILED), 1);
    look_alert_confirm(test, LOOK_ALERT_CHANNEL);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_LOOK_FAILED), 0);
}

static void t_look_alert_closes_when_a_person_switches_on(ctest_t *test) {
    posting_alerts_init(&look_alert_state);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_LOOK_FAILED);
    look_alert_switch(test, LOOK_ALERT_CHANNEL, 0);
    look_alert_switch(test, LOOK_ALERT_OTHER, 1);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_LOOK_FAILED), 1);
    look_alert_switch(test, LOOK_ALERT_CHANNEL, 1);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_LOOK_FAILED), 0);
}

static void t_look_alert_is_not_added_to_a_stopped_channel(ctest_t *test) {
    posting_alerts_init(&look_alert_state);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_AUTH_EXPIRED);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_LOOK_FAILED);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_CHANNEL_HALTED), 1);
    CHECK_EQ_U64(test, posting_alerts_active(&look_alert_state), 1);
}

static void t_look_alert_is_not_added_to_a_failed_renewal(ctest_t *test) {
    channels_ended event = {.channel = LOOK_ALERT_CHANNEL, .operation = CHANNELS_OP_TOKEN_REFRESH, .http_status = 400u,
                            .result = CHANNELS_RESULT_AUTH_REFUSED};
    posting_alerts_init(&look_alert_state);
    look_alert_fold(test, CHANNELS_ENDED, sizeof event, &event);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_REFRESH_FAILED), 1);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_LOOK_FAILED);
    CHECK_EQ_U64(test, posting_alerts_active(&look_alert_state), 1);
}

static void t_look_alert_a_new_reason_of_a_later_build_is_left_out(ctest_t *test) {
    posting_alerts_init(&look_alert_state);
    look_alert_raise(test, LOOK_ALERT_CHANNEL, CHANNELS_ALERT_MAX + 1u);
    CHECK_EQ_U64(test, posting_alerts_active(&look_alert_state), 0);
    CHECK_EQ_U64(test, look_alert_state.unapplied, 1);
}

static void look_alert_of_pub(ctest_t *test, uint8_t pub, uint8_t reason) {
    channels_alert event = {.pub_id = {pub}, .channel = LOOK_ALERT_CHANNEL, .reason = reason};
    look_alert_fold(test, CHANNELS_ALERT, sizeof event, &event);
}

static void t_look_alert_not_seen_closes_when_this_post_is_seen(ctest_t *test) {
    posting_alerts_init(&look_alert_state);
    look_alert_of_pub(test, 5u, CHANNELS_ALERT_NOT_SEEN);
    look_alert_of_pub(test, 6u, CHANNELS_ALERT_NOT_SEEN);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_NOT_SEEN), 2);
    CHECK_EQ_U64(test, posting_alerts_active(&look_alert_state), 2);
    look_alert_confirm(test, LOOK_ALERT_CHANNEL);
    CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_NOT_SEEN), 1);
    CHECK_EQ_U64(test, look_alert_state.records[1].active, 1);
    CHECK_EQ_U64(test, look_alert_state.unapplied, 0);
}

static void t_look_alert_not_seen_gives_way_to_a_clear_answer(ctest_t *test) {
    static const uint8_t reasons[2] = {CHANNELS_ALERT_POST_GONE, CHANNELS_ALERT_REJECTED_AFTER};
    static const uint8_t kinds[2] = {POSTING_ALERT_POST_GONE, POSTING_ALERT_REJECTED_AFTER};
    for (uint32_t index = 0; index < 2u; index++) {
        posting_alerts_init(&look_alert_state);
        look_alert_of_pub(test, 5u, CHANNELS_ALERT_NOT_SEEN);
        look_alert_of_pub(test, 5u, reasons[index]);
        CHECK_EQ_U64(test, look_alert_open(POSTING_ALERT_NOT_SEEN), 0);
        CHECK_EQ_U64(test, look_alert_open(kinds[index]), 1);
    }
}

CTEST_SUITE("posting_alerts_look",
            {"is_one_row_for_a_channel", t_look_alert_is_one_row_for_a_channel},
            {"closes_when_a_look_finds_a_post", t_look_alert_closes_when_a_look_finds_a_post},
            {"closes_when_a_person_switches_on", t_look_alert_closes_when_a_person_switches_on},
            {"is_not_added_to_a_stopped_channel", t_look_alert_is_not_added_to_a_stopped_channel},
            {"is_not_added_to_a_failed_renewal", t_look_alert_is_not_added_to_a_failed_renewal},
            {"a_new_reason_of_a_later_build_is_left_out", t_look_alert_a_new_reason_of_a_later_build_is_left_out},
            {"not_seen_closes_when_this_post_is_seen", t_look_alert_not_seen_closes_when_this_post_is_seen},
            {"not_seen_gives_way_to_a_clear_answer", t_look_alert_not_seen_gives_way_to_a_clear_answer})
