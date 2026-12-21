#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

static posting_alerts_state replay_first;
static posting_alerts_state replay_second;
static editorial_post_drafted replay_draft;
static editorial_pub_due replay_due;
static editorial_pub_waits_person replay_wait;
static editorial_pub_live replay_live;
static editorial_pub_attention replay_attention;
static assist_manual_opened replay_opened;
static assist_manual_alerted replay_alerted;
static assist_manual_link_recorded replay_link;
static assist_job_opened replay_job;
static assist_job_reported replay_report;
static channels_alert replay_alert;
static channels_ended replay_ended;
static editorial_desk_cleared replay_cleared;

static void replay_id(uint8_t out[16], uint8_t tag, uint32_t num) {
    memset(out, 0, 16);
    out[0] = tag;
    out[15] = (uint8_t)(num & 0xFFu);
}

typedef struct replay_event {
    uint16_t kind;
    uint32_t len;
    int64_t time_us;
} replay_event;

static void replay_fold(posting_alerts_state *state, const replay_event *spec, const void *payload) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = spec->kind;
    head.len = spec->len;
    head.time_us = spec->time_us;
    (void)posting_alerts_fold(state, &head, payload);
}

static void replay_editorial(posting_alerts_state *state, const uint8_t post_id[16], const uint8_t pub_id[16]) {
    memset(&replay_draft, 0, sizeof replay_draft);
    memcpy(replay_draft.post_id, post_id, 16);
    replay_draft.channel = 1u;
    replay_draft.revision = 1u;
    replay_fold(state, &(const replay_event){EDITORIAL_POST_DRAFTED, 224u, 1000000000}, &replay_draft);
    replay_fold(state, &(const replay_event){EDITORIAL_POST_DRAFTED, 224u, 2000000000}, &replay_draft);
    memset(&replay_due, 0, sizeof replay_due);
    memcpy(replay_due.pub_id, pub_id, 16);
    memcpy(replay_due.post_id, post_id, 16);
    replay_due.channel = 2u;
    replay_due.mode = 1u;
    replay_due.revision = 1u;
    replay_fold(state, &(const replay_event){EDITORIAL_PUB_DUE, 48u, 3000000000}, &replay_due);
    memset(&replay_wait, 0, sizeof replay_wait);
    memcpy(replay_wait.pub_id, pub_id, 16);
    replay_wait.channel = 2u;
    replay_wait.reason = 2u;
    replay_fold(state, &(const replay_event){EDITORIAL_PUB_WAITS_PERSON, 32u, 4000000000}, &replay_wait);
}

static void replay_channels(posting_alerts_state *state) {
    memset(&replay_alert, 0, sizeof replay_alert);
    replay_alert.channel = 2u;
    replay_alert.reason = 1u;
    replay_alert.stopped = 1u;
    replay_fold(state, &(const replay_event){CHANNELS_ALERT, 32u, 5000000000}, &replay_alert);
    memset(&replay_ended, 0, sizeof replay_ended);
    replay_ended.channel = 2u;
    replay_ended.operation = 5u;
    replay_ended.result = 6u;
    replay_fold(state, &(const replay_event){CHANNELS_ENDED, 40u, 6000000000}, &replay_ended);
}

static void replay_assist(posting_alerts_state *state, const uint8_t pub_id[16], const uint8_t post_id[16],
                          const uint8_t job_id[16]) {
    memset(&replay_opened, 0, sizeof replay_opened);
    memcpy(replay_opened.pub_id, pub_id, 16);
    memcpy(replay_opened.post_id, post_id, 16);
    replay_opened.channel = 6u;
    replay_opened.revision = 1u;
    replay_fold(state, &(const replay_event){ASSIST_MANUAL_OPENED, 80u, 7000000000}, &replay_opened);
    memset(&replay_alerted, 0, sizeof replay_alerted);
    memcpy(replay_alerted.pub_id, pub_id, 16);
    replay_alerted.channel = 6u;
    replay_alerted.revision = 1u;
    replay_fold(state, &(const replay_event){ASSIST_MANUAL_ALERTED, 32u, 8000000000}, &replay_alerted);
    memset(&replay_job, 0, sizeof replay_job);
    memcpy(replay_job.job_id, job_id, 16);
    memcpy(replay_job.pub_id, pub_id, 16);
    memcpy(replay_job.post_id, post_id, 16);
    replay_job.channel = 7u;
    replay_job.revision = 1u;
    replay_job.playbook_name_bytes = 1u;
    replay_job.playbook_name[0] = 'p';
    replay_fold(state, &(const replay_event){ASSIST_JOB_OPENED, 160u, 9000000000}, &replay_job);
    memset(&replay_report, 0, sizeof replay_report);
    memcpy(replay_report.job_id, job_id, 16);
    memcpy(replay_report.pub_id, pub_id, 16);
    replay_report.channel = 7u;
    replay_report.result = 4u;
    replay_report.stop_reason = 4u;
    replay_fold(state, &(const replay_event){ASSIST_JOB_REPORTED, 56u, 10000000000}, &replay_report);
}

static void replay_tail(posting_alerts_state *state, const uint8_t post_id[16], const uint8_t pub_id[16]) {
    memset(&replay_live, 0, sizeof replay_live);
    memcpy(replay_live.pub_id, pub_id, 16);
    replay_live.channel = 2u;
    replay_live.actor = 1u;
    replay_live.confirmed = 1u;
    replay_fold(state, &(const replay_event){EDITORIAL_PUB_LIVE, 40u, 11000000000}, &replay_live);
    memset(&replay_link, 0, sizeof replay_link);
    memcpy(replay_link.pub_id, pub_id, 16);
    replay_link.channel = 6u;
    replay_fold(state, &(const replay_event){ASSIST_MANUAL_LINK_RECORDED, 32u, 12000000000}, &replay_link);
    memset(&replay_attention, 0, sizeof replay_attention);
    memcpy(replay_attention.pub_id, pub_id, 16);
    memcpy(replay_attention.post_id, post_id, 16);
    replay_attention.channel = 2u;
    replay_attention.reason = 1u;
    replay_fold(state, &(const replay_event){EDITORIAL_PUB_ATTENTION_NEEDED, 40u, 13000000000}, &replay_attention);
    memset(&replay_cleared, 0, sizeof replay_cleared);
    replay_cleared.person = 5u;
    replay_cleared.site_id = 7u;
    replay_cleared.reason = 4u;
    replay_fold(state, &(const replay_event){EDITORIAL_DESK_CLEARED, 8u, 14000000000}, &replay_cleared);
}

static void replay_sequence(posting_alerts_state *state) {
    uint8_t post_id[16], pub_id[16], job_id[16];
    posting_alerts_init(state);
    replay_id(post_id, 0x10u, 1u);
    replay_id(pub_id, 0x30u, 1u);
    replay_id(job_id, 0x40u, 1u);
    replay_editorial(state, post_id, pub_id);
    replay_channels(state);
    replay_assist(state, pub_id, post_id, job_id);
    replay_tail(state, post_id, pub_id);
}

static void t_replay_gives_the_same_table(ctest_t *test) {
    replay_sequence(&replay_first);
    replay_sequence(&replay_second);
    CHECK_EQ_MEM(test, &replay_first, sizeof replay_first, &replay_second, sizeof replay_second);
    CHECK_EQ_U64(test, posting_alerts_active(&replay_first), 4);
    CHECK_EQ_U64(test, posting_alerts_dropped(&replay_first), 0);
}

static void t_old_log_folds_without_error_and_yields_its_alerts(ctest_t *test) {
    uint8_t post_id[16], pub_id[16];
    replay_id(post_id, 0x10u, 2u);
    replay_id(pub_id, 0x30u, 2u);
    posting_alerts_init(&replay_first);
    memset(&replay_draft, 0, sizeof replay_draft);
    memcpy(replay_draft.post_id, post_id, 16);
    replay_draft.channel = 1u;
    replay_draft.revision = 1u;
    replay_fold(&replay_first, &(const replay_event){EDITORIAL_POST_DRAFTED, 224u, 1000000000}, &replay_draft);
    memset(&replay_due, 0, sizeof replay_due);
    memcpy(replay_due.pub_id, pub_id, 16);
    memcpy(replay_due.post_id, post_id, 16);
    replay_due.channel = 2u;
    replay_due.mode = 1u;
    replay_due.revision = 1u;
    replay_fold(&replay_first, &(const replay_event){EDITORIAL_PUB_DUE, 48u, 2000000000}, &replay_due);
    memset(&replay_wait, 0, sizeof replay_wait);
    memcpy(replay_wait.pub_id, pub_id, 16);
    replay_wait.channel = 2u;
    replay_wait.reason = 2u;
    replay_fold(&replay_first, &(const replay_event){EDITORIAL_PUB_WAITS_PERSON, 32u, 3000000000}, &replay_wait);
    memset(&replay_alert, 0, sizeof replay_alert);
    memcpy(replay_alert.pub_id, pub_id, 16);
    replay_alert.channel = 2u;
    replay_alert.reason = 4u;
    replay_fold(&replay_first, &(const replay_event){CHANNELS_ALERT, 32u, 4000000000}, &replay_alert);
    CHECK_EQ_U64(test, posting_alerts_unapplied(&replay_first), 0);
    CHECK_EQ_U64(test, posting_alerts_active(&replay_first), 3);
}

CTEST_SUITE("posting_alerts_replay",
            {"replay_gives_the_same_table", t_replay_gives_the_same_table},
            {"old_log_folds_without_error_and_yields_its_alerts",
             t_old_log_folds_without_error_and_yields_its_alerts})
