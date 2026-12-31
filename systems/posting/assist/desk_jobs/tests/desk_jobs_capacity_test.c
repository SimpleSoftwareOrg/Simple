#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static desk_jobs_state state;
static desk_jobs_outcome outcome;
static posting_content_state desk_pc_state;
static unsigned char desk_cap_buf[512];
static uint16_t desk_cap_kind;
static uint32_t desk_cap_len;
static uint32_t desk_cap_rejects;
static uint32_t desk_cap_opens;

static unsigned char *desk_cap_reserve(ev_out *evout, uint16_t kind, uint32_t len) {
    (void)evout;
    if (len > sizeof desk_cap_buf) return NULL;
    desk_cap_kind = kind;
    desk_cap_len = len;
    return desk_cap_buf;
}

static void desk_cap_commit(ev_out *evout) {
    ev_head head = {.kind = desk_cap_kind, .len = desk_cap_len, .seq = 1u};
    (void)evout;
    if (desk_cap_kind == ASSIST_REJECTED) {
        desk_cap_rejects += 1u;
        desk_jobs_module.selectors[0].folds[4].fold(&state, &head, desk_cap_buf);
    } else if (desk_cap_kind == ASSIST_JOB_OPENED) {
        desk_cap_opens += 1u;
        desk_jobs_module.selectors[0].folds[0].fold(&state, &head, desk_cap_buf);
    }
}

static void *desk_cap_scratch(ev_out *evout, uint32_t *bytes) {
    (void)evout;
    *bytes = sizeof outcome;
    return &outcome;
}

static const ev_out_ops desk_cap_out_ops = {.reserve = desk_cap_reserve, .commit = desk_cap_commit, .scratch = desk_cap_scratch};

static void desk_cap_tick(void) {
    clock_tick tick = {.at_s = 10u};
    ev_head head = {.kind = ASSIST_CLOCK_TICK, .len = sizeof tick, .seq = 1u};
    ev_view_read reads[2] = {{&desk_pc_state, sizeof desk_pc_state, 0}, {&state, sizeof state, 0}};
    ev_view view = {.reads = reads, .read_count = 2};
    ev_out evout = {.ops = &desk_cap_out_ops, .host = NULL};
    desk_jobs_module.handlers[1].handle(&view, &head, (const unsigned char *)&tick, &evout);
}

static void t_pending_hash_failures_release_slots_for_next_job(ctest_t *test) {
    editorial_pub_due due;
    ev_head head = {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, .len = sizeof due, .seq = 1u};
    static desk_open_req valid;
    desk_jobs_init(&state);
    memset(&desk_pc_state, 0, sizeof desk_pc_state);
    desk_cap_rejects = 0u;
    desk_cap_opens = 0u;
    CHECK(test, helper_set_playbook(&state, HELPER_CHANNEL, "site_pb", 0xAA));
    for (uint32_t number = 1u; number <= 64u; number++) {
        due = helper_make_open(number, HELPER_CHANNEL, 1000 + (int64_t)number).due;
        desk_jobs_module.selectors[0].folds[6].fold(&state, &head, (const unsigned char *)&due);
    }
    CHECK_EQ_U64(test, state.pending_count, 64);
    for (uint32_t step = 0u; step < 64u; step++) desk_cap_tick();
    CHECK_EQ_U64(test, desk_cap_rejects, 64);
    CHECK_EQ_U64(test, state.pending_count, 0);
    valid = helper_make_open(65u, HELPER_CHANNEL, 2000);
    desk_pc_state.posts[0].used = 1u;
    memcpy(desk_pc_state.posts[0].post_id, valid.due.post_id, ASSIST_ID_BYTES);
    desk_pc_state.posts[0].revision = valid.due.revision;
    desk_pc_state.posts[0].has_approval = 1u;
    desk_pc_state.posts[0].approved_hash[0] = 0x55u;
    desk_jobs_module.selectors[0].folds[6].fold(&state, &head, (const unsigned char *)&valid.due);
    desk_cap_tick();
    CHECK_EQ_U64(test, desk_cap_opens, 1);
    CHECK_EQ_U64(test, desk_jobs_open_count(&state), 1);
}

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
            {"fold_rejects_corrupt_records_and_counts_unapplied", t_fold_rejects_corrupt_records_and_counts_unapplied},
            {"pending_hash_failures_release_slots_for_next_job",
             t_pending_hash_failures_release_slots_for_next_job})
