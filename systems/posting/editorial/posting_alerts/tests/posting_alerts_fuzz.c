#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_alerts_state fuzz_state;
static uint8_t fuzz_post_id[16], fuzz_pub_id[16], fuzz_job_id[16];
static editorial_post_drafted fuzz_draft;
static editorial_pub_due fuzz_due;
static editorial_pub_waits_person fuzz_wait;
static editorial_pub_attention fuzz_attention;
static editorial_pub_live fuzz_live;
static editorial_pub_failed fuzz_failed;
static editorial_pub_unknown fuzz_unknown;
static channels_alert fuzz_alert;
static channels_ended fuzz_ended;
static channels_confirmed fuzz_confirmed;
static channels_switch_set fuzz_toggle;
static assist_manual_opened fuzz_opened;
static assist_manual_alerted fuzz_alerted;
static assist_manual_link_recorded fuzz_link;
static assist_manual_closed fuzz_closed;
static assist_job_opened fuzz_job;
static assist_job_reported fuzz_report;
static assist_lease_expired fuzz_expired;
static assist_desk_site_set fuzz_site;
static channels_story_refused fuzz_story;
static editorial_desk_cleared fuzz_cleared;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_id(uint8_t out[16], uint8_t tag, const uint8_t *source, size_t room) {
    memset(out, 0, 16);
    out[0] = tag;
    for (size_t index = 0; index < 8u && index < room; index++) out[15u - index] = source[index];
}

static bool fuzz_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.time_us = time_us;
    return posting_alerts_fold(&fuzz_state, &head, payload);
}

static void fuzz_prepare_post(const uint8_t *source) {
    memset(&fuzz_draft, 0, sizeof fuzz_draft);
    memcpy(fuzz_draft.post_id, fuzz_post_id, 16);
    fuzz_draft.channel = (uint8_t)(1u + source[0] % 16u);
    fuzz_draft.revision = 1u;
    memset(&fuzz_attention, 0, sizeof fuzz_attention);
    memcpy(fuzz_attention.pub_id, fuzz_pub_id, 16);
    memcpy(fuzz_attention.post_id, fuzz_post_id, 16);
    fuzz_attention.channel = fuzz_draft.channel;
    fuzz_attention.reason = (uint8_t)(1u + source[2] % 4u);
}

static void fuzz_prepare_pub(const uint8_t *source) {
    memset(&fuzz_due, 0, sizeof fuzz_due);
    memcpy(fuzz_due.pub_id, fuzz_pub_id, 16);
    memcpy(fuzz_due.post_id, fuzz_post_id, 16);
    fuzz_due.channel = fuzz_draft.channel;
    fuzz_due.mode = 1u;
    fuzz_due.revision = 1u;
    memset(&fuzz_wait, 0, sizeof fuzz_wait);
    memcpy(fuzz_wait.pub_id, fuzz_pub_id, 16);
    fuzz_wait.channel = fuzz_draft.channel;
    fuzz_wait.reason = (uint8_t)(1u + source[1] % 5u);
    memset(&fuzz_live, 0, sizeof fuzz_live);
    memcpy(fuzz_live.pub_id, fuzz_pub_id, 16); fuzz_live.channel = fuzz_draft.channel;
    memset(&fuzz_failed, 0, sizeof fuzz_failed);
    memcpy(fuzz_failed.pub_id, fuzz_pub_id, 16); fuzz_failed.channel = fuzz_draft.channel;
    memset(&fuzz_unknown, 0, sizeof fuzz_unknown);
    memcpy(fuzz_unknown.pub_id, fuzz_pub_id, 16); fuzz_unknown.channel = fuzz_draft.channel;
}

static void fuzz_prepare_manual(void) {
    memset(&fuzz_opened, 0, sizeof fuzz_opened);
    memcpy(fuzz_opened.pub_id, fuzz_pub_id, 16); memcpy(fuzz_opened.post_id, fuzz_post_id, 16);
    fuzz_opened.channel = 6u; fuzz_opened.revision = 1u;
    memset(&fuzz_alerted, 0, sizeof fuzz_alerted);
    memcpy(fuzz_alerted.pub_id, fuzz_pub_id, 16); fuzz_alerted.channel = 6u; fuzz_alerted.revision = 1u;
    memset(&fuzz_link, 0, sizeof fuzz_link);
    memcpy(fuzz_link.pub_id, fuzz_pub_id, 16); fuzz_link.channel = 6u;
    memset(&fuzz_closed, 0, sizeof fuzz_closed);
    memcpy(fuzz_closed.pub_id, fuzz_pub_id, 16); fuzz_closed.channel = 6u; fuzz_closed.reason = 1u;
}

static void fuzz_prepare_desk(const uint8_t *source) {
    uint16_t site_id = (uint16_t)(1u + source[1] % 255u);
    uint8_t reason = (uint8_t)(1u + source[4] % 11u);
    memset(&fuzz_job, 0, sizeof fuzz_job);
    memcpy(fuzz_job.job_id, fuzz_job_id, 16); memcpy(fuzz_job.pub_id, fuzz_pub_id, 16);
    memcpy(fuzz_job.post_id, fuzz_post_id, 16); fuzz_job.channel = 7u; fuzz_job.revision = 1u;
    fuzz_job.playbook_name_bytes = 1u; fuzz_job.playbook_name[0] = 'p';
    memset(&fuzz_report, 0, sizeof fuzz_report);
    memcpy(fuzz_report.job_id, fuzz_job_id, 16); memcpy(fuzz_report.pub_id, fuzz_pub_id, 16);
    fuzz_report.channel = 7u; fuzz_report.result = (uint8_t)(1u + source[3] % 4u);
    fuzz_report.stop_reason = reason;
    memset(&fuzz_expired, 0, sizeof fuzz_expired);
    memcpy(fuzz_expired.job_id, fuzz_job_id, 16); memcpy(fuzz_expired.pub_id, fuzz_pub_id, 16);
    fuzz_expired.channel = 7u;
    memset(&fuzz_site, 0, sizeof fuzz_site);
    fuzz_site.channel = 7u; fuzz_site.site_id = site_id; fuzz_site.flags = (uint8_t)(source[5] % 4u);
    memset(&fuzz_cleared, 0, sizeof fuzz_cleared);
    fuzz_cleared.person = (uint32_t)(1u + source[6] % 8u); fuzz_cleared.site_id = site_id;
    fuzz_cleared.reason = reason;
}

static void fuzz_prepare_channels(const uint8_t *source) {
    memset(&fuzz_alert, 0, sizeof fuzz_alert);
    memcpy(fuzz_alert.pub_id, fuzz_pub_id, 16);
    fuzz_alert.channel = fuzz_draft.channel;
    fuzz_alert.reason = (uint8_t)(1u + source[5] % 6u);
    fuzz_alert.stopped = 1u;
    memset(&fuzz_ended, 0, sizeof fuzz_ended);
    fuzz_ended.channel = fuzz_draft.channel;
    fuzz_ended.operation = 5u;
    fuzz_ended.result = (uint8_t)(source[6] % 2u == 0 ? 9u : 6u);
    memset(&fuzz_confirmed, 0, sizeof fuzz_confirmed);
    fuzz_confirmed.channel = fuzz_draft.channel;
    memcpy(fuzz_confirmed.pub_id, fuzz_pub_id, 16);
    memset(&fuzz_toggle, 0, sizeof fuzz_toggle);
    fuzz_toggle.channel = fuzz_draft.channel;
    fuzz_toggle.person = 1u;
    fuzz_toggle.enabled = 1u;
    memset(&fuzz_story, 0, sizeof fuzz_story);
    memcpy(fuzz_story.pub_id, fuzz_pub_id, 16);
    fuzz_story.channel = fuzz_draft.channel;
    fuzz_story.reason = (uint8_t)(1u + source[7] % 2u);
}

static void fuzz_editorial_posts(uint8_t selector, int64_t time_us) {
    if (selector == 0u) { (void)fuzz_fold(EDITORIAL_POST_DRAFTED, &fuzz_draft, 224u, time_us); return; }
    if (selector == 1u) { (void)fuzz_fold(EDITORIAL_POST_STALE, &fuzz_draft, 32u, time_us); return; }
    if (selector == 2u) { (void)fuzz_fold(EDITORIAL_POST_APPROVED, &fuzz_draft, 56u, time_us); return; }
    if (selector == 3u) { (void)fuzz_fold(EDITORIAL_POST_REJECTED, &fuzz_draft, 32u, time_us); return; }
    (void)fuzz_fold(EDITORIAL_POST_WITHDRAWN, &fuzz_draft, 32u, time_us);
}

static void fuzz_editorial_pubs(uint8_t selector, int64_t time_us) {
    if (selector == 5u) { (void)fuzz_fold(EDITORIAL_PUB_DUE, &fuzz_due, sizeof fuzz_due, time_us); return; }
    if (selector == 6u) { (void)fuzz_fold(EDITORIAL_PUB_LIVE, &fuzz_live, 40u, time_us); return; }
    if (selector == 7u) { (void)fuzz_fold(EDITORIAL_PUB_FAILED, &fuzz_failed, 32u, time_us); return; }
    if (selector == 8u) { (void)fuzz_fold(EDITORIAL_PUB_UNKNOWN, &fuzz_unknown, 40u, time_us); return; }
    if (selector == 9u) { (void)fuzz_fold(EDITORIAL_PUB_WAITS_PERSON, &fuzz_wait, sizeof fuzz_wait, time_us); return; }
    if (selector == 10u) { (void)fuzz_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &fuzz_attention, sizeof fuzz_attention, time_us); return; }
    (void)fuzz_fold(EDITORIAL_CHANNEL_SET, &fuzz_draft, 8u, time_us);
}

static void fuzz_channels(uint8_t selector, int64_t time_us) {
    if (selector == 0u) { (void)fuzz_fold(CHANNELS_SWITCH_SET, &fuzz_toggle, sizeof fuzz_toggle, time_us); return; }
    if (selector == 1u) { (void)fuzz_fold(CHANNELS_ALERT, &fuzz_alert, sizeof fuzz_alert, time_us); return; }
    if (selector == 2u) { (void)fuzz_fold(CHANNELS_ENDED, &fuzz_ended, sizeof fuzz_ended, time_us); return; }
    if (selector == 3u) { (void)fuzz_fold(CHANNELS_STORY_REFUSED, &fuzz_story, sizeof fuzz_story, time_us); return; }
    (void)fuzz_fold(CHANNELS_CONFIRMED, &fuzz_confirmed, sizeof fuzz_confirmed, time_us);
}

static void fuzz_assist(uint8_t selector, int64_t time_us) {
    if (selector == 0u) { (void)fuzz_fold(ASSIST_MANUAL_OPENED, &fuzz_opened, sizeof fuzz_opened, time_us); return; }
    if (selector == 1u) { (void)fuzz_fold(ASSIST_MANUAL_ALERTED, &fuzz_alerted, sizeof fuzz_alerted, time_us); return; }
    if (selector == 2u) { (void)fuzz_fold(ASSIST_MANUAL_LINK_RECORDED, &fuzz_link, sizeof fuzz_link, time_us); return; }
    if (selector == 3u) { (void)fuzz_fold(ASSIST_MANUAL_CLOSED, &fuzz_closed, sizeof fuzz_closed, time_us); return; }
    if (selector == 4u) { (void)fuzz_fold(ASSIST_JOB_OPENED, &fuzz_job, sizeof fuzz_job, time_us); return; }
    if (selector == 5u) { (void)fuzz_fold(ASSIST_JOB_REPORTED, &fuzz_report, sizeof fuzz_report, time_us); return; }
    if (selector == 6u) { (void)fuzz_fold(ASSIST_LEASE_EXPIRED, &fuzz_expired, sizeof fuzz_expired, time_us); return; }
    if (selector == 7u) { (void)fuzz_fold(ASSIST_DESK_SITE_SET, &fuzz_site, sizeof fuzz_site, time_us); return; }
    (void)fuzz_fold(EDITORIAL_DESK_CLEARED, &fuzz_cleared, sizeof fuzz_cleared, time_us);
}

static void fuzz_check_state(void) {
    fuzz_require(posting_alerts_active(&fuzz_state) <= 512u);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &fuzz_state.records[slot];
        if (record->active == 0) continue;
        fuzz_require(record->kind >= 1u && record->kind <= POSTING_ALERT_MAX);
        fuzz_require(record->severity == posting_alerts_severity(record->kind));
        fuzz_require(record->count >= 1u);
        fuzz_require(record->first_us <= record->last_us);
        fuzz_require(record->channel >= 1u && record->channel <= 16u);
    }
}

static void fuzz_one_step(const uint8_t *source, uint32_t step) {
    uint8_t selector = (uint8_t)(source[0] % 26u);
    int64_t time_us = (int64_t)(step + 1u) * 1000000;
    fuzz_id(fuzz_post_id, 0x10u, source, 8u);
    fuzz_id(fuzz_pub_id, 0x30u, source, 8u);
    fuzz_id(fuzz_job_id, 0x40u, source, 8u);
    fuzz_prepare_post(source);
    fuzz_prepare_pub(source);
    fuzz_prepare_manual();
    fuzz_prepare_desk(source);
    fuzz_prepare_channels(source);
    if (selector < 5u) fuzz_editorial_posts(selector, time_us);
    else if (selector < 12u) fuzz_editorial_pubs(selector, time_us);
    else if (selector < 17u) fuzz_channels((uint8_t)(selector - 12u), time_us);
    else fuzz_assist((uint8_t)(selector - 17u), time_us);
    fuzz_check_state();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t room = size > 64u ? 64u : size;
    uint32_t steps = (uint32_t)(room / 8u);
    posting_alerts_init(&fuzz_state);
    for (uint32_t step = 0; step < steps; step++) {
        fuzz_one_step(data + (size_t)step * 8u, step);
    }
    return 0;
}
