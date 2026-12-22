#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state desk_jobs_fold_event_state;
static desk_jobs_state desk_jobs_fold_event_saved;
static unsigned char desk_jobs_fold_event_payload[1024];

static void desk_jobs_fold_event_snapshot(void) {
    memcpy(&desk_jobs_fold_event_saved, &desk_jobs_fold_event_state,
           sizeof desk_jobs_fold_event_state);
}

static bool desk_jobs_fold_event_call(uint16_t kind, uint32_t len, const void *payload) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.seq = 1;
    return desk_jobs_fold(&desk_jobs_fold_event_state, &head, payload);
}

static void desk_jobs_fold_event_expect_invalid(ctest_t *test, bool result, uint32_t unapplied) {
    desk_jobs_fold_event_saved.unapplied = unapplied;
    CHECK(test, result);
    CHECK_EQ_U64(test, desk_jobs_fold_event_state.unapplied, unapplied);
    CHECK(test, memcmp(&desk_jobs_fold_event_state, &desk_jobs_fold_event_saved,
                       sizeof desk_jobs_fold_event_state) == 0);
}

static void desk_jobs_fold_event_prepare(ctest_t *test, uint32_t number,
                                         uint8_t job_id[ASSIST_ID_BYTES]) {
    helper_job_spec spec = {.number = number, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_jobs_init(&desk_jobs_fold_event_state);
    CHECK(test, helper_set_playbook(&desk_jobs_fold_event_state, HELPER_CHANNEL, "site_pb", 0xAA));
    CHECK(test, helper_open_job(&desk_jobs_fold_event_state, spec, job_id));
}

static assist_job_claimed desk_jobs_fold_event_claimed(const uint8_t job_id[ASSIST_ID_BYTES],
                                                       uint64_t lease_seq, uint32_t worker_id) {
    assist_job_claimed event;
    memset(&event, 0, sizeof event);
    memcpy(event.job_id, job_id, ASSIST_ID_BYTES);
    event.lease_seq = lease_seq;
    event.lease_end_utc = 5000;
    event.worker_id = worker_id;
    return event;
}

static void desk_jobs_fold_event_prepare_claimed(ctest_t *test, uint32_t number,
                                                  uint8_t job_id[ASSIST_ID_BYTES]) {
    assist_job_claimed claimed;
    desk_jobs_fold_event_prepare(test, number, job_id);
    claimed = desk_jobs_fold_event_claimed(job_id, 1, HELPER_DESK_ID);
    CHECK(test, desk_jobs_fold_event_call(ASSIST_JOB_CLAIMED, sizeof claimed, &claimed));
}

static assist_lease_expired desk_jobs_fold_event_expired(const uint8_t job_id[ASSIST_ID_BYTES],
                                                         uint64_t lease_seq, uint32_t worker_id) {
    assist_lease_expired event;
    memset(&event, 0, sizeof event);
    memcpy(event.job_id, job_id, ASSIST_ID_BYTES);
    helper_fill_id(event.pub_id, 0x66, 1);
    event.lease_seq = lease_seq;
    event.expired_utc = 3000;
    event.worker_id = worker_id;
    event.channel = HELPER_CHANNEL;
    return event;
}

static assist_job_reported desk_jobs_fold_event_reported(const uint8_t job_id[ASSIST_ID_BYTES],
                                                         uint64_t lease_seq) {
    assist_job_reported event;
    memset(&event, 0, sizeof event);
    memcpy(event.job_id, job_id, ASSIST_ID_BYTES);
    helper_fill_id(event.pub_id, 0x66, 1);
    event.lease_seq = lease_seq;
    event.worker_id = HELPER_DESK_ID;
    event.channel = HELPER_CHANNEL;
    event.result = ASSIST_RESULT_LIVE;
    return event;
}

static uint32_t desk_jobs_fold_event_pack_reported(const assist_job_reported *event,
                                                   const unsigned char *tail, uint32_t tail_len) {
    memcpy(desk_jobs_fold_event_payload, event, sizeof *event);
    if (tail_len > 0) memcpy(desk_jobs_fold_event_payload + sizeof *event, tail, tail_len);
    return (uint32_t)sizeof *event + tail_len;
}

static void desk_jobs_fold_event_reported_invalid(ctest_t *test, const assist_job_reported *event,
                                                  const unsigned char *tail, uint32_t tail_len) {
    uint32_t len = desk_jobs_fold_event_pack_reported(event, tail, tail_len);
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    bool folded = desk_jobs_fold_event_call(ASSIST_JOB_REPORTED, len, desk_jobs_fold_event_payload);
    desk_jobs_fold_event_expect_invalid(test, folded, 1);
}

static void desk_jobs_fold_event_reported_mismatch(ctest_t *test, const assist_job_reported *event) {
    uint32_t len = desk_jobs_fold_event_pack_reported(event, NULL, 0);
    desk_jobs_fold_event_snapshot();
    uint32_t prior = desk_jobs_fold_event_state.unapplied;
    bool folded = desk_jobs_fold_event_call(ASSIST_JOB_REPORTED, len, desk_jobs_fold_event_payload);
    desk_jobs_fold_event_expect_invalid(test, folded, prior + 1u);
}

static void t_desk_jobs_fold_event_claim_zero_lease_or_worker(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_claimed claimed;
    desk_jobs_fold_event_prepare(test, 1, job_id);
    claimed = desk_jobs_fold_event_claimed(job_id, 0, HELPER_DESK_ID);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_JOB_CLAIMED, sizeof claimed, &claimed));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
    desk_jobs_fold_event_prepare(test, 1, job_id);
    claimed = desk_jobs_fold_event_claimed(job_id, 1, 0);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_JOB_CLAIMED, sizeof claimed, &claimed));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_claim_reserved(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_claimed claimed;
    desk_jobs_fold_event_prepare(test, 2, job_id);
    claimed = desk_jobs_fold_event_claimed(job_id, 1, HELPER_DESK_ID);
    claimed.reserved[0] = 1;
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_JOB_CLAIMED, sizeof claimed, &claimed));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_claim_unknown_job(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_claimed claimed;
    helper_fill_id(job_id, 0x77, 9);
    claimed = desk_jobs_fold_event_claimed(job_id, 1, HELPER_DESK_ID);
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_JOB_CLAIMED, sizeof claimed, &claimed));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_claim_already_claimed(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_claimed claimed;
    desk_jobs_fold_event_prepare_claimed(test, 3, job_id);
    claimed = desk_jobs_fold_event_claimed(job_id, 2, HELPER_DESK_ID);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_JOB_CLAIMED, sizeof claimed, &claimed));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_expired_zero_lease_or_worker(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_lease_expired event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_expired(job_id, 0, HELPER_DESK_ID);
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
    event = desk_jobs_fold_event_expired(job_id, 1, 0);
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_expired_bad_channel(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_lease_expired event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_expired(job_id, 1, HELPER_DESK_ID);
    event.channel = 0;
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
    event = desk_jobs_fold_event_expired(job_id, 1, HELPER_DESK_ID);
    event.channel = 17;
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_expired_reserved(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_lease_expired event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_expired(job_id, 1, HELPER_DESK_ID);
    event.reserved[0] = 1;
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_expired_job_lookup(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t other_id[ASSIST_ID_BYTES];
    assist_lease_expired event;
    helper_fill_id(other_id, 0x88, 10);
    event = desk_jobs_fold_event_expired(other_id, 1, HELPER_DESK_ID);
    desk_jobs_init(&desk_jobs_fold_event_state);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
    desk_jobs_fold_event_prepare(test, 4, job_id);
    event = desk_jobs_fold_event_expired(job_id, 1, HELPER_DESK_ID);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_expired_wrong_lease_or_worker(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_lease_expired event;
    desk_jobs_fold_event_prepare_claimed(test, 5, job_id);
    event = desk_jobs_fold_event_expired(job_id, 2, HELPER_DESK_ID);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
    desk_jobs_fold_event_prepare_claimed(test, 5, job_id);
    event = desk_jobs_fold_event_expired(job_id, 1, HELPER_OTHER_ID);
    desk_jobs_fold_event_snapshot();
    CHECK(test, desk_jobs_fold_event_call(ASSIST_LEASE_EXPIRED, sizeof event, &event));
    desk_jobs_fold_event_expect_invalid(test, true, 1);
}

static void t_desk_jobs_fold_event_reported_lease_or_worker(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 0);
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.worker_id = 0;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_bad_channel(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.channel = 0;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.channel = 17;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_submitted_or_evidence(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.submitted = 2;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.evidence_count = 9;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_reserved(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.reserved[0] = 1;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_result_range(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.result = 0;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.result = 5;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_stopped_reason(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.result = ASSIST_RESULT_STOPPED;
    event.stop_reason = 0;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.result = ASSIST_RESULT_STOPPED;
    event.stop_reason = 12;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_stop_on_non_stopped(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.stop_reason = 1;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_non_live_url(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.result = ASSIST_RESULT_FAILED;
    event.url_bytes = 1;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_evidence_or_url_size(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.evidence_count = 1;
    event.evidence_bytes = 0;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.url_bytes = 513;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_tail_size(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.url_bytes = 1;
    desk_jobs_fold_event_reported_invalid(test, &event, NULL, 0);
}

static void t_desk_jobs_fold_event_reported_high_url_byte(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    unsigned char high = 0x80;
    assist_job_reported event;
    helper_fill_id(job_id, 0x77, 9);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.url_bytes = 1;
    desk_jobs_fold_event_reported_invalid(test, &event, &high, 1);
}

static void t_desk_jobs_fold_event_reported_unknown_job(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t other_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    desk_jobs_fold_event_prepare_claimed(test, 6, job_id);
    helper_fill_id(other_id, 0x88, 10);
    event = desk_jobs_fold_event_reported(other_id, 1);
    desk_jobs_fold_event_reported_mismatch(test, &event);
}

static void t_desk_jobs_fold_event_reported_mismatched_claim(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_reported event;
    desk_jobs_fold_event_prepare_claimed(test, 7, job_id);
    event = desk_jobs_fold_event_reported(job_id, 2);
    desk_jobs_fold_event_reported_mismatch(test, &event);
    desk_jobs_fold_event_prepare_claimed(test, 7, job_id);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.worker_id = HELPER_OTHER_ID;
    desk_jobs_fold_event_reported_mismatch(test, &event);
    desk_jobs_fold_event_prepare_claimed(test, 7, job_id);
    event = desk_jobs_fold_event_reported(job_id, 1);
    event.channel = 8;
    desk_jobs_fold_event_reported_mismatch(test, &event);
}

CTEST_SUITE("desk_jobs_fold_event_refusal",
            {"claim_zero_lease_or_worker", t_desk_jobs_fold_event_claim_zero_lease_or_worker},
            {"claim_reserved", t_desk_jobs_fold_event_claim_reserved},
            {"claim_unknown_job", t_desk_jobs_fold_event_claim_unknown_job},
            {"claim_already_claimed", t_desk_jobs_fold_event_claim_already_claimed},
            {"expired_zero_lease_or_worker", t_desk_jobs_fold_event_expired_zero_lease_or_worker},
            {"expired_bad_channel", t_desk_jobs_fold_event_expired_bad_channel},
            {"expired_reserved", t_desk_jobs_fold_event_expired_reserved},
            {"expired_job_lookup", t_desk_jobs_fold_event_expired_job_lookup},
            {"expired_wrong_lease_or_worker", t_desk_jobs_fold_event_expired_wrong_lease_or_worker},
            {"reported_lease_or_worker", t_desk_jobs_fold_event_reported_lease_or_worker},
            {"reported_bad_channel", t_desk_jobs_fold_event_reported_bad_channel},
            {"reported_submitted_or_evidence", t_desk_jobs_fold_event_reported_submitted_or_evidence},
            {"reported_reserved", t_desk_jobs_fold_event_reported_reserved},
            {"reported_result_range", t_desk_jobs_fold_event_reported_result_range},
            {"reported_stopped_reason", t_desk_jobs_fold_event_reported_stopped_reason},
            {"reported_stop_on_non_stopped", t_desk_jobs_fold_event_reported_stop_on_non_stopped},
            {"reported_non_live_url", t_desk_jobs_fold_event_reported_non_live_url},
            {"reported_evidence_or_url_size", t_desk_jobs_fold_event_reported_evidence_or_url_size},
            {"reported_tail_size", t_desk_jobs_fold_event_reported_tail_size},
            {"reported_high_url_byte", t_desk_jobs_fold_event_reported_high_url_byte},
            {"reported_unknown_job", t_desk_jobs_fold_event_reported_unknown_job},
            {"reported_mismatched_claim", t_desk_jobs_fold_event_reported_mismatched_claim})
