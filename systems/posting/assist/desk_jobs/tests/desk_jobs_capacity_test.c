#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state state;
static desk_jobs_outcome outcome;

static void t_open_job_cap_is_sixty_four(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    desk_open_req req;
    desk_jobs_init(&state);
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xAA));
    for (uint32_t number = 1; number <= 64; number++) {
        helper_job_spec spec = {.number = number, .channel = HELPER_CHANNEL, .due_utc = 1000 + (int64_t)number};
        CHECK(test, helper_open_job(&state, spec, job_id));
    }
    CHECK_EQ_U64(test, desk_jobs_open_count(&state), 64);
    req = helper_make_open(65, HELPER_CHANNEL, 2000);
    CHECK(test, !desk_jobs_open(&state, &req, &outcome));
    CHECK_EQ_U64(test, outcome.status, DESK_OUTCOME_REJECTED);
    CHECK_EQ_U64(test, outcome.reason, 1);
    CHECK_EQ_U64(test, outcome.emits[0].kind, 16388);
    CHECK_EQ_U64(test, desk_jobs_open_count(&state), 64);
}

static void t_open_is_idempotent_by_pub_id(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    helper_job_spec spec = {.number = 1, .channel = HELPER_CHANNEL, .due_utc = 1000};
    desk_open_req req;
    desk_jobs_init(&state);
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xAA));
    req = helper_make_open(1, HELPER_CHANNEL, 1000);
    CHECK(test, helper_open_job(&state, spec, job_id));
    CHECK(test, desk_jobs_open(&state, &req, &outcome));
    CHECK_EQ_U64(test, outcome.status, DESK_OUTCOME_IGNORED);
    CHECK_EQ_U64(test, outcome.emit_count, 0);
    CHECK_EQ_U64(test, desk_jobs_open_count(&state), 1);
}

static void t_open_refuses_non_desk_mode_and_missing_playbook(ctest_t *test) {
    desk_open_req req;
    desk_jobs_init(&state);
    req = helper_make_open(1, HELPER_CHANNEL, 1000);
    req.due.mode = EDITORIAL_MODE_API;
    CHECK(test, !desk_jobs_open(&state, &req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 3);
    req.due.mode = EDITORIAL_MODE_DESK;
    CHECK(test, !desk_jobs_open(&state, &req, &outcome));
    CHECK_EQ_U64(test, outcome.reason, 5);
}

static void t_fold_rejects_corrupt_records_and_counts_unapplied(ctest_t *test) {
    ev_head head;
    unsigned char raw[64];
    desk_jobs_init(&state);
    memset(&head, 0, sizeof head);
    memset(raw, 0xFF, sizeof raw);
    head.kind = ASSIST_JOB_CLAIMED;
    head.len = sizeof(assist_job_claimed);
    CHECK(test, desk_jobs_fold(&state, &head, raw));
    CHECK_EQ_U64(test, state.unapplied, 1);
    head.kind = 0xFFFF;
    head.len = 0;
    CHECK(test, !desk_jobs_fold(&state, &head, raw));
    CHECK_EQ_U64(test, state.unapplied, 2);
}

CTEST_SUITE("desk_jobs_capacity",
            {"open_job_cap_is_sixty_four", t_open_job_cap_is_sixty_four},
            {"open_is_idempotent_by_pub_id", t_open_is_idempotent_by_pub_id},
            {"open_refuses_non_desk_mode_and_missing_playbook", t_open_refuses_non_desk_mode_and_missing_playbook},
            {"fold_rejects_corrupt_records_and_counts_unapplied", t_fold_rejects_corrupt_records_and_counts_unapplied})
