#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state state;
static desk_jobs_outcome outcome;
static desk_jobs_outcome reopen_outcome;
static desk_jobs_outcome tick_items[4];
static desk_job_summary summary_items[4];
static desk_report_req report_req;
static desk_job_claim_view claim_view;

static void setup_state(void) {
    desk_jobs_init(&state);
    (void)desk_jobs_set_identity(&state, HELPER_DESK_ID);
}

static helper_job_spec job_spec(uint32_t number, uint8_t channel, int64_t due_utc) {
    helper_job_spec spec = {.number = number, .channel = channel, .due_utc = due_utc};
    return spec;
}

static void check_claim_payload(ctest_t *test, const desk_job_claim_view *claim, const desk_jobs_outcome *result) {
    uint8_t expected_hash[ASSIST_HASH_BYTES];
    uint8_t expected_pb_hash[ASSIST_HASH_BYTES];
    editorial_pub_in_flight flight;
    CHECK_EQ_U64(test, result->emit_count, 2);
    CHECK_EQ_U64(test, result->emits[0].kind, 16385);
    CHECK_EQ_U64(test, result->emits[1].kind, 4103);
    memcpy(&flight, result->emits[1].payload, sizeof flight);
    CHECK_EQ_U64(test, flight.actor, 2);
    CHECK_EQ_U64(test, flight.attempt, 1);
    CHECK_EQ_U64(test, flight.call_seq, 1);
    CHECK_EQ_I64(test, flight.deadline_utc, 5900);
    CHECK_EQ_U64(test, claim->lease_seq, 1);
    CHECK_EQ_I64(test, claim->lease_end_utc, 5900);
    CHECK_EQ_U64(test, claim->revision, 1);
    CHECK_EQ_STR(test, claim->text_selector, "posts_text_of");
    CHECK_EQ_MEM(test, claim->playbook_name, claim->playbook_name_bytes, "local_form_create", 17);
    helper_fill_hash(expected_hash, 0x43);
    helper_fill_hash(expected_pb_hash, 0xBB);
    CHECK_EQ_MEM(test, claim->approval_hash, 32, expected_hash, 32);
    CHECK_EQ_MEM(test, claim->playbook_hash, 32, expected_pb_hash, 32);
}

static void t_unset_identity_refuses_due_claim_and_report(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    desk_summary_page page = {.items = summary_items, .cap = 4};
    desk_claim_req claim_req;
    desk_jobs_init(&state);
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "local_form_create", 0xAA));
    CHECK(test, helper_open_job(&state, job_spec(1, HELPER_CHANNEL, 1000), job_id));
    CHECK_EQ_U64(test, desk_jobs_due(&state, HELPER_DESK_ID, &page), 2);
    CHECK_EQ_U64(test, page.total, 0);
    memset(&claim_req, 0, sizeof claim_req);
    claim_req.caller_id = HELPER_DESK_ID;
    claim_req.now_utc = 2000;
    memcpy(claim_req.job_id, job_id, ASSIST_ID_BYTES);
    CHECK(test, !desk_jobs_claim(&state, &claim_req, &claim_view, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 2);
    CHECK_EQ_U64(test, outcome.emits[0].kind, 16388);
    memset(&report_req, 0, sizeof report_req);
    report_req.caller_id = HELPER_DESK_ID;
    memcpy(report_req.job_id, job_id, ASSIST_ID_BYTES);
    CHECK(test, !desk_jobs_report(&state, &report_req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 2);
    CHECK(test, !desk_jobs_set_identity(&state, 0));
}

static void t_wrong_identity_refused(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    desk_summary_page page = {.items = summary_items, .cap = 4};
    desk_claim_req req;
    setup_state();
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "local_form_create", 0xAA));
    CHECK(test, helper_open_job(&state, job_spec(2, HELPER_CHANNEL, 1000), job_id));
    CHECK_EQ_U64(test, desk_jobs_due(&state, HELPER_OTHER_ID, &page), 2);
    memset(&req, 0, sizeof req);
    req.caller_id = HELPER_OTHER_ID;
    req.now_utc = 2000;
    memcpy(req.job_id, job_id, ASSIST_ID_BYTES);
    CHECK(test, !desk_jobs_claim(&state, &req, &claim_view, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 2);
}

static void t_claim_is_exclusive_and_carries_approved_ref(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    desk_claim_req req;
    setup_state();
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "local_form_create", 0xBB));
    CHECK(test, helper_open_job(&state, job_spec(3, HELPER_CHANNEL, 1000), job_id));
    memset(&req, 0, sizeof req);
    req.caller_id = HELPER_DESK_ID;
    req.now_utc = 5000;
    memcpy(req.job_id, job_id, ASSIST_ID_BYTES);
    CHECK(test, desk_jobs_claim(&state, &req, &claim_view, &outcome));
    check_claim_payload(test, &claim_view, &outcome);
    CHECK(test, helper_fold_outcome(&state, &outcome, 20));
    CHECK(test, !desk_jobs_claim(&state, &req, &claim_view, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 7);
}

static void t_lease_minutes_bounded_and_default_fifteen(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    setup_state();
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xCC));
    CHECK(test, !desk_jobs_set_lease_minutes(&state, 0));
    CHECK(test, !desk_jobs_set_lease_minutes(&state, 121));
    CHECK(test, desk_jobs_set_lease_minutes(&state, 120));
    CHECK(test, helper_open_job(&state, job_spec(4, HELPER_CHANNEL, 1000), job_id));
    CHECK(test, helper_claim_job(&state, job_id, 1000, &claim_view));
    CHECK_EQ_I64(test, claim_view.lease_end_utc, 1000 + 7200);
    CHECK(test, desk_jobs_set_lease_minutes(&state, 1));
    CHECK(test, helper_open_job(&state, job_spec(5, HELPER_CHANNEL, 1000), job_id));
    CHECK(test, helper_claim_job(&state, job_id, 1000, &claim_view));
    CHECK_EQ_I64(test, claim_view.lease_end_utc, 1060);
}

static void t_lease_expiry_moves_to_unknown_and_never_reopens(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    desk_open_req open_req;
    desk_tick_out tick_out = {.items = tick_items, .cap = 4};
    editorial_pub_unknown unknown;
    setup_state();
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xDD));
    open_req = helper_make_open(6, HELPER_CHANNEL, 1000);
    CHECK(test, helper_open_job(&state, job_spec(6, HELPER_CHANNEL, 1000), job_id));
    CHECK(test, helper_claim_job(&state, job_id, 2000, &claim_view));
    CHECK_EQ_U64(test, desk_jobs_tick(&state, 2899, &tick_out), 0);
    CHECK_EQ_U64(test, desk_jobs_tick(&state, 2900, &tick_out), 1);
    CHECK_EQ_U64(test, tick_items[0].emit_count, 2);
    CHECK_EQ_U64(test, tick_items[0].emits[0].kind, 16386);
    CHECK_EQ_U64(test, tick_items[0].emits[1].kind, 4106);
    memcpy(&unknown, tick_items[0].emits[1].payload, sizeof unknown);
    CHECK_EQ_U64(test, unknown.reason, 5);
    CHECK_EQ_U64(test, unknown.call_seq, claim_view.lease_seq);
    CHECK(test, helper_fold_outcome(&state, &tick_items[0], 30));
    CHECK_EQ_U64(test, desk_jobs_open_count(&state), 0);
    CHECK(test, desk_jobs_open(&state, &open_req, &reopen_outcome));
    CHECK_EQ_U64(test, reopen_outcome.status, DESK_OUTCOME_IGNORED);
    CHECK_EQ_U64(test, reopen_outcome.emit_count, 0);
}

static void t_due_lists_unclaimed_oldest_first(ctest_t *test) {
    uint8_t first_id[ASSIST_ID_BYTES];
    uint8_t second_id[ASSIST_ID_BYTES];
    uint8_t third_id[ASSIST_ID_BYTES];
    desk_summary_page page = {.items = summary_items, .cap = 4};
    setup_state();
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xEE));
    CHECK(test, helper_open_job(&state, job_spec(10, HELPER_CHANNEL, 3000), third_id));
    CHECK(test, helper_open_job(&state, job_spec(11, HELPER_CHANNEL, 1000), first_id));
    CHECK(test, helper_open_job(&state, job_spec(12, HELPER_CHANNEL, 2000), second_id));
    CHECK_EQ_U64(test, desk_jobs_due(&state, HELPER_DESK_ID, &page), 0);
    CHECK_EQ_U64(test, page.total, 3);
    CHECK_EQ_MEM(test, summary_items[0].job_id, 16, first_id, 16);
    CHECK_EQ_MEM(test, summary_items[1].job_id, 16, second_id, 16);
    CHECK_EQ_MEM(test, summary_items[2].job_id, 16, third_id, 16);
    CHECK(test, helper_claim_job(&state, first_id, 4000, &claim_view));
    CHECK_EQ_U64(test, desk_jobs_due(&state, HELPER_DESK_ID, &page), 0);
    CHECK_EQ_U64(test, page.total, 2);
    CHECK_EQ_MEM(test, summary_items[0].job_id, 16, second_id, 16);
}

CTEST_SUITE("desk_jobs_claim",
            {"unset_identity_refuses_due_claim_and_report", t_unset_identity_refuses_due_claim_and_report},
            {"wrong_identity_refused", t_wrong_identity_refused},
            {"claim_is_exclusive_and_carries_approved_ref", t_claim_is_exclusive_and_carries_approved_ref},
            {"lease_minutes_bounded_and_default_fifteen", t_lease_minutes_bounded_and_default_fifteen},
            {"lease_expiry_moves_to_unknown_and_never_reopens", t_lease_expiry_moves_to_unknown_and_never_reopens},
            {"due_lists_unclaimed_oldest_first", t_due_lists_unclaimed_oldest_first})
