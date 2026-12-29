#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

static posting_alerts_state close_state;

static void posting_alerts_close_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.time_us = time_us;
    (void)posting_alerts_fold(&close_state, &head, payload);
}

static void posting_alerts_close_id(uint8_t out[16], uint8_t tag, uint32_t num) {
    memset(out, 0, 16);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

static void posting_alerts_close_channel_subject(uint8_t channel, uint8_t subject[16]) {
    memset(subject, 0, 16);
    subject[0] = channel;
}

static uint32_t posting_alerts_close_count(uint8_t kind) {
    uint32_t total = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (close_state.records[slot].active != 0 && close_state.records[slot].kind == kind) total += 1u;
    }
    return total;
}

static void posting_alerts_close_raise_draft(const uint8_t post_id[16], uint8_t channel) {
    editorial_post_drafted event;
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, post_id, 16);
    event.channel = channel;
    event.revision = 1u;
    posting_alerts_close_fold(EDITORIAL_POST_DRAFTED, &event, 224u, 1000000000);
}

static void posting_alerts_close_link_pub(const uint8_t pub_id[16], const uint8_t post_id[16], uint8_t channel) {
    editorial_pub_due due = {.channel = channel, .mode = 1u, .revision = 1u};
    memcpy(due.pub_id, pub_id, 16);
    memcpy(due.post_id, post_id, 16);
    posting_alerts_close_fold(EDITORIAL_PUB_DUE, &due, sizeof due, 1000000000);
}

static void posting_alerts_close_raise_pub(const uint8_t pub_id[16], const uint8_t post_id[16], uint8_t channel) {
    editorial_pub_waits_person wait = {.channel = channel, .reason = 2u};
    posting_alerts_close_link_pub(pub_id, post_id, channel);
    memcpy(wait.pub_id, pub_id, 16);
    posting_alerts_close_fold(EDITORIAL_PUB_WAITS_PERSON, &wait, sizeof wait, 2000000000);
}

static void posting_alerts_close_raise_channel(uint8_t channel) {
    channels_alert alert = {.channel = channel, .reason = 1u, .stopped = 1u};
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 1000000000);
}

static void posting_alerts_close_post_withdrawn(const uint8_t post_id[16]) {
    editorial_post_withdrawn event;
    memset(&event, 0, sizeof event);
    memcpy(event.post_id, post_id, 16);
    event.revision = 1u;
    posting_alerts_close_fold(EDITORIAL_POST_WITHDRAWN, &event, 32u, 9000000000);
}

static void posting_alerts_close_clear(uint16_t site_id, uint8_t reason, uint32_t person, int64_t time_us) {
    editorial_desk_cleared event = {.person = person, .site_id = site_id, .reason = reason};
    posting_alerts_close_fold(EDITORIAL_DESK_CLEARED, &event, sizeof event, time_us);
}

static const posting_alert_record *posting_alerts_close_desk(uint16_t site_id, uint8_t reason, uint8_t active) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &close_state.records[slot];
        if (record->kind != POSTING_ALERT_DESK_STOPPED || record->active != active) continue;
        if (record->site_id == site_id && record->reason == reason) return record;
    }
    return NULL;
}

static void posting_alerts_close_pub_live(const uint8_t pub_id[16], uint8_t channel) {
    editorial_pub_live live = {.channel = channel, .actor = 1u, .confirmed = 1u};
    memcpy(live.pub_id, pub_id, 16);
    posting_alerts_close_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, 9000000000);
}

static void posting_alerts_close_pub_failed(const uint8_t pub_id[16], uint8_t channel) {
    editorial_pub_failed failed = {.channel = channel, .actor = 1u};
    memcpy(failed.pub_id, pub_id, 16);
    posting_alerts_close_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed, 9000000000);
}

static void posting_alerts_close_switch_on(uint8_t channel) {
    channels_switch_set toggle = {.person = 1u, .channel = channel, .enabled = 1u};
    posting_alerts_close_fold(CHANNELS_SWITCH_SET, &toggle, sizeof toggle, 9000000000);
}

static void t_draft_wait_closes_on_approved_stale_rejected_withdrawn(ctest_t *test) {
    uint8_t post_id[16];
    editorial_post_approved approved = {.revision = 1u, .person = 1u};
    editorial_post_stale stale = {.revision = 1u, .reason = 1u};
    editorial_post_rejected rejected = {.revision = 1u, .person = 1u, .reason = 1u, .actor = 2u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(post_id, 0x10u, 1u);
    posting_alerts_close_raise_draft(post_id, 1u);
    memcpy(approved.post_id, post_id, 16);
    posting_alerts_close_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, 2000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_DRAFT_WAIT), 0);
    posting_alerts_close_raise_draft(post_id, 1u);
    memcpy(stale.post_id, post_id, 16);
    posting_alerts_close_fold(EDITORIAL_POST_STALE, &stale, sizeof stale, 3000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_DRAFT_WAIT), 0);
    posting_alerts_close_raise_draft(post_id, 1u);
    memcpy(rejected.post_id, post_id, 16);
    posting_alerts_close_fold(EDITORIAL_POST_REJECTED, &rejected, sizeof rejected, 4000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_DRAFT_WAIT), 0);
    posting_alerts_close_raise_draft(post_id, 1u);
    posting_alerts_close_post_withdrawn(post_id);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_DRAFT_WAIT), 0);
}

static void t_pub_wait_closes_on_live_failed_due(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    editorial_pub_due due = {.channel = 2u, .mode = 1u, .revision = 1u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 2u);
    posting_alerts_close_id(post_id, 0x10u, 2u);
    posting_alerts_close_raise_pub(pub_id, post_id, 2u);
    posting_alerts_close_pub_live(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_WAIT), 0);
    posting_alerts_close_raise_pub(pub_id, post_id, 2u);
    posting_alerts_close_pub_failed(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_WAIT), 0);
    posting_alerts_close_raise_pub(pub_id, post_id, 2u);
    memcpy(due.pub_id, pub_id, 16);
    memcpy(due.post_id, post_id, 16);
    posting_alerts_close_fold(EDITORIAL_PUB_DUE, &due, sizeof due, 5000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_WAIT), 0);
}

static void t_a_withdrawal_closes_every_wait_but_the_unclear_one(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    editorial_pub_waits_person wait = {.channel = 2u};
    posting_alerts_close_id(pub_id, 0x30u, 2u);
    posting_alerts_close_id(post_id, 0x10u, 2u);
    memcpy(wait.pub_id, pub_id, 16);
    for (uint8_t reason = 1u; reason <= EDITORIAL_WAIT_DESK_CONTENT; reason++) {
        posting_alerts_init(&close_state);
        posting_alerts_close_link_pub(pub_id, post_id, 2u);
        wait.reason = reason;
        posting_alerts_close_fold(EDITORIAL_PUB_WAITS_PERSON, &wait, sizeof wait, 4000000000);
        CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_WAIT), 1);
        posting_alerts_close_post_withdrawn(post_id);
        CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_WAIT), reason == EDITORIAL_WAIT_UNKNOWN ? 1u : 0u);
    }
}

static void posting_alerts_close_raise_unknown(const uint8_t pub_id[16], uint8_t channel) {
    channels_alert alert = {.channel = channel, .reason = 4u};
    memcpy(alert.pub_id, pub_id, 16);
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 3000000000);
}

static void t_unknown_gave_up_closes_on_failed_waits_and_outlives_a_withdrawal(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    editorial_pub_waits_person wait = {.channel = 2u, .reason = 2u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 3u);
    posting_alerts_close_id(post_id, 0x10u, 3u);
    memcpy(wait.pub_id, pub_id, 16);
    posting_alerts_close_link_pub(pub_id, post_id, 2u);
    posting_alerts_close_raise_unknown(pub_id, 2u);
    posting_alerts_close_pub_live(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
    posting_alerts_close_pub_failed(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_UNKNOWN_GAVE_UP), 0);
    posting_alerts_close_raise_unknown(pub_id, 2u);
    posting_alerts_close_fold(EDITORIAL_PUB_WAITS_PERSON, &wait, sizeof wait, 4000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_UNKNOWN_GAVE_UP), 0);
    posting_alerts_close_raise_unknown(pub_id, 2u);
    posting_alerts_close_post_withdrawn(post_id);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
}

static void t_unknown_gave_up_closes_when_a_person_removed_the_message(ctest_t *test) {
    editorial_pub_follow_closed closed = {.channel = 2u, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    uint8_t other_id[16];
    posting_alerts_init(&close_state);
    posting_alerts_close_id(closed.pub_id, 0x30u, 3u);
    posting_alerts_close_id(closed.post_id, 0x10u, 3u);
    posting_alerts_close_id(other_id, 0x30u, 4u);
    posting_alerts_close_raise_unknown(closed.pub_id, 2u);
    posting_alerts_close_raise_unknown(other_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_UNKNOWN_GAVE_UP), 2);
    posting_alerts_close_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed, 4000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
}

static void t_channel_halted_and_refresh_failed_close(ctest_t *test) {
    uint8_t subject[16];
    channels_ended ended = {.channel = 4u, .operation = 5u, .result = 9u};
    posting_alerts_init(&close_state);
    posting_alerts_close_channel_subject(4u, subject);
    posting_alerts_close_raise_channel(4u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 1);
    posting_alerts_close_switch_on(4u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 0);
    posting_alerts_close_raise_channel(4u);
    posting_alerts_close_fold(CHANNELS_ENDED, &ended, sizeof ended, 3000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 0);
    ended.result = 6u;
    posting_alerts_close_fold(CHANNELS_ENDED, &ended, sizeof ended, 4000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_REFRESH_FAILED), 1);
    ended.result = 9u;
    posting_alerts_close_fold(CHANNELS_ENDED, &ended, sizeof ended, 5000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_REFRESH_FAILED), 0);
    ended.result = 6u;
    posting_alerts_close_fold(CHANNELS_ENDED, &ended, sizeof ended, 6000000000);
    posting_alerts_close_switch_on(4u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_REFRESH_FAILED), 0);
}

static void t_channel_halted_stays_open_until_the_switch(ctest_t *test) {
    channels_alert alert = {.channel = 4u, .stopped = 1u};
    editorial_channel_set known = {.channel = 4u, .enabled = 1u};
    for (uint8_t reason = 1u; reason <= 3u; reason++) {
        posting_alerts_init(&close_state);
        alert.reason = reason;
        posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 1000000000);
        CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 1);
        posting_alerts_close_fold(EDITORIAL_CHANNEL_SET, &known, sizeof known, 2000000000);
        CHECK_EQ_U64(test, close_state.unapplied, 0);
        CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 1);
        posting_alerts_close_switch_on(4u);
        CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 0);
        posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 3000000000);
        CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 1);
    }
}

static void close_check_stop(ctest_t *test, uint8_t reason, uint16_t status, const char *line) {
    static char words[512];
    posting_view_buf buf = {.data = words, .cap = sizeof words - 1u};
    channels_alert alert = {.channel = 4u, .stopped = 1u, .reason = reason, .http_status = status};
    posting_alerts_init(&close_state);
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 1000000000);
    posting_alerts_put_reason(&buf, &close_state.records[0]);
    posting_alerts_put_action(&buf, &close_state, &close_state.records[0]);
    words[buf.used] = '\0';
    CHECK_EQ_STR(test, words, line);
}

static void t_stopped_channel_advice_names_the_step(ctest_t *test) {
    close_check_stop(test, 1u, 401u, "the key is wrong or has expired action=switch_set channel=4 do=put the right key in"
                                     " place, then switch the channel on again; if it stops on this post again, withdraw it,"
                                     " or change it");
    close_check_stop(test, 1u, 403u, "no right to post there action=switch_set channel=4 do=give the bot or the account the"
                                     " right to post (on Telegram: make the bot an administrator of the channel), then switch"
                                     " the channel on again; if it stops on this post again, withdraw it, or change it");
    close_check_stop(test, 2u, 0u, "not configured action=switch_set channel=4 do=put the key in place, then switch the"
                                   " channel on again");
    close_check_stop(test, 3u, 503u, "repeated failure action=switch_set channel=4 do=look at the last failure, then switch"
                                     " the channel on again");
    CHECK(test, posting_alerts_advice(POSTING_ALERT_DRAFT_WAIT) == NULL);
}

static void close_check_renew(ctest_t *test, uint8_t outcome, uint16_t status, const char *line) {
    static char words[512];
    posting_view_buf buf = {.data = words, .cap = sizeof words - 1u};
    channels_ended ended = {.channel = 4u, .operation = 5u, .result = 6u, .outcall_outcome = outcome, .http_status = status};
    channels_alert alert = {.channel = 4u, .stopped = 1u, .reason = 1u, .http_status = status};
    posting_alerts_init(&close_state);
    posting_alerts_close_fold(CHANNELS_ENDED, &ended, sizeof ended, 1000000000);
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 1000000000);
    CHECK_EQ_U64(test, posting_alerts_active(&close_state), 1);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_REFRESH_FAILED), 1);
    posting_alerts_put_reason(&buf, &close_state.records[0]);
    posting_alerts_put_action(&buf, &close_state, &close_state.records[0]);
    words[buf.used] = '\0';
    CHECK(test, strstr(words, line) != NULL);
}

static void t_refused_renewal_is_one_alert_that_names_the_key(ctest_t *test) {
    close_check_renew(test, 8u, 0u, " do=put the client id, the client secret and the refresh token in place, then switch"
                                    " the channel on again");
    close_check_renew(test, 6u, 401u, "the client id or the client secret was refused");
    close_check_renew(test, 6u, 400u, "the refresh token was refused: it has run out or was taken back");
    close_check_renew(test, 4u, 200u, "the platform gave no access token");
}

static void t_a_stop_on_a_post_is_told_beside_a_refused_renewal(ctest_t *test) {
    channels_ended ended = {.channel = 4u, .operation = 5u, .result = 6u, .http_status = 400u};
    channels_alert alert = {.channel = 4u, .stopped = 1u, .reason = 1u};
    posting_alerts_init(&close_state);
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 1000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 1);
    posting_alerts_init(&close_state);
    posting_alerts_close_fold(CHANNELS_ENDED, &ended, sizeof ended, 1000000000);
    alert.channel = 5u;
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 2000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 1);
    alert.channel = 4u;
    posting_alerts_close_id(alert.pub_id, 0x30u, 9u);
    posting_alerts_close_fold(CHANNELS_ALERT, &alert, sizeof alert, 3000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_CHANNEL_HALTED), 2);
}

static void t_post_gone_and_rejected_after_close(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    channels_alert gone = {.channel = 2u, .reason = 5u};
    channels_alert rejected = {.channel = 2u, .reason = 6u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 4u);
    posting_alerts_close_id(post_id, 0x10u, 4u);
    memcpy(gone.pub_id, pub_id, 16);
    memcpy(rejected.pub_id, pub_id, 16);
    posting_alerts_close_link_pub(pub_id, post_id, 2u);
    posting_alerts_close_fold(CHANNELS_ALERT, &gone, sizeof gone, 1000000000);
    posting_alerts_close_pub_live(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_POST_GONE), 0);
    posting_alerts_close_fold(CHANNELS_ALERT, &gone, sizeof gone, 2000000000);
    posting_alerts_close_pub_failed(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_POST_GONE), 0);
    posting_alerts_close_fold(CHANNELS_ALERT, &rejected, sizeof rejected, 3000000000);
    posting_alerts_close_pub_live(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_REJECTED_AFTER), 0);
    posting_alerts_close_fold(CHANNELS_ALERT, &rejected, sizeof rejected, 4000000000);
    posting_alerts_close_post_withdrawn(post_id);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_REJECTED_AFTER), 0);
}

static void t_manual_pack_closes_on_link_closed_and_publication(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    assist_manual_opened opened = {.channel = 6u, .revision = 1u};
    assist_manual_alerted alerted = {.channel = 6u, .revision = 1u};
    assist_manual_link_recorded link = {.recorded_utc = 10, .person = 1u, .url_bytes = 1u, .channel = 6u};
    assist_manual_closed closed = {.closed_utc = 10, .person = 1u, .channel = 6u, .reason = 1u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 5u);
    posting_alerts_close_id(post_id, 0x10u, 5u);
    memcpy(opened.pub_id, pub_id, 16);
    memcpy(opened.post_id, post_id, 16);
    memcpy(alerted.pub_id, pub_id, 16);
    memcpy(link.pub_id, pub_id, 16);
    memcpy(closed.pub_id, pub_id, 16);
    posting_alerts_close_fold(ASSIST_MANUAL_OPENED, &opened, sizeof opened, 1000000000);
    posting_alerts_close_fold(ASSIST_MANUAL_ALERTED, &alerted, sizeof alerted, 2000000000);
    posting_alerts_close_fold(ASSIST_MANUAL_LINK_RECORDED, &link, sizeof link, 3000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_MANUAL_PACK), 0);
    posting_alerts_close_fold(ASSIST_MANUAL_ALERTED, &alerted, sizeof alerted, 4000000000);
    posting_alerts_close_fold(ASSIST_MANUAL_CLOSED, &closed, sizeof closed, 5000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_MANUAL_PACK), 0);
    posting_alerts_close_fold(ASSIST_MANUAL_ALERTED, &alerted, sizeof alerted, 6000000000);
    posting_alerts_close_post_withdrawn(post_id);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_MANUAL_PACK), 0);
}

static void posting_alerts_close_raise_job(const uint8_t job_id[16], const uint8_t pub_id[16],
                                           const uint8_t post_id[16]) {
    assist_job_opened job = {.channel = 7u, .revision = 1u, .playbook_name_bytes = 1u};
    memcpy(job.job_id, job_id, 16);
    memcpy(job.pub_id, pub_id, 16);
    memcpy(job.post_id, post_id, 16);
    job.playbook_name[0] = 'p';
    posting_alerts_close_fold(ASSIST_JOB_OPENED, &job, sizeof job, 1000000000);
}

static void t_desk_job_and_stopped_close(ctest_t *test) {
    uint8_t pub_id[16], post_id[16], job_id[16];
    assist_job_reported report = {.channel = 7u, .result = 1u};
    assist_lease_expired expired = {.channel = 7u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 6u);
    posting_alerts_close_id(post_id, 0x10u, 6u);
    posting_alerts_close_id(job_id, 0x40u, 6u);
    posting_alerts_close_raise_job(job_id, pub_id, post_id);
    memcpy(report.job_id, job_id, 16);
    memcpy(report.pub_id, pub_id, 16);
    posting_alerts_close_fold(ASSIST_JOB_REPORTED, &report, sizeof report, 2000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_DESK_JOB), 0);
    posting_alerts_close_raise_job(job_id, pub_id, post_id);
    memcpy(expired.job_id, job_id, 16);
    memcpy(expired.pub_id, pub_id, 16);
    posting_alerts_close_fold(ASSIST_LEASE_EXPIRED, &expired, sizeof expired, 3000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_DESK_JOB), 0);
}

static void t_desk_stopped_closes_only_on_clear(ctest_t *test) {
    uint8_t pub_id[16], post_id[16], job_id[16];
    assist_job_reported stopped = {.channel = 7u, .result = 4u, .stop_reason = 4u};
    const posting_alert_record *record;
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 6u);
    posting_alerts_close_id(post_id, 0x10u, 6u);
    posting_alerts_close_id(job_id, 0x40u, 6u);
    posting_alerts_close_raise_job(job_id, pub_id, post_id);
    memcpy(stopped.job_id, job_id, 16);
    memcpy(stopped.pub_id, pub_id, 16);
    posting_alerts_close_fold(ASSIST_JOB_REPORTED, &stopped, sizeof stopped, 4000000000);
    CHECK(test, posting_alerts_close_desk(7u, 4u, 1u) != NULL);
    posting_alerts_close_pub_live(pub_id, 7u);
    CHECK(test, posting_alerts_close_desk(7u, 4u, 1u) != NULL);
    posting_alerts_close_clear(7u, 4u, 9u, 5000000000);
    record = posting_alerts_close_desk(7u, 4u, 0u);
    CHECK(test, record != NULL);
    if (record != NULL) CHECK_EQ_U64(test, record->person, 9u);
}

static void t_pub_attention_closes_on_failed_withdrawn_not_on_live(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    editorial_pub_attention attention = {.channel = 2u, .reason = 1u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 7u);
    posting_alerts_close_id(post_id, 0x10u, 7u);
    memcpy(attention.pub_id, pub_id, 16);
    memcpy(attention.post_id, post_id, 16);
    posting_alerts_close_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, 1000000000);
    posting_alerts_close_pub_live(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_ATTENTION), 1);
    posting_alerts_close_pub_failed(pub_id, 2u);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_ATTENTION), 0);
    posting_alerts_close_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, 3000000000);
    posting_alerts_close_post_withdrawn(post_id);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_PUB_ATTENTION), 0);
}


static void t_post_gone_stays_open_on_confirmed_and_closes_on_withdraw(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    channels_alert gone = {.channel = 2u, .reason = 5u};
    channels_confirmed confirmed = {.channel = 2u};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(pub_id, 0x30u, 8u);
    posting_alerts_close_id(post_id, 0x10u, 8u);
    memcpy(gone.pub_id, pub_id, 16);
    memcpy(confirmed.pub_id, pub_id, 16);
    posting_alerts_close_link_pub(pub_id, post_id, 2u);
    posting_alerts_close_fold(CHANNELS_ALERT, &gone, sizeof gone, 1000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_POST_GONE), 1);
    posting_alerts_close_fold(CHANNELS_CONFIRMED, &confirmed, sizeof confirmed, 2000000000);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_POST_GONE), 1);
    posting_alerts_close_post_withdrawn(post_id);
    CHECK_EQ_U64(test, posting_alerts_close_count(POSTING_ALERT_POST_GONE), 0);
}

static uint32_t close_after_the_message_was_found(uint16_t kind, uint8_t reason, bool failed) {
    editorial_pub_follow_alert alert = {.revision = 1u, .channel = 2u, .reason = reason};
    editorial_pub_attention attention = {.channel = 2u, .reason = reason};
    posting_alerts_init(&close_state);
    posting_alerts_close_id(alert.pub_id, 0x30u, 2u);
    posting_alerts_close_id(alert.post_id, 0x10u, 2u);
    memcpy(attention.pub_id, alert.pub_id, 16);
    memcpy(attention.post_id, alert.post_id, 16);
    if (kind == EDITORIAL_PUB_FOLLOW_ALERT) posting_alerts_close_fold(kind, &alert, sizeof alert, 1000000000);
    else posting_alerts_close_fold(kind, &attention, sizeof attention, 1000000000);
    if (failed) posting_alerts_close_pub_failed(alert.pub_id, 2u);
    else posting_alerts_close_pub_live(alert.pub_id, 2u);
    return posting_alerts_close_count(POSTING_ALERT_PUB_ATTENTION);
}

static void t_a_look_that_finds_the_message_closes_no_other_question(ctest_t *test) {
    for (uint8_t reason = EDITORIAL_FOLLOW_ALERT_CHANGED; reason <= EDITORIAL_FOLLOW_ALERT_MAX; reason++) {
        CHECK_EQ_U64(test, close_after_the_message_was_found(EDITORIAL_PUB_FOLLOW_ALERT, reason, false), 1u);
        CHECK_EQ_U64(test, close_after_the_message_was_found(EDITORIAL_PUB_FOLLOW_ALERT, reason, true), 0u);
    }
    for (uint8_t reason = EDITORIAL_ATTENTION_EVENT_CHANGED; reason <= EDITORIAL_ATTENTION_ADDRESS_CHANGED; reason++) {
        CHECK_EQ_U64(test, close_after_the_message_was_found(EDITORIAL_PUB_ATTENTION_NEEDED, reason, false), 1u);
        CHECK_EQ_U64(test, close_after_the_message_was_found(EDITORIAL_PUB_ATTENTION_NEEDED, reason, true), 0u);
    }
}

CTEST_SUITE("posting_alerts_close",
            {"a_look_that_finds_the_message_closes_no_other_question", t_a_look_that_finds_the_message_closes_no_other_question},
            {"draft_wait_closes_on_approved_stale_rejected_withdrawn",
             t_draft_wait_closes_on_approved_stale_rejected_withdrawn},
            {"pub_wait_closes_on_live_failed_due", t_pub_wait_closes_on_live_failed_due},
            {"a_withdrawal_closes_every_wait_but_the_unclear_one", t_a_withdrawal_closes_every_wait_but_the_unclear_one},
            {"unknown_gave_up_closes_when_a_person_removed_the_message",
             t_unknown_gave_up_closes_when_a_person_removed_the_message},
            {"unknown_gave_up_closes_on_failed_waits_and_outlives_a_withdrawal",
             t_unknown_gave_up_closes_on_failed_waits_and_outlives_a_withdrawal},
            {"refused_renewal_is_one_alert_that_names_the_key", t_refused_renewal_is_one_alert_that_names_the_key},
            {"a_stop_on_a_post_is_told_beside_a_refused_renewal", t_a_stop_on_a_post_is_told_beside_a_refused_renewal},
            {"channel_halted_and_refresh_failed_close", t_channel_halted_and_refresh_failed_close},
            {"channel_halted_stays_open_until_the_switch", t_channel_halted_stays_open_until_the_switch},
            {"stopped_channel_advice_names_the_step", t_stopped_channel_advice_names_the_step},
            {"post_gone_and_rejected_after_close", t_post_gone_and_rejected_after_close},
            {"manual_pack_closes_on_link_closed_and_publication",
             t_manual_pack_closes_on_link_closed_and_publication},
            {"desk_job_and_stopped_close", t_desk_job_and_stopped_close},
            {"desk_stopped_closes_only_on_clear", t_desk_stopped_closes_only_on_clear},
            {"pub_attention_closes_on_failed_withdrawn_not_on_live", t_pub_attention_closes_on_failed_withdrawn_not_on_live},
            {"post_gone_stays_open_on_confirmed_and_closes_on_withdraw",
             t_post_gone_stays_open_on_confirmed_and_closes_on_withdraw})
