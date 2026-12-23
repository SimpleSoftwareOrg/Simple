#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state state;
static desk_jobs_outcome outcome;
static desk_report_req report_req;
static desk_job_claim_view claim_view;
static desk_evidence_view evidence_view;

static void prepare_claimed(uint32_t number, uint8_t job_id[ASSIST_ID_BYTES], desk_job_claim_view *claim) {
    helper_job_spec spec = {.number = number, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_jobs_init(&state);
    (void)desk_jobs_set_identity(&state, HELPER_DESK_ID);
    (void)helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xAA);
    (void)helper_open_job(&state, spec, job_id);
    (void)helper_claim_job(&state, job_id, 2000, claim);
}

static void init_report(desk_report_req *req, const uint8_t job_id[ASSIST_ID_BYTES], uint64_t lease_seq) {
    memset(req, 0, sizeof *req);
    req->caller_id = HELPER_DESK_ID;
    memcpy(req->job_id, job_id, ASSIST_ID_BYTES);
    req->lease_seq = lease_seq;
    req->now_utc = 2500;
}

static void t_report_wrong_lease_and_after_expiry_refused(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    prepare_claimed(1, job_id, &claim_view);
    init_report(&report_req, job_id, claim_view.lease_seq + 1);
    report_req.result = 2;
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 9);
    report_req.lease_seq = claim_view.lease_seq;
    report_req.now_utc = 2900;
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 10);
    report_req.now_utc = 3000;
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 10);
}

static void check_live_evidence(ctest_t *test, const desk_job_claim_view *claim, const desk_report_req *req,
                                const desk_jobs_outcome *result) {
    editorial_pub_live live;
    memcpy(&live, result->emits[1].payload, sizeof live);
    CHECK_EQ_U64(test, live.actor, 3);
    CHECK_EQ_U64(test, live.confirmed, 1);
    CHECK_EQ_MEM(test, result->emits[1].payload + sizeof live, live.url_bytes, req->url, req->url_bytes);
    CHECK(test, helper_fold_outcome(&state, result, 40));
    CHECK(test, desk_jobs_evidence_of(&state, claim->pub_id, &evidence_view));
    CHECK_EQ_U64(test, evidence_view.count, 8);
    CHECK_EQ_MEM(test, evidence_view.hashes[7], 32, req->evidence_hashes[7], 32);
    CHECK_EQ_U64(test, desk_jobs_open_count(&state), 0);
}

static void t_report_live_emits_pub_live_and_stores_evidence(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    const char *url = "https://site-a.example/post/99";
    prepare_claimed(2, job_id, &claim_view);
    init_report(&report_req, job_id, claim_view.lease_seq);
    report_req.result = 1;
    report_req.submitted = 1;
    report_req.evidence_count = 8;
    for (uint8_t idx = 0; idx < 8; idx++) helper_fill_hash(report_req.evidence_hashes[idx], (uint8_t)(0x10u + idx));
    report_req.url = url;
    report_req.url_bytes = (uint16_t)strlen(url);
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.emit_count, 2);
    CHECK_EQ_U64(test, outcome.emits[0].kind, 16387);
    CHECK_EQ_U64(test, outcome.emits[1].kind, 4104);
    check_live_evidence(test, &claim_view, &report_req, &outcome);
}

static void t_report_live_without_evidence_is_not_confirmed(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    editorial_pub_live live;
    prepare_claimed(6, job_id, &claim_view);
    init_report(&report_req, job_id, claim_view.lease_seq);
    report_req.result = 1;
    report_req.submitted = 1;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.emit_count, 2);
    memcpy(&live, outcome.emits[1].payload, sizeof live);
    CHECK_EQ_U64(test, live.actor, 3);
    CHECK_EQ_U64(test, live.confirmed, 0);
}

static void t_report_failed_and_unknown_map_correctly(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    editorial_pub_failed failed;
    editorial_pub_unknown unknown;
    prepare_claimed(3, job_id, &claim_view);
    init_report(&report_req, job_id, claim_view.lease_seq);
    report_req.result = 2;
    report_req.submitted = 0;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    memcpy(&failed, outcome.emits[1].payload, sizeof failed);
    CHECK_EQ_U64(test, outcome.emits[1].kind, 4105);
    CHECK_EQ_U64(test, failed.actor, 3);
    CHECK_EQ_U64(test, failed.retryable, 1);
    report_req.submitted = 1;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    memcpy(&failed, outcome.emits[1].payload, sizeof failed);
    CHECK_EQ_U64(test, failed.retryable, 0);
    report_req.result = 3;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.emits[1].kind, 4106);
    memcpy(&unknown, outcome.emits[1].payload, sizeof unknown);
    CHECK_EQ_U64(test, unknown.reason, 2);
}

static void t_report_stopped_presubmit_and_postsubmit(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    editorial_pub_failed failed;
    editorial_pub_waits_person wait;
    prepare_claimed(4, job_id, &claim_view);
    init_report(&report_req, job_id, claim_view.lease_seq);
    report_req.result = 4;
    report_req.stop_reason = 4;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.emits[1].kind, 4105);
    memcpy(&failed, outcome.emits[1].payload, sizeof failed);
    CHECK_EQ_U64(test, failed.actor, 1);
    CHECK_EQ_U64(test, failed.retryable, 1);
    CHECK_EQ_MEM(test, outcome.emits[1].payload + sizeof failed, failed.error_bytes, "stop_signin", 11);
    report_req.submitted = 1;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.emits[1].kind, 4107);
    memcpy(&wait, outcome.emits[1].payload, sizeof wait);
    CHECK_EQ_U64(test, wait.reason, 4);
    report_req.stop_reason = 5;
    CHECK(test, desk_jobs_report(&state, &report_req, &outcome));
    memcpy(&wait, outcome.emits[1].payload, sizeof wait);
    CHECK_EQ_U64(test, wait.reason, 3);
}

static void t_report_rejects_bad_fields(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    prepare_claimed(5, job_id, &claim_view);
    init_report(&report_req, job_id, claim_view.lease_seq);
    report_req.result = 4;
    report_req.stop_reason = 0;
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 11);
    report_req.result = 2;
    report_req.stop_reason = 0;
    report_req.url = "https://site-a.example/x";
    report_req.url_bytes = 24;
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 11);
    report_req.url_bytes = 0;
    report_req.evidence_count = 9;
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 11);
}

CTEST_SUITE("desk_jobs_report",
            {"report_wrong_lease_and_after_expiry_refused", t_report_wrong_lease_and_after_expiry_refused},
            {"report_live_emits_pub_live_and_stores_evidence", t_report_live_emits_pub_live_and_stores_evidence},
            {"report_live_without_evidence_is_not_confirmed", t_report_live_without_evidence_is_not_confirmed},
            {"report_failed_and_unknown_map_correctly", t_report_failed_and_unknown_map_correctly},
            {"report_stopped_presubmit_and_postsubmit", t_report_stopped_presubmit_and_postsubmit},
            {"report_rejects_bad_fields", t_report_rejects_bad_fields})
