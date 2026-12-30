#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state desk_jobs_request_state;
static desk_jobs_state desk_jobs_request_saved;
static desk_jobs_outcome desk_jobs_request_outcome;
static desk_job_claim_view desk_jobs_request_claim;
static desk_claim_req desk_jobs_request_claim_req;
static desk_job_summary desk_jobs_request_items[2];
static desk_summary_page desk_jobs_request_page;
static desk_jobs_outcome desk_jobs_request_tick_items[2];
static desk_tick_out desk_jobs_request_ticks;
static desk_evidence_view desk_jobs_request_evidence;
static desk_playbook_view desk_jobs_request_playbook;
static uint8_t desk_jobs_request_job_id[ASSIST_ID_BYTES];
static uint8_t desk_jobs_request_job_two[ASSIST_ID_BYTES];
static uint8_t desk_jobs_request_pub_id[ASSIST_ID_BYTES];

static void desk_jobs_request_snapshot(void) {
    memcpy(&desk_jobs_request_saved, &desk_jobs_request_state, sizeof desk_jobs_request_state);
}

static void desk_jobs_request_expect_state_same(ctest_t *test) {
    CHECK(test, memcmp(&desk_jobs_request_state, &desk_jobs_request_saved,
                       sizeof desk_jobs_request_state) == 0);
}

static void desk_jobs_request_expect_reject_subject(ctest_t *test, uint8_t reason,
                                                    const uint8_t *subject) {
    assist_rejected rejected;
    CHECK_EQ_U64(test, desk_jobs_request_outcome.status, DESK_OUTCOME_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.reason, reason);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.emit_count, 1);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.emits[0].kind, ASSIST_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.emits[0].len, 24);
    memcpy(&rejected, desk_jobs_request_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, reason);
    CHECK_EQ_MEM(test, rejected.subject, 16, subject, 16);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.emits[1].kind, 0);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.emits[1].len, 0);
    CHECK_EQ_U64(test, desk_jobs_request_outcome.emits[1].payload[0], 0);
}

static void desk_jobs_request_expect_reject(ctest_t *test, uint8_t reason) {
    uint8_t zero[ASSIST_ID_BYTES] = {0};
    desk_jobs_request_expect_reject_subject(test, reason, zero);
}

static void t_desk_jobs_request_open_refuses_null_arguments(ctest_t *test) {
    desk_open_req request = helper_make_open(1, HELPER_CHANNEL, 1000);
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_snapshot();
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, NULL));
    CHECK(test, !desk_jobs_open(NULL, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, NULL, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_open_refuses_bad_channel(ctest_t *test) {
    desk_open_req request = helper_make_open(1, HELPER_CHANNEL, 1000);
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_snapshot();
    request.due.channel = 0;
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 4);
    request.due.channel = 17;
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 4);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_open_refuses_zero_rev_and_high_attempt(ctest_t *test) {
    desk_open_req request = helper_make_open(1, HELPER_CHANNEL, 1000);
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_snapshot();
    request.due.revision = 0;
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    request = helper_make_open(1, HELPER_CHANNEL, 1000);
    request.due.attempt = 101;
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_open_refuses_zero_post_and_approval(ctest_t *test) {
    desk_open_req request = helper_make_open(1, HELPER_CHANNEL, 1000);
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_snapshot();
    memset(request.due.post_id, 0, ASSIST_ID_BYTES);
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    request = helper_make_open(1, HELPER_CHANNEL, 1000);
    memset(request.approval_hash, 0, ASSIST_HASH_BYTES);
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_open_refuses_mismatched_pub_id(ctest_t *test) {
    desk_open_req request = helper_make_open(1, HELPER_CHANNEL, 1000);
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_snapshot();
    memset(request.due.pub_id, 0x99, ASSIST_ID_BYTES);
    CHECK(test, !desk_jobs_open(&desk_jobs_request_state, &request, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_claim_refuses_null_arguments(ctest_t *test) {
    desk_jobs_init(&desk_jobs_request_state);
    memset(&desk_jobs_request_claim_req, 0, sizeof desk_jobs_request_claim_req);
    memset(&desk_jobs_request_claim, 0x5A, sizeof desk_jobs_request_claim);
    desk_jobs_request_snapshot();
    CHECK(test, !desk_jobs_claim(&desk_jobs_request_state, &desk_jobs_request_claim_req,
                                 &desk_jobs_request_claim, NULL));
    CHECK_EQ_U64(test, desk_jobs_request_claim.playbook_name_bytes, 0x5A);
    CHECK(test, !desk_jobs_claim(NULL, &desk_jobs_request_claim_req,
                                 &desk_jobs_request_claim, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    CHECK_EQ_U64(test, desk_jobs_request_claim.lease_seq, 0);
    CHECK(test, !desk_jobs_claim(&desk_jobs_request_state, NULL,
                                 &desk_jobs_request_claim, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject(test, 11);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_claim_refuses_unknown_job(ctest_t *test) {
    desk_jobs_init(&desk_jobs_request_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_request_state, HELPER_DESK_ID));
    helper_fill_id(desk_jobs_request_job_id, 0x77, 9);
    memset(&desk_jobs_request_claim_req, 0, sizeof desk_jobs_request_claim_req);
    desk_jobs_request_claim_req.caller_id = HELPER_DESK_ID;
    desk_jobs_request_claim_req.now_utc = 2000;
    memcpy(desk_jobs_request_claim_req.job_id, desk_jobs_request_job_id, ASSIST_ID_BYTES);
    desk_jobs_request_snapshot();
    memset(&desk_jobs_request_claim, 0x5A, sizeof desk_jobs_request_claim);
    CHECK(test, !desk_jobs_claim(&desk_jobs_request_state, &desk_jobs_request_claim_req,
                                 &desk_jobs_request_claim, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject_subject(test, 6, desk_jobs_request_job_id);
    CHECK_EQ_U64(test, desk_jobs_request_claim.lease_seq, 0);
    desk_jobs_request_expect_state_same(test);
}

static bool desk_jobs_request_fold_max_claim(const uint8_t job_id[ASSIST_ID_BYTES]) {
    assist_job_claimed claimed;
    ev_head head;
    memset(&claimed, 0, sizeof claimed);
    memcpy(claimed.job_id, job_id, ASSIST_ID_BYTES);
    claimed.lease_seq = (uint64_t)INT64_MAX;
    claimed.lease_end_utc = 5000;
    claimed.worker_id = HELPER_DESK_ID;
    memset(&head, 0, sizeof head);
    head.kind = ASSIST_JOB_CLAIMED;
    head.len = sizeof claimed;
    head.seq = 1;
    return desk_jobs_fold(&desk_jobs_request_state, &head, &claimed);
}

static void t_desk_jobs_request_claim_refuses_max_lease_sequence(ctest_t *test) {
    helper_job_spec first = {.number = 1, .channel = HELPER_CHANNEL, .due_utc = 1000};
    helper_job_spec second = {.number = 2, .channel = HELPER_CHANNEL, .due_utc = 2000};
    desk_jobs_init(&desk_jobs_request_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_request_state, HELPER_DESK_ID));
    CHECK(test, helper_set_playbook(&desk_jobs_request_state, HELPER_CHANNEL, "site_pb", 0xAA));
    CHECK(test, helper_open_job(&desk_jobs_request_state, first, desk_jobs_request_job_id));
    CHECK(test, helper_open_job(&desk_jobs_request_state, second, desk_jobs_request_job_two));
    CHECK(test, desk_jobs_request_fold_max_claim(desk_jobs_request_job_id));
    desk_jobs_request_snapshot();
    memset(&desk_jobs_request_claim_req, 0, sizeof desk_jobs_request_claim_req);
    desk_jobs_request_claim_req.caller_id = HELPER_DESK_ID;
    desk_jobs_request_claim_req.now_utc = 2000;
    memcpy(desk_jobs_request_claim_req.job_id, desk_jobs_request_job_two, ASSIST_ID_BYTES);
    memset(&desk_jobs_request_claim, 0x5A, sizeof desk_jobs_request_claim);
    CHECK(test, !desk_jobs_claim(&desk_jobs_request_state, &desk_jobs_request_claim_req,
                                 &desk_jobs_request_claim, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject_subject(test, 1, desk_jobs_request_job_two);
    CHECK_EQ_U64(test, desk_jobs_request_claim.lease_seq, 0);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_claim_refuses_time_overflow(ctest_t *test) {
    helper_job_spec spec = {.number = 3, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_jobs_init(&desk_jobs_request_state);
    CHECK(test, desk_jobs_set_identity(&desk_jobs_request_state, HELPER_DESK_ID));
    CHECK(test, helper_set_playbook(&desk_jobs_request_state, HELPER_CHANNEL, "site_pb", 0xBB));
    CHECK(test, helper_open_job(&desk_jobs_request_state, spec, desk_jobs_request_job_id));
    memset(&desk_jobs_request_claim_req, 0, sizeof desk_jobs_request_claim_req);
    desk_jobs_request_claim_req.caller_id = HELPER_DESK_ID;
    desk_jobs_request_claim_req.now_utc = INT64_MAX;
    memcpy(desk_jobs_request_claim_req.job_id, desk_jobs_request_job_id, ASSIST_ID_BYTES);
    desk_jobs_request_snapshot();
    memset(&desk_jobs_request_claim, 0x5A, sizeof desk_jobs_request_claim);
    CHECK(test, !desk_jobs_claim(&desk_jobs_request_state, &desk_jobs_request_claim_req,
                                 &desk_jobs_request_claim, &desk_jobs_request_outcome));
    desk_jobs_request_expect_reject_subject(test, 11, desk_jobs_request_job_id);
    CHECK_EQ_U64(test, desk_jobs_request_claim.lease_seq, 0);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_due_refuses_null_page_and_state(ctest_t *test) {
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_page.items = desk_jobs_request_items;
    desk_jobs_request_page.cap = 2;
    desk_jobs_request_page.total = 5;
    desk_jobs_request_items[0].revision = 1234;
    CHECK_EQ_U64(test, desk_jobs_due(NULL, HELPER_DESK_ID, &desk_jobs_request_page), 11);
    CHECK_EQ_U64(test, desk_jobs_request_page.total, 0);
    desk_jobs_request_page.total = 5;
    CHECK_EQ_U64(test, desk_jobs_due(&desk_jobs_request_state, HELPER_DESK_ID, NULL), 11);
    CHECK_EQ_U64(test, desk_jobs_due(NULL, HELPER_DESK_ID, NULL), 11);
    CHECK_EQ_U64(test, desk_jobs_request_items[0].revision, 1234);
}

static void t_desk_jobs_request_tick_refuses_null_state_or_output(ctest_t *test) {
    desk_jobs_init(&desk_jobs_request_state);
    memset(desk_jobs_request_tick_items, 0x5A, sizeof desk_jobs_request_tick_items);
    desk_jobs_request_ticks.items = desk_jobs_request_tick_items;
    desk_jobs_request_ticks.cap = 2;
    desk_jobs_request_ticks.count = 99;
    desk_jobs_request_snapshot();
    CHECK_EQ_U64(test, desk_jobs_tick(NULL, 2000, &desk_jobs_request_ticks), 0);
    CHECK_EQ_U64(test, desk_jobs_request_ticks.count, 0);
    CHECK_EQ_U64(test, desk_jobs_request_tick_items[0].emit_count, 0x5A);
    CHECK_EQ_U64(test, desk_jobs_tick(&desk_jobs_request_state, 2000, NULL), 0);
    desk_jobs_request_ticks.count = 99;
    desk_jobs_request_ticks.items = NULL;
    CHECK_EQ_U64(test, desk_jobs_tick(&desk_jobs_request_state, 2000, &desk_jobs_request_ticks), 0);
    CHECK_EQ_U64(test, desk_jobs_request_ticks.count, 0);
    desk_jobs_request_expect_state_same(test);
}

static void t_desk_jobs_request_open_count_refuses_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, desk_jobs_open_count(NULL), 0);
}

static void t_desk_jobs_request_open_list_refuses_null_page_and_state(ctest_t *test) {
    desk_jobs_request_page.items = desk_jobs_request_items;
    desk_jobs_request_page.cap = 2;
    desk_jobs_request_page.total = 5;
    desk_jobs_request_items[0].revision = 4321;
    desk_jobs_init(&desk_jobs_request_state);
    CHECK_EQ_U64(test, desk_jobs_open_list(NULL, &desk_jobs_request_page), 0);
    CHECK_EQ_U64(test, desk_jobs_open_list(&desk_jobs_request_state, NULL), 0);
    CHECK_EQ_U64(test, desk_jobs_open_list(NULL, NULL), 0);
    CHECK_EQ_U64(test, desk_jobs_open_list(NULL, &desk_jobs_request_page), 0);
    CHECK_EQ_U64(test, desk_jobs_open_list(&desk_jobs_request_state, &desk_jobs_request_page), 0);
    CHECK_EQ_U64(test, desk_jobs_request_page.total, 0);
    CHECK_EQ_U64(test, desk_jobs_request_items[0].revision, 4321);
}

static void t_desk_jobs_request_for_channel_refuses_bad_arguments(ctest_t *test) {
    desk_jobs_init(&desk_jobs_request_state);
    desk_jobs_request_page.items = desk_jobs_request_items;
    desk_jobs_request_page.cap = 2;
    desk_jobs_request_page.total = 9;
    desk_jobs_request_items[0].revision = 777;
    CHECK_EQ_U64(test, desk_jobs_for_channel(&desk_jobs_request_state, HELPER_CHANNEL, NULL), 0);
    CHECK_EQ_U64(test, desk_jobs_for_channel(NULL, HELPER_CHANNEL, &desk_jobs_request_page), 0);
    CHECK_EQ_U64(test, desk_jobs_request_page.total, 0);
    desk_jobs_request_page.total = 9;
    CHECK_EQ_U64(test, desk_jobs_for_channel(&desk_jobs_request_state, 0, &desk_jobs_request_page), 0);
    CHECK_EQ_U64(test, desk_jobs_request_page.total, 0);
    desk_jobs_request_page.total = 9;
    CHECK_EQ_U64(test, desk_jobs_for_channel(&desk_jobs_request_state, 17, &desk_jobs_request_page), 0);
    CHECK_EQ_U64(test, desk_jobs_request_page.total, 0);
    CHECK_EQ_U64(test, desk_jobs_request_items[0].revision, 777);
}

static void t_desk_jobs_request_claim_of_refuses_null_arguments(ctest_t *test) {
    helper_fill_id(desk_jobs_request_job_id, 0x44, 1);
    desk_jobs_init(&desk_jobs_request_state);
    memset(&desk_jobs_request_claim, 0x5A, sizeof desk_jobs_request_claim);
    CHECK(test, !desk_jobs_claim_of(NULL, desk_jobs_request_job_id, &desk_jobs_request_claim));
    CHECK_EQ_U64(test, desk_jobs_request_claim.playbook_name_bytes, 0x5A);
    CHECK(test, !desk_jobs_claim_of(&desk_jobs_request_state, NULL, &desk_jobs_request_claim));
    CHECK_EQ_U64(test, desk_jobs_request_claim.playbook_name_bytes, 0x5A);
    CHECK(test, !desk_jobs_claim_of(&desk_jobs_request_state, desk_jobs_request_job_id, NULL));
}

static void t_desk_jobs_request_evidence_of_refuses_bad_arguments(ctest_t *test) {
    helper_fill_id(desk_jobs_request_pub_id, 0x55, 1);
    desk_jobs_init(&desk_jobs_request_state);
    memset(&desk_jobs_request_evidence, 0x5A, sizeof desk_jobs_request_evidence);
    CHECK(test, !desk_jobs_evidence_of(NULL, desk_jobs_request_pub_id, &desk_jobs_request_evidence));
    CHECK_EQ_U64(test, desk_jobs_request_evidence.count, 0x5A);
    CHECK(test, !desk_jobs_evidence_of(&desk_jobs_request_state, NULL, &desk_jobs_request_evidence));
    CHECK_EQ_U64(test, desk_jobs_request_evidence.count, 0x5A);
    CHECK(test, !desk_jobs_evidence_of(&desk_jobs_request_state, desk_jobs_request_pub_id, NULL));
    CHECK(test, !desk_jobs_evidence_of(&desk_jobs_request_state, desk_jobs_request_pub_id,
                                       &desk_jobs_request_evidence));
    CHECK_EQ_U64(test, desk_jobs_request_evidence.count, 0x5A);
}

static void t_desk_jobs_request_playbook_of_refuses_bad_arguments(ctest_t *test) {
    desk_jobs_init(&desk_jobs_request_state);
    memset(&desk_jobs_request_playbook, 0x5A, sizeof desk_jobs_request_playbook);
    CHECK(test, !desk_jobs_playbook_of(NULL, HELPER_CHANNEL, &desk_jobs_request_playbook));
    CHECK_EQ_U64(test, desk_jobs_request_playbook.name_bytes, 0x5A);
    CHECK(test, !desk_jobs_playbook_of(&desk_jobs_request_state, HELPER_CHANNEL, NULL));
    CHECK(test, !desk_jobs_playbook_of(&desk_jobs_request_state, 0, &desk_jobs_request_playbook));
    CHECK(test, !desk_jobs_playbook_of(&desk_jobs_request_state, 17, &desk_jobs_request_playbook));
    CHECK(test, !desk_jobs_playbook_of(&desk_jobs_request_state, HELPER_CHANNEL,
                                       &desk_jobs_request_playbook));
    CHECK_EQ_U64(test, desk_jobs_request_playbook.name_bytes, 0x5A);
}

CTEST_SUITE("desk_jobs_request_refusal",
            {"open_refuses_null_arguments", t_desk_jobs_request_open_refuses_null_arguments},
            {"open_refuses_bad_channel", t_desk_jobs_request_open_refuses_bad_channel},
            {"open_refuses_zero_rev_and_high_attempt",
             t_desk_jobs_request_open_refuses_zero_rev_and_high_attempt},
            {"open_refuses_zero_post_and_approval",
             t_desk_jobs_request_open_refuses_zero_post_and_approval},
            {"open_refuses_mismatched_pub_id", t_desk_jobs_request_open_refuses_mismatched_pub_id},
            {"claim_refuses_null_arguments", t_desk_jobs_request_claim_refuses_null_arguments},
            {"claim_refuses_unknown_job", t_desk_jobs_request_claim_refuses_unknown_job},
            {"claim_refuses_max_lease_sequence", t_desk_jobs_request_claim_refuses_max_lease_sequence},
            {"claim_refuses_time_overflow", t_desk_jobs_request_claim_refuses_time_overflow},
            {"due_refuses_null_page_and_state", t_desk_jobs_request_due_refuses_null_page_and_state},
            {"tick_refuses_null_state_or_output", t_desk_jobs_request_tick_refuses_null_state_or_output},
            {"open_count_refuses_null_state", t_desk_jobs_request_open_count_refuses_null_state},
            {"open_list_refuses_null_page_and_state",
             t_desk_jobs_request_open_list_refuses_null_page_and_state},
            {"for_channel_refuses_bad_arguments", t_desk_jobs_request_for_channel_refuses_bad_arguments},
            {"claim_of_refuses_null_arguments", t_desk_jobs_request_claim_of_refuses_null_arguments},
            {"evidence_of_refuses_bad_arguments", t_desk_jobs_request_evidence_of_refuses_bad_arguments},
            {"playbook_of_refuses_bad_arguments", t_desk_jobs_request_playbook_of_refuses_bad_arguments})
