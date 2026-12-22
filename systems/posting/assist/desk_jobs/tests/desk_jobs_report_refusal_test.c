#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state desk_jobs_report_refusal_state;
static desk_jobs_state desk_jobs_report_refusal_saved;
static desk_jobs_outcome desk_jobs_report_refusal_outcome;
static desk_job_claim_view desk_jobs_report_refusal_claim;
static desk_report_req desk_jobs_report_refusal_req;
static uint8_t desk_jobs_report_refusal_job_id[ASSIST_ID_BYTES];
static char desk_jobs_report_refusal_overlong[513];

static void desk_jobs_report_refusal_snapshot(void) {
    memcpy(&desk_jobs_report_refusal_saved, &desk_jobs_report_refusal_state,
           sizeof desk_jobs_report_refusal_state);
}

static void desk_jobs_report_refusal_expect_state_same(ctest_t *test) {
    CHECK(test, memcmp(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_saved,
                       sizeof desk_jobs_report_refusal_state) == 0);
}

static void desk_jobs_report_refusal_expect_reject(ctest_t *test, uint8_t reason,
                                                   const uint8_t *subject) {
    assist_rejected rejected;
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.status, DESK_OUTCOME_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.reason, reason);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.emit_count, 1);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.emits[0].kind, ASSIST_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.emits[0].len, 24);
    memcpy(&rejected, desk_jobs_report_refusal_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, reason);
    CHECK_EQ_MEM(test, rejected.subject, 16, subject, 16);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.emits[1].kind, 0);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.emits[1].len, 0);
    CHECK_EQ_U64(test, desk_jobs_report_refusal_outcome.emits[1].payload[0], 0);
}

static void desk_jobs_report_refusal_init_request(uint64_t lease_seq) {
    memset(&desk_jobs_report_refusal_req, 0, sizeof desk_jobs_report_refusal_req);
    desk_jobs_report_refusal_req.caller_id = HELPER_DESK_ID;
    memcpy(desk_jobs_report_refusal_req.job_id, desk_jobs_report_refusal_job_id, ASSIST_ID_BYTES);
    desk_jobs_report_refusal_req.lease_seq = lease_seq;
    desk_jobs_report_refusal_req.now_utc = 2500;
}

static void desk_jobs_report_refusal_prepare(ctest_t *test, uint32_t number) {
    helper_job_spec spec = {.number = number, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_jobs_init(&desk_jobs_report_refusal_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_report_refusal_state, HELPER_DESK_ID));
    CHECK(test, helper_set_playbook(&desk_jobs_report_refusal_state, HELPER_CHANNEL, "site_pb", 0xAA));
    CHECK(test, helper_open_job(&desk_jobs_report_refusal_state, spec, desk_jobs_report_refusal_job_id));
    CHECK(test, helper_claim_job(&desk_jobs_report_refusal_state, desk_jobs_report_refusal_job_id, 2000,
                                 &desk_jobs_report_refusal_claim));
    desk_jobs_report_refusal_init_request(desk_jobs_report_refusal_claim.lease_seq);
}

static void t_desk_jobs_report_refusal_null_arguments(ctest_t *test) {
    uint8_t zero[ASSIST_ID_BYTES] = {0};
    desk_jobs_init(&desk_jobs_report_refusal_state);
    helper_fill_id(desk_jobs_report_refusal_job_id, 0x44, 1);
    desk_jobs_report_refusal_init_request(1);
    desk_jobs_report_refusal_snapshot();
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req, NULL));
    CHECK(test, !desk_jobs_report(NULL, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, zero);
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, NULL,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, zero);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_unknown_job(ctest_t *test) {
    desk_jobs_init(&desk_jobs_report_refusal_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_report_refusal_state, HELPER_DESK_ID));
    helper_fill_id(desk_jobs_report_refusal_job_id, 0x44, 2);
    desk_jobs_report_refusal_init_request(1);
    desk_jobs_report_refusal_snapshot();
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 6, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_unclaimed_job_bad_state(ctest_t *test) {
    helper_job_spec spec = {.number = 3, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_jobs_init(&desk_jobs_report_refusal_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_report_refusal_state, HELPER_DESK_ID));
    CHECK(test, helper_set_playbook(&desk_jobs_report_refusal_state, HELPER_CHANNEL, "site_pb", 0xAA));
    CHECK(test, helper_open_job(&desk_jobs_report_refusal_state, spec, desk_jobs_report_refusal_job_id));
    desk_jobs_report_refusal_init_request(1);
    desk_jobs_report_refusal_snapshot();
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 12, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_other_worker(ctest_t *test) {
    assist_job_claimed claimed;
    ev_head head;
    helper_job_spec spec = {.number = 4, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_jobs_init(&desk_jobs_report_refusal_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_report_refusal_state, HELPER_DESK_ID));
    CHECK(test, helper_set_playbook(&desk_jobs_report_refusal_state, HELPER_CHANNEL, "site_pb", 0xAA));
    CHECK(test, helper_open_job(&desk_jobs_report_refusal_state, spec, desk_jobs_report_refusal_job_id));
    memset(&claimed, 0, sizeof claimed);
    memcpy(claimed.job_id, desk_jobs_report_refusal_job_id, ASSIST_ID_BYTES);
    claimed.lease_seq = 1;
    claimed.lease_end_utc = 5000;
    claimed.worker_id = HELPER_OTHER_ID;
    memset(&head, 0, sizeof head);
    head.kind = ASSIST_JOB_CLAIMED;
    head.len = sizeof claimed;
    head.seq = 1;
    CHECK(test, desk_jobs_fold(&desk_jobs_report_refusal_state, &head, &claimed));
    desk_jobs_report_refusal_init_request(1);
    desk_jobs_report_refusal_snapshot();
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 8, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_result_outside_range(ctest_t *test) {
    desk_jobs_report_refusal_prepare(test, 5);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 0;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_req.result = 5;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_submitted_above_one(ctest_t *test) {
    desk_jobs_report_refusal_prepare(test, 6);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 2;
    desk_jobs_report_refusal_req.submitted = 2;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_stopped_with_url(ctest_t *test) {
    desk_jobs_report_refusal_prepare(test, 7);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 4;
    desk_jobs_report_refusal_req.stop_reason = 4;
    desk_jobs_report_refusal_req.url = "x";
    desk_jobs_report_refusal_req.url_bytes = 1;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_stopped_reason_above_range(ctest_t *test) {
    desk_jobs_report_refusal_prepare(test, 8);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 4;
    desk_jobs_report_refusal_req.stop_reason = 12;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_reason_on_non_stopped(ctest_t *test) {
    desk_jobs_report_refusal_prepare(test, 9);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 1;
    desk_jobs_report_refusal_req.stop_reason = 1;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_bad_live_url(ctest_t *test) {
    char control[1] = {0x01};
    char del[1] = {0x7F};
    desk_jobs_report_refusal_prepare(test, 10);
    memset(desk_jobs_report_refusal_overlong, 'a', sizeof desk_jobs_report_refusal_overlong);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 1;
    desk_jobs_report_refusal_req.stop_reason = 0;
    desk_jobs_report_refusal_req.submitted = 1;
    desk_jobs_report_refusal_req.url = NULL;
    desk_jobs_report_refusal_req.url_bytes = 1;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_req.url = desk_jobs_report_refusal_overlong;
    desk_jobs_report_refusal_req.url_bytes = 513;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_req.url = control;
    desk_jobs_report_refusal_req.url_bytes = 1;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_req.url = del;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    desk_jobs_report_refusal_expect_state_same(test);
}

static void t_desk_jobs_report_refusal_high_url_byte_refused(ctest_t *test) {
    char high[1];
    unsigned char raw = 0x80;
    desk_jobs_report_refusal_prepare(test, 11);
    memcpy(high, &raw, 1);
    desk_jobs_report_refusal_snapshot();
    desk_jobs_report_refusal_req.result = 1;
    desk_jobs_report_refusal_req.stop_reason = 0;
    desk_jobs_report_refusal_req.submitted = 1;
    desk_jobs_report_refusal_req.url = high;
    desk_jobs_report_refusal_req.url_bytes = 1;
    CHECK(test, !desk_jobs_report(&desk_jobs_report_refusal_state, &desk_jobs_report_refusal_req,
                                  &desk_jobs_report_refusal_outcome));
    desk_jobs_report_refusal_expect_reject(test, 11, desk_jobs_report_refusal_job_id);
    CHECK_EQ_STR(test, desk_jobs_reason_text(desk_jobs_report_refusal_outcome.reason),
                 "field value is invalid");
    desk_jobs_report_refusal_expect_state_same(test);
}

CTEST_SUITE("desk_jobs_report_refusal",
            {"null_arguments", t_desk_jobs_report_refusal_null_arguments},
            {"unknown_job", t_desk_jobs_report_refusal_unknown_job},
            {"unclaimed_job_bad_state", t_desk_jobs_report_refusal_unclaimed_job_bad_state},
            {"other_worker", t_desk_jobs_report_refusal_other_worker},
            {"result_outside_range", t_desk_jobs_report_refusal_result_outside_range},
            {"submitted_above_one", t_desk_jobs_report_refusal_submitted_above_one},
            {"stopped_with_url", t_desk_jobs_report_refusal_stopped_with_url},
            {"stopped_reason_above_range", t_desk_jobs_report_refusal_stopped_reason_above_range},
            {"reason_on_non_stopped", t_desk_jobs_report_refusal_reason_on_non_stopped},
            {"bad_live_url", t_desk_jobs_report_refusal_bad_live_url},
            {"high_url_byte_refused",
             t_desk_jobs_report_refusal_high_url_byte_refused})
