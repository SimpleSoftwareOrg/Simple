#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

static posting_alerts_state raise_state;

static bool posting_alerts_raise_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.time_us = time_us;
    return posting_alerts_fold(&raise_state, &head, payload);
}

static void posting_alerts_raise_id(uint8_t out[16], uint8_t tag, uint32_t num) {
    memset(out, 0, 16);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

static void posting_alerts_raise_pub_due(const uint8_t pub_id[16], const uint8_t post_id[16], uint8_t channel) {
    editorial_pub_due event = {.channel = channel, .mode = 1, .revision = 1};
    memcpy(event.pub_id, pub_id, 16);
    memcpy(event.post_id, post_id, 16);
    (void)posting_alerts_raise_fold(EDITORIAL_PUB_DUE, &event, sizeof event, 1000000000);
}

static void posting_alerts_raise_channel_subject(uint8_t channel, uint8_t subject[16]) {
    memset(subject, 0, 16);
    subject[0] = channel;
}

static const posting_alert_record *posting_alerts_raise_find(uint8_t kind, const uint8_t subject[16]) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &raise_state.records[slot];
        if (record->active == 0 || record->kind != kind) continue;
        if (memcmp(record->subject, subject, 16) == 0) return record;
    }
    return NULL;
}

static void t_layout_and_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(posting_alert_record), 88);
    CHECK_EQ_U64(test, sizeof(posting_alert_link), 56);
    CHECK_EQ_U64(test, sizeof(posting_alerts_key_row), 16);
    CHECK_EQ_U64(test, sizeof(posting_alerts_state), 551000);
    CHECK_EQ_U64(test, offsetof(posting_alert_record, site_id), 58);
    CHECK_EQ_U64(test, offsetof(posting_alert_record, person), 60);
    CHECK_EQ_U64(test, offsetof(posting_alert_record, week_day), 64);
    CHECK_EQ_U64(test, offsetof(posting_alert_record, left_out), 68);
    CHECK_EQ_U64(test, offsetof(posting_alert_record, total), 70);
    CHECK_EQ_U64(test, offsetof(posting_alert_record, due_utc), 72);
    CHECK_EQ_U64(test, POSTING_ALERTS_CAP, 512);
    CHECK_EQ_U64(test, POSTING_ALERT_MAX, 19);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_DESK_JOB), 1);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_DRAFT_WAIT), 2);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_PUB_WAIT), 2);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_DESK_STOPPED), 2);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_WEEK_BATCH_INCOMPLETE), 2);
    CHECK_EQ_U64(test, posting_alerts_severity(POSTING_ALERT_POST_MISSED), 2);
}

static void t_draft_wait_raise_and_repeat_updates(ctest_t *test) {
    editorial_post_drafted event;
    uint8_t post_id[16];
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(post_id, 0x10u, 1u);
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, post_id, 16);
    event.channel = 3u;
    event.revision = 1u;
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_POST_DRAFTED, &event, 224u, 2000000000));
    record = posting_alerts_raise_find(POSTING_ALERT_DRAFT_WAIT, post_id);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->count, 1);
    CHECK_EQ_U64(test, record->channel, 3);
    CHECK_EQ_U64(test, record->first_us, 2000000000);
    event.revision = 2u;
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_POST_DRAFTED, &event, 224u, 3000000000));
    CHECK_EQ_U64(test, posting_alerts_active(&raise_state), 1);
    CHECK_EQ_U64(test, record->count, 2);
    CHECK_EQ_U64(test, record->first_us, 2000000000);
    CHECK_EQ_U64(test, record->last_us, 3000000000);
}

static void t_pub_wait_raise_uses_link_and_reason(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    editorial_pub_waits_person wait = {.channel = 2u, .reason = 2u};
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(pub_id, 0x30u, 5u);
    posting_alerts_raise_id(post_id, 0x10u, 5u);
    posting_alerts_raise_pub_due(pub_id, post_id, 2u);
    memcpy(wait.pub_id, pub_id, 16);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_PUB_WAITS_PERSON, &wait, sizeof wait, 4000000000));
    record = posting_alerts_raise_find(POSTING_ALERT_PUB_WAIT, pub_id);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->reason, 2);
    CHECK_EQ_U64(test, record->channel, 2);
    CHECK_EQ_MEM(test, record->post_id, 16, post_id, 16);
}

static uint32_t raise_looks_told(ctest_t *test, uint32_t looks) {
    editorial_pub_waits_person wait = {.channel = 2u, .reason = EDITORIAL_WAIT_UNKNOWN};
    channels_alert lost = {.channel = 2u, .reason = CHANNELS_ALERT_UNKNOWN_GAVE_UP, .failure_count = looks};
    const posting_alert_record *record;
    uint8_t pub_id[16], post_id[16];
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(pub_id, 0x30u, 5u);
    posting_alerts_raise_id(post_id, 0x10u, 5u);
    posting_alerts_raise_pub_due(pub_id, post_id, 2u);
    memcpy(wait.pub_id, pub_id, 16);
    memcpy(lost.pub_id, pub_id, 16);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ALERT, &lost, sizeof lost, 4000000000));
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_PUB_WAITS_PERSON, &wait, sizeof wait, 4000000000));
    CHECK(test, posting_alerts_raise_find(POSTING_ALERT_UNKNOWN_GAVE_UP, pub_id) == NULL);
    record = posting_alerts_raise_find(POSTING_ALERT_PUB_WAIT, pub_id);
    return record == NULL ? UINT32_MAX : record->total;
}

static void t_pub_wait_keeps_how_many_looks_there_were(ctest_t *test) {
    CHECK_EQ_U64(test, raise_looks_told(test, 5u), 5u);
    CHECK_EQ_U64(test, raise_looks_told(test, 0u), 0u);
    CHECK_EQ_U64(test, raise_looks_told(test, CHANNELS_CHECKS_MAX), CHANNELS_CHECKS_MAX);
    CHECK_EQ_U64(test, raise_looks_told(test, CHANNELS_CHECKS_MAX + 1u), 0u);
}

static void t_channel_alerts_raise_channel_and_publication_kinds(ctest_t *test) {
    uint8_t pub_id[16], post_id[16], subject[16];
    channels_alert alert = {.channel = 4u, .reason = 1u, .stopped = 1u};
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(pub_id, 0x30u, 6u);
    posting_alerts_raise_id(post_id, 0x10u, 6u);
    posting_alerts_raise_pub_due(pub_id, post_id, 4u);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ALERT, &alert, sizeof alert, 5000000000));
    posting_alerts_raise_channel_subject(4u, subject);
    record = posting_alerts_raise_find(POSTING_ALERT_CHANNEL_HALTED, subject);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->reason, 1);
    alert.reason = 4u;
    memcpy(alert.pub_id, pub_id, 16);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ALERT, &alert, sizeof alert, 6000000000));
    record = posting_alerts_raise_find(POSTING_ALERT_UNKNOWN_GAVE_UP, pub_id);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->reason, 4);
}

static void t_refresh_failed_and_post_gone_raise(ctest_t *test) {
    uint8_t pub_id[16], subject[16];
    channels_ended ended = {.channel = 5u, .operation = 5u, .result = 6u};
    channels_alert alert = {.channel = 5u, .reason = 5u};
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ENDED, &ended, sizeof ended, 7000000000));
    posting_alerts_raise_channel_subject(5u, subject);
    record = posting_alerts_raise_find(POSTING_ALERT_REFRESH_FAILED, subject);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->reason, 0);
    posting_alerts_raise_id(pub_id, 0x30u, 7u);
    memcpy(alert.pub_id, pub_id, 16);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ALERT, &alert, sizeof alert, 8000000000));
    record = posting_alerts_raise_find(POSTING_ALERT_POST_GONE, pub_id);
    CHECK(test, record != NULL);
    alert.reason = 6u;
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ALERT, &alert, sizeof alert, 9000000000));
    record = posting_alerts_raise_find(POSTING_ALERT_REJECTED_AFTER, pub_id);
    CHECK(test, record != NULL);
}

static void t_manual_raise(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    assist_manual_opened opened = {.channel = 6u, .revision = 1u};
    assist_manual_alerted alerted = {.channel = 6u, .revision = 1u};
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(pub_id, 0x30u, 8u);
    posting_alerts_raise_id(post_id, 0x10u, 8u);
    memcpy(opened.pub_id, pub_id, 16);
    memcpy(opened.post_id, post_id, 16);
    CHECK(test, posting_alerts_raise_fold(ASSIST_MANUAL_OPENED, &opened, sizeof opened, 1000000000));
    memcpy(alerted.pub_id, pub_id, 16);
    CHECK(test, posting_alerts_raise_fold(ASSIST_MANUAL_ALERTED, &alerted, sizeof alerted, 1100000000));
    record = posting_alerts_raise_find(POSTING_ALERT_MANUAL_PACK, pub_id);
    CHECK(test, record != NULL && record->post_id[0] == post_id[0]);
}

static const posting_alert_record *raise_find_desk(uint16_t site_id, uint8_t reason) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &raise_state.records[slot];
        if (record->active == 0 || record->kind != POSTING_ALERT_DESK_STOPPED) continue;
        if (record->site_id == site_id && record->reason == reason) return record;
    }
    return NULL;
}

static void raise_desk_setup_job(uint32_t num, uint8_t channel, const uint8_t post_id[16],
                                 const uint8_t job_id[16]) {
    uint8_t pub_id[16];
    assist_job_opened job = {.channel = channel, .revision = 1u, .playbook_name_bytes = 1u};
    posting_alerts_raise_id(pub_id, 0x30u, num);
    memcpy(job.job_id, job_id, 16);
    memcpy(job.pub_id, pub_id, 16);
    memcpy(job.post_id, post_id, 16);
    job.playbook_name[0] = 'p';
    (void)posting_alerts_raise_fold(ASSIST_JOB_OPENED, &job, sizeof job, 1200000000);
}

static void raise_desk_report(uint32_t num, const uint8_t job_id[16], uint8_t reason, int64_t time_us) {
    uint8_t pub_id[16];
    assist_job_reported report = {.channel = 7u, .result = 4u, .stop_reason = reason};
    posting_alerts_raise_id(pub_id, 0x30u, num);
    memcpy(report.job_id, job_id, 16);
    memcpy(report.pub_id, pub_id, 16);
    (void)posting_alerts_raise_fold(ASSIST_JOB_REPORTED, &report, sizeof report, time_us);
}

static void raise_desk_first(ctest_t *test, const uint8_t post_one[16], const uint8_t job_one[16]) {
    const posting_alert_record *record;
    raise_desk_setup_job(8u, 7u, post_one, job_one);
    record = posting_alerts_raise_find(POSTING_ALERT_DESK_JOB, job_one);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->severity, 1);
    raise_desk_report(8u, job_one, 4u, 1300000000);
    record = raise_find_desk(23u, 4u);
    CHECK(test, record != NULL);
    if (record != NULL) {
        CHECK_EQ_U64(test, record->count, 1);
        CHECK_EQ_MEM(test, record->post_id, 16, post_one, 16);
    }
}

static void raise_desk_repeat(ctest_t *test, const uint8_t post_two[16], const uint8_t job_two[16]) {
    const posting_alert_record *record;
    raise_desk_setup_job(9u, 7u, post_two, job_two);
    raise_desk_report(9u, job_two, 4u, 1400000000);
    record = raise_find_desk(23u, 4u);
    CHECK(test, record != NULL);
    if (record != NULL) {
        CHECK_EQ_U64(test, record->count, 2);
        CHECK_EQ_I64(test, record->first_us, 1300000000);
        CHECK_EQ_I64(test, record->last_us, 1400000000);
        CHECK_EQ_MEM(test, record->post_id, 16, post_two, 16);
    }
    raise_desk_report(9u, job_two, 5u, 1500000000);
    CHECK(test, raise_find_desk(23u, 5u) != NULL);
    CHECK_EQ_STR(test, posting_alerts_stop_action_text(4u), "Sign in at the console.");
    CHECK_EQ_STR(test, posting_alerts_action(POSTING_ALERT_DESK_STOPPED, 4u, true).name, "clear");
}

static void t_desk_raise(ctest_t *test) {
    uint8_t post_one[16], post_two[16], job_one[16], job_two[16];
    assist_desk_site_set site = {.site_id = 23u, .channel = 7u, .flags = 1u};
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(post_one, 0x10u, 8u);
    posting_alerts_raise_id(post_two, 0x10u, 9u);
    posting_alerts_raise_id(job_one, 0x40u, 8u);
    posting_alerts_raise_id(job_two, 0x40u, 9u);
    CHECK(test, posting_alerts_raise_fold(ASSIST_DESK_SITE_SET, &site, sizeof site, 1000000000));
    raise_desk_first(test, post_one, job_one);
    raise_desk_repeat(test, post_two, job_two);
}

static void t_pub_attention_raise(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    editorial_pub_attention attention = {.channel = 3u, .reason = 2u};
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(pub_id, 0x30u, 8u);
    posting_alerts_raise_id(post_id, 0x10u, 8u);
    memcpy(attention.pub_id, pub_id, 16);
    memcpy(attention.post_id, post_id, 16);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, 1400000000));
    record = posting_alerts_raise_find(POSTING_ALERT_PUB_ATTENTION, pub_id);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->reason, POSTING_ALERT_REASON_EVENT_REMOVED);
}

static void raise_drafted_for(ctest_t *test, uint32_t revision, int64_t start_utc) {
    editorial_post_drafted draft = {.revision = revision, .event_start_utc = start_utc, .channel = 3u, .brand = 1u,
                                    .lang = {'e', 'n'}, .origin = EDITORIAL_ORIGIN_SYSTEM};
    posting_alerts_raise_id(draft.post_id, 0x10u, 8u);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_POST_DRAFTED, &draft, sizeof draft, 1400000000));
}

static void raise_attention_is(ctest_t *test, uint8_t reason, uint8_t expected, int64_t start_utc) {
    editorial_pub_attention attention = {.channel = 3u, .reason = reason};
    const posting_alert_record *record;
    posting_alerts_raise_id(attention.pub_id, 0x30u, 8u);
    posting_alerts_raise_id(attention.post_id, 0x10u, 8u);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, 1400000000));
    record = posting_alerts_raise_find(POSTING_ALERT_PUB_ATTENTION, attention.pub_id);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    CHECK_EQ_U64(test, record->reason, expected);
    CHECK_EQ_I64(test, record->due_utc, start_utc);
}

static void t_a_changed_event_remembers_the_start_that_is_online(ctest_t *test) {
    posting_alerts_init(&raise_state);
    raise_drafted_for(test, 1u, 5000);
    raise_attention_is(test, EDITORIAL_ATTENTION_EVENT_CHANGED, POSTING_ALERT_REASON_EVENT, 5000);
    raise_drafted_for(test, 2u, 6000);
    raise_attention_is(test, EDITORIAL_ATTENTION_EVENT_CHANGED, POSTING_ALERT_REASON_EVENT, 5000);
    raise_attention_is(test, EDITORIAL_ATTENTION_EVENT_CANCELLED, POSTING_ALERT_REASON_EVENT_CANCELLED, 5000);
    raise_attention_is(test, EDITORIAL_ATTENTION_EVENT_HIDDEN, POSTING_ALERT_REASON_EVENT_HIDDEN, 5000);
    raise_attention_is(test, EDITORIAL_ATTENTION_ADDRESS_CHANGED, POSTING_ALERT_REASON_ADDRESS, 5000);
    raise_attention_is(test, EDITORIAL_ATTENTION_EVENT_CHANGED, POSTING_ALERT_REASON_EVENT, 5000);
}

static void raise_follow_is(ctest_t *test, uint8_t reason, uint8_t expected) {
    editorial_pub_follow_alert alert = {.revision = 1u, .channel = 3u, .reason = reason};
    const posting_alert_record *record;
    posting_alerts_raise_id(alert.pub_id, 0x30u, 8u);
    posting_alerts_raise_id(alert.post_id, 0x10u, 8u);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert, 1400000000));
    record = posting_alerts_raise_find(POSTING_ALERT_PUB_ATTENTION, alert.pub_id);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->reason, expected);
}

static void t_a_message_that_simple_could_not_change_keeps_its_words(ctest_t *test) {
    posting_alerts_init(&raise_state);
    for (uint8_t reason = EDITORIAL_FOLLOW_ALERT_CHANGED; reason <= EDITORIAL_FOLLOW_ALERT_FAILED; reason++) {
        raise_follow_is(test, reason, reason);
        CHECK(test, strstr(posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, reason), "by hand") != NULL);
    }
    raise_follow_is(test, EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED, POSTING_ALERT_REASON_CHANGE_REFUSED);
    raise_follow_is(test, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED, POSTING_ALERT_REASON_PLACE_MOVED);
    raise_follow_is(test, EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE, POSTING_ALERT_REASON_CANNOT_DELETE);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&raise_state), 0);
    raise_follow_is(test, EDITORIAL_FOLLOW_ALERT_MAX + 1, POSTING_ALERT_REASON_CANNOT_DELETE);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&raise_state), 1u);
}

static uint32_t raise_open_after_a_loss(ctest_t *test, uint8_t reason, uint8_t channel_reason) {
    editorial_pub_follow_alert refused = {.revision = 1u, .channel = 3u, .reason = reason};
    channels_alert lost = {.channel = 3u, .reason = channel_reason};
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(refused.pub_id, 0x30u, 8u);
    posting_alerts_raise_id(refused.post_id, 0x10u, 8u);
    memcpy(lost.pub_id, refused.pub_id, sizeof lost.pub_id);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_PUB_FOLLOW_ALERT, &refused, sizeof refused, 1400000000));
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ALERT, &lost, sizeof lost, 1500000000));
    return posting_alerts_active(&raise_state);
}

static void t_a_lost_repeat_takes_the_place_of_the_refused_deletion(ctest_t *test) {
    CHECK_EQ_U64(test, raise_open_after_a_loss(test, EDITORIAL_FOLLOW_ALERT_FAILED, CHANNELS_ALERT_UNKNOWN_GAVE_UP), 1u);
    CHECK_EQ_U64(test, raise_open_after_a_loss(test, EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED, CHANNELS_ALERT_UNKNOWN_GAVE_UP), 2u);
    CHECK_EQ_U64(test, raise_open_after_a_loss(test, EDITORIAL_FOLLOW_ALERT_FAILED, CHANNELS_ALERT_POST_GONE), 2u);
}

static void t_story_refused_raises_pub_attention(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    channels_story_refused story = {.channel = 4u, .reason = 2u};
    const posting_alert_record *record;
    posting_alerts_init(&raise_state);
    posting_alerts_raise_id(pub_id, 0x30u, 10u);
    posting_alerts_raise_id(post_id, 0x10u, 10u);
    posting_alerts_raise_pub_due(pub_id, post_id, 4u);
    memcpy(story.pub_id, pub_id, 16);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_STORY_REFUSED, &story, sizeof story, 1500000000));
    record = posting_alerts_raise_find(POSTING_ALERT_PUB_ATTENTION, pub_id);
    CHECK(test, record != NULL);
    if (record != NULL) {
        CHECK_EQ_U64(test, record->reason, 8);
        CHECK_EQ_U64(test, record->channel, 4);
        CHECK_EQ_MEM(test, record->post_id, 16, post_id, 16);
    }
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, 7u), "story has no image");
    CHECK_EQ_STR(test, posting_alerts_reason_text(POSTING_ALERT_PUB_ATTENTION, 8u), "story has many images");
    story.reason = 1u;
    CHECK(test, posting_alerts_raise_fold(CHANNELS_STORY_REFUSED, &story, sizeof story, 1600000000));
    if (record != NULL) CHECK_EQ_U64(test, record->reason, 7);
    story.reason = 0u;
    CHECK(test, posting_alerts_raise_fold(CHANNELS_STORY_REFUSED, &story, sizeof story, 1700000000));
    CHECK_EQ_U64(test, posting_alerts_unapplied(&raise_state), 1u);
}

static void t_invalid_stored_event_is_ignored_and_counted(ctest_t *test) {
    editorial_post_drafted event;
    posting_alerts_init(&raise_state);
    memset(&event, 0, sizeof event);
    event.channel = 17u;
    event.revision = 1u;
    event.post_id[0] = 1u;
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_POST_DRAFTED, &event, 224u, 1000000000));
    CHECK_EQ_U64(test, posting_alerts_active(&raise_state), 0);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&raise_state), 1);
    CHECK(test, !posting_alerts_fold(&raise_state, &(ev_head){.kind = 0xFFFFu, .len = 0}, NULL));
    CHECK_EQ_U64(test, posting_alerts_unapplied(&raise_state), 2);
}

static void t_a_pause_is_noted_and_is_no_alert(ctest_t *test) {
    channels_ended ended = {.channel = 4u, .operation = CHANNELS_OP_DELETE, .result = CHANNELS_RESULT_RATE_LIMITED, .wait_s = 30u};
    posting_alerts_init(&raise_state);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ENDED, &ended, sizeof ended, 2000000000));
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&raise_state.stops, 4u, 2010), 20u);
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&raise_state.stops, 4u, 2030), 0u);
    CHECK_EQ_U64(test, posting_alerts_active(&raise_state), 0u);
    ended.result = CHANNELS_RESULT_RETRY;
    posting_alerts_init(&raise_state);
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ENDED, &ended, sizeof ended, 2000000000));
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&raise_state.stops, 4u, 2010), 0u);
}

static void t_a_pause_ends_when_the_channel_gets_another_service(ctest_t *test) {
    channels_ended ended = {.channel = 4u, .operation = CHANNELS_OP_SEND, .result = CHANNELS_RESULT_RATE_LIMITED, .wait_s = 30u};
    editorial_channel_desc desc = {.channel = 4u, .service = CHANNELS_SERVICE_BUSINESS, .mode = EDITORIAL_MODE_API};
    posting_alerts_init(&raise_state);
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_CHANNEL_DESC, &desc, sizeof desc, 1000000000));
    CHECK(test, posting_alerts_raise_fold(CHANNELS_ENDED, &ended, sizeof ended, 2000000000));
    desc.mode = EDITORIAL_MODE_MANUAL;
    desc.service = CHANNELS_SERVICE_NONE;
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_CHANNEL_DESC, &desc, sizeof desc, 2001000000));
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&raise_state.stops, 4u, 2010), 20u);
    desc.mode = EDITORIAL_MODE_API;
    desc.service = CHANNELS_SERVICE_BROADCAST;
    CHECK(test, posting_alerts_raise_fold(EDITORIAL_CHANNEL_DESC, &desc, sizeof desc, 2002000000));
    CHECK_EQ_U64(test, posting_stops_pause_left_s(&raise_state.stops, 4u, 2010), 0u);
}

CTEST_SUITE("posting_alerts_raise",
            {"a_pause_ends_when_the_channel_gets_another_service", t_a_pause_ends_when_the_channel_gets_another_service},
            {"a_pause_is_noted_and_is_no_alert", t_a_pause_is_noted_and_is_no_alert},
            {"pub_wait_keeps_how_many_looks_there_were", t_pub_wait_keeps_how_many_looks_there_were},
            {"layout_and_limits_are_pinned", t_layout_and_limits_are_pinned},
            {"draft_wait_raise_and_repeat_updates", t_draft_wait_raise_and_repeat_updates},
            {"pub_wait_raise_uses_link_and_reason", t_pub_wait_raise_uses_link_and_reason},
            {"channel_alerts_raise_channel_and_publication_kinds", t_channel_alerts_raise_channel_and_publication_kinds},
            {"refresh_failed_and_post_gone_raise", t_refresh_failed_and_post_gone_raise},
            {"manual_raise", t_manual_raise},
            {"desk_raise", t_desk_raise},
            {"pub_attention_raise", t_pub_attention_raise},
            {"a_changed_event_remembers_the_start_that_is_online", t_a_changed_event_remembers_the_start_that_is_online},
            {"a_message_that_simple_could_not_change_keeps_its_words", t_a_message_that_simple_could_not_change_keeps_its_words},
            {"a_lost_repeat_takes_the_place_of_the_refused_deletion", t_a_lost_repeat_takes_the_place_of_the_refused_deletion},
            {"story_refused_raises_pub_attention", t_story_refused_raises_pub_attention},
            {"invalid_stored_event_is_ignored_and_counted", t_invalid_stored_event_is_ignored_and_counted})
