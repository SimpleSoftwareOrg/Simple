#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

static posting_alerts_state capacity_state;

static void posting_alerts_capacity_id(uint8_t out[16], uint32_t num) {
    memset(out, 0, 16);
    out[0] = 0x30u;
    out[12] = (uint8_t)(num >> 24);
    out[13] = (uint8_t)(num >> 16);
    out[14] = (uint8_t)(num >> 8);
    out[15] = (uint8_t)num;
}

static void posting_alerts_capacity_wait(uint32_t num, int64_t time_us) {
    uint8_t pub_id[16];
    editorial_pub_waits_person wait = {.channel = 1u, .reason = 2u};
    ev_head head;
    posting_alerts_capacity_id(pub_id, num);
    memcpy(wait.pub_id, pub_id, 16);
    memset(&head, 0, sizeof head);
    head.kind = EDITORIAL_PUB_WAITS_PERSON;
    head.len = sizeof wait;
    head.time_us = time_us;
    (void)posting_alerts_fold(&capacity_state, &head, &wait);
}

static void posting_alerts_capacity_job(uint32_t num, int64_t time_us) {
    uint8_t job_id[16], pub_id[16], post_id[16];
    assist_job_opened job = {.channel = 7u, .revision = 1u, .playbook_name_bytes = 1u};
    ev_head head;
    posting_alerts_capacity_id(job_id, num);
    job_id[0] = 0x40u;
    posting_alerts_capacity_id(pub_id, num);
    posting_alerts_capacity_id(post_id, num);
    post_id[0] = 0x10u;
    memcpy(job.job_id, job_id, 16);
    memcpy(job.pub_id, pub_id, 16);
    memcpy(job.post_id, post_id, 16);
    job.playbook_name[0] = 'p';
    memset(&head, 0, sizeof head);
    head.kind = ASSIST_JOB_OPENED;
    head.len = sizeof job;
    head.time_us = time_us;
    (void)posting_alerts_fold(&capacity_state, &head, &job);
}

static bool posting_alerts_capacity_has(uint8_t kind, const uint8_t subject[16]) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &capacity_state.records[slot];
        if (record->active != 0 && record->kind == kind && memcmp(record->subject, subject, 16) == 0) return true;
    }
    return false;
}

static void t_full_table_drops_oldest_person_and_counts(ctest_t *test) {
    uint8_t oldest[16], newest[16];
    posting_alerts_init(&capacity_state);
    posting_alerts_capacity_id(oldest, 1u);
    posting_alerts_capacity_id(newest, 514u);
    for (uint32_t num = 1u; num <= 512u; num++) posting_alerts_capacity_wait(num, (int64_t)num * 1000000);
    CHECK_EQ_U64(test, posting_alerts_active(&capacity_state), 512);
    CHECK_EQ_U64(test, posting_alerts_dropped(&capacity_state), 0);
    posting_alerts_capacity_wait(513u, 513000000);
    CHECK_EQ_U64(test, posting_alerts_active(&capacity_state), 512);
    CHECK_EQ_U64(test, posting_alerts_dropped(&capacity_state), 1);
    CHECK(test, !posting_alerts_capacity_has(POSTING_ALERT_PUB_WAIT, oldest));
    posting_alerts_capacity_wait(514u, 514000000);
    CHECK_EQ_U64(test, posting_alerts_dropped(&capacity_state), 2);
    CHECK(test, posting_alerts_capacity_has(POSTING_ALERT_PUB_WAIT, newest));
}

static void t_informational_dropped_before_person_even_when_newer(ctest_t *test) {
    uint8_t job_id[16];
    posting_alerts_init(&capacity_state);
    for (uint32_t num = 1u; num <= 511u; num++) posting_alerts_capacity_wait(num, (int64_t)num * 1000000);
    posting_alerts_capacity_job(1u, 600000000);
    posting_alerts_capacity_id(job_id, 1u);
    job_id[0] = 0x40u;
    CHECK(test, posting_alerts_capacity_has(POSTING_ALERT_DESK_JOB, job_id));
    posting_alerts_capacity_wait(512u, 700000000);
    CHECK_EQ_U64(test, posting_alerts_active(&capacity_state), 512);
    CHECK_EQ_U64(test, posting_alerts_dropped(&capacity_state), 1);
    CHECK(test, !posting_alerts_capacity_has(POSTING_ALERT_DESK_JOB, job_id));
}

static void t_repeat_on_full_table_updates_without_dropping(ctest_t *test) {
    uint8_t first[16];
    const posting_alert_record *found = NULL;
    posting_alerts_init(&capacity_state);
    posting_alerts_capacity_id(first, 1u);
    for (uint32_t num = 1u; num <= 512u; num++) posting_alerts_capacity_wait(num, (int64_t)num * 1000000);
    posting_alerts_capacity_wait(1u, 900000000);
    CHECK_EQ_U64(test, posting_alerts_active(&capacity_state), 512);
    CHECK_EQ_U64(test, posting_alerts_dropped(&capacity_state), 0);
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &capacity_state.records[slot];
        if (record->active != 0 && record->kind == POSTING_ALERT_PUB_WAIT &&
            memcmp(record->subject, first, 16) == 0) found = record;
    }
    CHECK(test, found != NULL);
    if (found != NULL) {
        CHECK_EQ_U64(test, found->count, 2);
        CHECK_EQ_U64(test, found->last_us, 900000000);
        CHECK_EQ_U64(test, found->first_us, 1000000);
    }
}

CTEST_SUITE("posting_alerts_capacity",
            {"full_table_drops_oldest_person_and_counts", t_full_table_drops_oldest_person_and_counts},
            {"informational_dropped_before_person_even_when_newer",
             t_informational_dropped_before_person_even_when_newer},
            {"repeat_on_full_table_updates_without_dropping", t_repeat_on_full_table_updates_without_dropping})
