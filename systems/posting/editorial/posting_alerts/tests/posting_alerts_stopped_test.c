#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { STOPPED_DUE = 1800000000, STOPPED_LAST = STOPPED_DUE + 21600, STOPPED_CHANNEL = 3, STOPPED_DAY = 86400 };

static posting_alerts_state stopped_state;
static const uint8_t stopped_post[EDITORIAL_ID_BYTES] = {0x10, 1};

static void stopped_fold(ctest_t *test, uint16_t kind, int64_t utc, ev_bytes payload) {
    ev_head head = {.kind = kind, .len = payload.len, .time_us = utc * 1000000};
    CHECK(test, posting_alerts_fold(&stopped_state, &head, payload.bytes));
}

static void stopped_switch(ctest_t *test, uint8_t enabled, int64_t utc) {
    channels_switch_set event = {.person = 7u, .channel = STOPPED_CHANNEL, .enabled = enabled};
    unsigned char bytes[sizeof event];
    memcpy(bytes, &event, sizeof event);
    stopped_fold(test, CHANNELS_SWITCH_SET, utc, (ev_bytes){.bytes = bytes, .len = sizeof event});
}

static void stopped_halt(ctest_t *test, int64_t utc) {
    channels_alert event = {.channel = STOPPED_CHANNEL, .reason = CHANNELS_ALERT_AUTH_EXPIRED, .stopped = 1u};
    unsigned char bytes[sizeof event];
    memcpy(bytes, &event, sizeof event);
    stopped_fold(test, CHANNELS_ALERT, utc, (ev_bytes){.bytes = bytes, .len = sizeof event});
}

static void stopped_start(ctest_t *test, int64_t utc) {
    ev_started event = {.starts = 1u};
    unsigned char bytes[sizeof event];
    memcpy(bytes, &event, sizeof event);
    stopped_fold(test, EV_KIND_STARTED, utc, (ev_bytes){.bytes = bytes, .len = sizeof event});
}

static uint8_t stopped_missed(ctest_t *test, int64_t utc) {
    editorial_post_missed event = {.due_utc = STOPPED_DUE, .revision = 1u, .channel = STOPPED_CHANNEL};
    unsigned char bytes[sizeof event];
    const posting_alert_record *record;
    memcpy(event.post_id, stopped_post, EDITORIAL_ID_BYTES);
    memcpy(bytes, &event, sizeof event);
    stopped_fold(test, EDITORIAL_POST_MISSED, utc, (ev_bytes){.bytes = bytes, .len = sizeof event});
    record = posting_alerts_missed_of(&stopped_state, stopped_post);
    CHECK(test, record != NULL);
    if (record == NULL) return 0;
    CHECK_EQ_U64(test, record->severity, record->reason == MISSED_WORDS_CHANNEL_OFF ? POSTING_ALERT_SEVERITY_INFO
                                                                                     : POSTING_ALERT_SEVERITY_PERSON);
    return record->reason;
}

static void stopped_open(ctest_t *test) {
    posting_alerts_init(&stopped_state);
    stopped_start(test, STOPPED_DUE - 30 * STOPPED_DAY);
}

static void t_stopped_the_channel_was_never_switched_on(ctest_t *test) {
    stopped_open(test);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 1), MISSED_WORDS_CHANNEL_OFF);
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE + STOPPED_DAY);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_DUE + STOPPED_DAY + 1), MISSED_WORDS_CHANNEL_OFF);
}

static void t_stopped_a_halt_before_the_first_switch_on_is_off(ctest_t *test) {
    stopped_open(test);
    stopped_halt(test, STOPPED_DUE - STOPPED_DAY);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 1), MISSED_WORDS_CHANNEL_OFF);
    stopped_open(test);
    stopped_halt(test, STOPPED_DUE - STOPPED_DAY);
    stopped_start(test, STOPPED_LAST + 5);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 6), MISSED_WORDS_CHANNEL_OFF);
    stopped_open(test);
    stopped_halt(test, STOPPED_DUE - STOPPED_DAY);
    stopped_start(test, STOPPED_LAST + 5);
    stopped_switch(test, 1u, STOPPED_LAST + 9);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 10), MISSED_WORDS_CHANNEL_OFF);
}

static void t_stopped_key_restart_and_switch_on_in_a_row(ctest_t *test) {
    stopped_open(test);
    stopped_start(test, STOPPED_DUE + STOPPED_DAY);
    stopped_switch(test, 1u, STOPPED_DUE + STOPPED_DAY + 5);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_DUE + STOPPED_DAY + 6), MISSED_WORDS_CHANNEL_OFF);
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - STOPPED_DAY);
    stopped_halt(test, STOPPED_DUE - 60);
    stopped_start(test, STOPPED_DUE + STOPPED_DAY);
    stopped_switch(test, 1u, STOPPED_DUE + STOPPED_DAY + 5);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_DUE + STOPPED_DAY + 6), MISSED_WORDS_CHANNEL_STOPPED);
}

static void t_stopped_the_server_only_when_the_channel_was_on(ctest_t *test) {
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - STOPPED_DAY);
    stopped_start(test, STOPPED_LAST + 1);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 2), MISSED_WORDS_SERVER_DOWN);
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - STOPPED_DAY);
    stopped_start(test, STOPPED_LAST);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 2), MISSED_WORDS_LATE);
}

static void t_stopped_the_last_second_it_could_go_decides(ctest_t *test) {
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_LAST);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 1), MISSED_WORDS_LATE);
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_LAST + 1);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 2), MISSED_WORDS_CHANNEL_OFF);
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE);
    stopped_switch(test, 0u, STOPPED_LAST);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 9), MISSED_WORDS_CHANNEL_OFF);
}

static void stopped_renew(ctest_t *test, uint8_t result, int64_t utc) {
    channels_ended ended = {.operation = CHANNELS_OP_TOKEN_REFRESH, .channel = STOPPED_CHANNEL, .result = result};
    unsigned char bytes[sizeof ended];
    memcpy(bytes, &ended, sizeof ended);
    stopped_fold(test, CHANNELS_ENDED, utc, (ev_bytes){.bytes = bytes, .len = sizeof ended});
}

static void t_stopped_a_new_key_ends_the_halt(ctest_t *test) {
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - STOPPED_DAY);
    stopped_halt(test, STOPPED_DUE - 60);
    stopped_renew(test, CHANNELS_RESULT_REFRESHED, STOPPED_DUE + 5);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 1), MISSED_WORDS_LATE);
}

static void t_stopped_a_refused_renewal_stops_the_channel(ctest_t *test) {
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - STOPPED_DAY);
    stopped_renew(test, CHANNELS_RESULT_AUTH_REFUSED, STOPPED_DUE - 60);
    stopped_halt(test, STOPPED_DUE - 60);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 1), MISSED_WORDS_CHANNEL_STOPPED);
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - 2 * STOPPED_DAY);
    stopped_renew(test, CHANNELS_RESULT_AUTH_REFUSED, STOPPED_DUE - STOPPED_DAY);
    stopped_switch(test, 1u, STOPPED_DUE - STOPPED_DAY + 60);
    stopped_renew(test, CHANNELS_RESULT_AUTH_REFUSED, STOPPED_DUE - 600);
    CHECK_EQ_U64(test, stopped_missed(test, STOPPED_LAST + 1), MISSED_WORDS_CHANNEL_STOPPED);
}

static editorial_post_drafted stopped_draft_fact(uint32_t num, int64_t start_utc) {
    editorial_post_drafted event = {.revision = 1u, .channel = STOPPED_CHANNEL, .event_start_utc = start_utc, .brand = 1u, .kind = 1u};
    event.post_id[0] = 0x20u;
    memcpy(event.post_id + 1, &num, sizeof num);
    memcpy(event.lang, "en", EDITORIAL_LANG_BYTES);
    return event;
}

static void stopped_drafted(ctest_t *test, const editorial_post_drafted *event, int64_t utc) {
    static unsigned char bytes[sizeof *event];
    memcpy(bytes, event, sizeof *event);
    stopped_fold(test, EDITORIAL_POST_DRAFTED, utc, (ev_bytes){.bytes = bytes, .len = sizeof bytes});
}

static void stopped_draft(ctest_t *test, uint32_t num, int64_t start_utc, int64_t utc) {
    editorial_post_drafted event = stopped_draft_fact(num, start_utc);
    stopped_drafted(test, &event, utc);
}

static void stopped_drafts_from(ctest_t *test, uint32_t first, uint32_t last) {
    for (uint32_t num = first; num <= last; num++) stopped_draft(test, num, STOPPED_DUE, STOPPED_DUE - STOPPED_DAY);
}

static void t_stopped_a_draft_without_an_event_is_never_the_finished_one(ctest_t *test) {
    editorial_post_drafted event = stopped_draft_fact(1u, STOPPED_DUE);
    posting_approval_mark_no_event(event.event_id);
    stopped_open(test);
    stopped_drafted(test, &event, STOPPED_DUE - 2 * STOPPED_DAY);
    stopped_drafts_from(test, 2u, POSTING_ALERTS_CAP);
    CHECK_EQ_U64(test, posting_alerts_active(&stopped_state), 512);
    stopped_draft(test, 600u, STOPPED_DUE + 20 * STOPPED_DAY, STOPPED_DUE + 7 * STOPPED_DAY + 1);
    CHECK_EQ_U64(test, posting_alerts_dropped(&stopped_state), 0);
    CHECK_EQ_U64(test, stopped_state.records[0].post_id[1], 1);
    CHECK_EQ_U64(test, stopped_state.records[0].active, 1);
}

static void t_stopped_a_full_table_gives_up_finished_drafts_first(ctest_t *test) {
    stopped_open(test);
    stopped_switch(test, 1u, STOPPED_DUE - 5 * STOPPED_DAY);
    stopped_halt(test, STOPPED_DUE - 4 * STOPPED_DAY);
    stopped_drafts_from(test, 1u, POSTING_ALERTS_CAP - 1u);
    CHECK_EQ_U64(test, posting_alerts_active(&stopped_state), 512);
    stopped_draft(test, 600u, STOPPED_DUE + 20 * STOPPED_DAY, STOPPED_DUE + 7 * STOPPED_DAY + 1);
    CHECK_EQ_U64(test, posting_alerts_active(&stopped_state), 512);
    CHECK_EQ_U64(test, posting_alerts_dropped(&stopped_state), 0);
    CHECK_EQ_U64(test, stopped_state.records[0].kind, POSTING_ALERT_CHANNEL_HALTED);
    CHECK_EQ_U64(test, stopped_state.records[0].active, 1);
}

CTEST_SUITE("posting_alerts_stopped",
            {"the_channel_was_never_switched_on", t_stopped_the_channel_was_never_switched_on},
            {"a_halt_before_the_first_switch_on_is_off", t_stopped_a_halt_before_the_first_switch_on_is_off},
            {"key_restart_and_switch_on_in_a_row", t_stopped_key_restart_and_switch_on_in_a_row},
            {"the_server_only_when_the_channel_was_on", t_stopped_the_server_only_when_the_channel_was_on},
            {"the_last_second_it_could_go_decides", t_stopped_the_last_second_it_could_go_decides},
            {"a_new_key_ends_the_halt", t_stopped_a_new_key_ends_the_halt},
            {"a_refused_renewal_stops_the_channel", t_stopped_a_refused_renewal_stops_the_channel},
            {"a_draft_without_an_event_is_never_the_finished_one", t_stopped_a_draft_without_an_event_is_never_the_finished_one},
            {"a_full_table_gives_up_finished_drafts_first", t_stopped_a_full_table_gives_up_finished_drafts_first})
