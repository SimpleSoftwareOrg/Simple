#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state state;
static desk_jobs_outcome outcome;
static desk_job_summary summary_items[4];
static desk_job_claim_view claim_view;
static desk_playbook_view playbook_view;

static void seed_three_jobs(uint8_t job_a[ASSIST_ID_BYTES], uint8_t job_b[ASSIST_ID_BYTES],
                            uint8_t job_c[ASSIST_ID_BYTES]) {
    helper_job_spec spec_a = {.number = 1, .channel = 7, .due_utc = 1000};
    helper_job_spec spec_b = {.number = 2, .channel = 8, .due_utc = 2000};
    helper_job_spec spec_c = {.number = 3, .channel = 7, .due_utc = 3000};
    desk_jobs_init(&state);
    (void)desk_jobs_set_identity(&state, HELPER_DESK_ID);
    (void)helper_set_playbook(&state, 7, "site_alpha", 0x11);
    (void)helper_set_playbook(&state, 8, "site_beta", 0x22);
    (void)helper_open_job(&state, spec_a, job_a);
    (void)helper_open_job(&state, spec_b, job_b);
    (void)helper_open_job(&state, spec_c, job_c);
}

static void t_limits_pinned_by_literal_value(ctest_t *test) {
    CHECK_EQ_U64(test, DESK_JOBS_OPEN_CAP, 64);
    CHECK_EQ_U64(test, DESK_EVIDENCE_CAP, 4096);
    CHECK_EQ_U64(test, DESK_LEASE_MINUTES_DEFAULT, 15);
    CHECK_EQ_U64(test, DESK_LEASE_MINUTES_MIN, 1);
    CHECK_EQ_U64(test, DESK_LEASE_MINUTES_MAX, 120);
    CHECK_EQ_U64(test, DESK_SECONDS_PER_MINUTE, 60);
    CHECK_EQ_U64(test, DESK_PLAYBOOK_SLOT_BYTES, 72);
    CHECK_EQ_U64(test, DESK_OPEN_JOB_BYTES, 192);
    CHECK_EQ_U64(test, DESK_EVIDENCE_RECORD_BYTES, 304);
    CHECK_EQ_U64(test, DESK_JOBS_STATE_BYTES, 1258664);
    CHECK_EQ_STR(test, desk_jobs_text_selector(), "posts_text_of");
}

static void t_selectors_open_claim_channel_and_playbook(ctest_t *test) {
    uint8_t job_a[ASSIST_ID_BYTES];
    uint8_t job_b[ASSIST_ID_BYTES];
    uint8_t job_c[ASSIST_ID_BYTES];
    desk_summary_page page = {.items = summary_items, .cap = 4};
    seed_three_jobs(job_a, job_b, job_c);
    CHECK(test, desk_jobs_playbook_of(&state, 7, &playbook_view));
    CHECK_EQ_MEM(test, playbook_view.playbook_name, playbook_view.name_bytes, "site_alpha", 10);
    CHECK_EQ_U64(test, desk_jobs_open_list(&state, &page), 3);
    CHECK_EQ_U64(test, page.total, 3);
    CHECK_EQ_U64(test, desk_jobs_for_channel(&state, 7, &page), 2);
    CHECK_EQ_MEM(test, summary_items[0].job_id, 16, job_a, 16);
    CHECK_EQ_MEM(test, summary_items[1].job_id, 16, job_c, 16);
    CHECK(test, !desk_jobs_claim_of(&state, job_a, &claim_view));
    CHECK(test, helper_claim_job(&state, job_a, 4000, &claim_view));
    CHECK(test, desk_jobs_claim_of(&state, job_a, &claim_view));
    CHECK_EQ_U64(test, claim_view.lease_seq, 1);
}

static void t_playbook_name_validation_rejects_traversal(ctest_t *test) {
    desk_playbook_req req;
    desk_jobs_init(&state);
    memset(&req, 0, sizeof req);
    req.channel = 7;
    helper_fill_hash(req.playbook_hash, 0x33);
    req.playbook_name = "../bad";
    req.name_bytes = 6;
    CHECK(test, !desk_jobs_set_playbook(&state, &req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 11);
    req.playbook_name = "BadName";
    req.name_bytes = 7;
    CHECK(test, !desk_jobs_set_playbook(&state, &req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 11);
}

CTEST_SUITE("desk_jobs_select",
            {"limits_pinned_by_literal_value", t_limits_pinned_by_literal_value},
            {"selectors_open_claim_channel_and_playbook", t_selectors_open_claim_channel_and_playbook},
            {"playbook_name_validation_rejects_traversal", t_playbook_name_validation_rejects_traversal})
