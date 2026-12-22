#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static desk_jobs_state desk_jobs_module_refusal_state;
static desk_jobs_state desk_jobs_module_refusal_saved;
static posting_content_state desk_jobs_module_refusal_content;
static desk_jobs_outcome desk_jobs_module_refusal_scratch;
static unsigned char desk_jobs_module_refusal_output[256];
static uint32_t desk_jobs_module_refusal_reserves;
static uint32_t desk_jobs_module_refusal_commits;
static uint16_t desk_jobs_module_refusal_kind;
static uint32_t desk_jobs_module_refusal_len;

static void desk_jobs_module_refusal_snapshot(void) {
    memcpy(&desk_jobs_module_refusal_saved, &desk_jobs_module_refusal_state,
           sizeof desk_jobs_module_refusal_state);
}

static unsigned char *desk_jobs_module_refusal_reserve(ev_out *output, uint16_t kind, uint32_t len) {
    (void)output;
    desk_jobs_module_refusal_reserves += 1;
    desk_jobs_module_refusal_kind = kind;
    desk_jobs_module_refusal_len = len;
    if (len > sizeof desk_jobs_module_refusal_output) return NULL;
    return desk_jobs_module_refusal_output;
}

static void desk_jobs_module_refusal_commit(ev_out *output) {
    (void)output;
    desk_jobs_module_refusal_commits += 1;
}

static void *desk_jobs_module_refusal_scratch_bytes(ev_out *output, uint32_t *bytes) {
    (void)output;
    *bytes = sizeof desk_jobs_module_refusal_scratch;
    return &desk_jobs_module_refusal_scratch;
}

static void desk_jobs_module_refusal_clear_output(void) {
    desk_jobs_module_refusal_reserves = 0;
    desk_jobs_module_refusal_commits = 0;
    desk_jobs_module_refusal_kind = 0;
    desk_jobs_module_refusal_len = 0;
    memset(desk_jobs_module_refusal_output, 0x5A, sizeof desk_jobs_module_refusal_output);
}

static void desk_jobs_module_refusal_queue_due(const editorial_pub_due *event) {
    unsigned char payload[sizeof *event];
    ev_head head;
    memcpy(payload, event, sizeof *event);
    memset(&head, 0, sizeof head);
    head.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0;
    head.len = sizeof *event;
    head.seq = 1;
    desk_jobs_module.selectors[0].folds[6].fold(&desk_jobs_module_refusal_state, &head, payload);
}

static void desk_jobs_module_refusal_tick(void) {
    clock_tick tick = {.at_s = 10};
    unsigned char payload[sizeof tick];
    ev_head head = {.kind = ASSIST_CLOCK_TICK, .len = sizeof tick, .seq = 1};
    ev_view_read reads[2] = {
        {&desk_jobs_module_refusal_content, sizeof desk_jobs_module_refusal_content, 0},
        {&desk_jobs_module_refusal_state, sizeof desk_jobs_module_refusal_state, 0},
    };
    ev_view view = {.reads = reads, .read_count = 2};
    ev_out output = {.reserve = desk_jobs_module_refusal_reserve,
                     .commit = desk_jobs_module_refusal_commit,
                     .scratch = desk_jobs_module_refusal_scratch_bytes,
                     .host = NULL};
    memcpy(payload, &tick, sizeof tick);
    desk_jobs_module.handlers[1].handle(&view, &head, payload, &output);
}

static void desk_jobs_module_refusal_expect_rejected(ctest_t *test, uint8_t reason,
                                                     const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    assist_rejected rejected;
    CHECK_EQ_U64(test, desk_jobs_module_refusal_reserves, 1);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_commits, 1);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_kind, ASSIST_REJECTED);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_len, 24);
    memcpy(&rejected, desk_jobs_module_refusal_output, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, reason);
    CHECK_EQ_MEM(test, rejected.subject, 16, pub_id, 16);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_output[24], 0x5A);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_output[255], 0x5A);
}

static void t_desk_jobs_module_refusal_pub_due_ignores_non_desk(ctest_t *test) {
    editorial_pub_due event = helper_make_open(1, HELPER_CHANNEL, 1000).due;
    unsigned char payload[sizeof event];
    ev_head head = {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, .len = sizeof event, .seq = 1};
    ev_view_read reads[2] = {
        {&desk_jobs_module_refusal_content, sizeof desk_jobs_module_refusal_content, 0},
        {&desk_jobs_module_refusal_state, sizeof desk_jobs_module_refusal_state, 0},
    };
    ev_view view = {.reads = reads, .read_count = 2};
    ev_out output = {.reserve = desk_jobs_module_refusal_reserve,
                     .commit = desk_jobs_module_refusal_commit,
                     .scratch = desk_jobs_module_refusal_scratch_bytes,
                     .host = NULL};
    event.mode = EDITORIAL_MODE_API;
    memcpy(payload, &event, sizeof event);
    desk_jobs_init(&desk_jobs_module_refusal_state);
    desk_jobs_module_refusal_clear_output();
    desk_jobs_module_refusal_snapshot();
    desk_jobs_module.handlers[0].handle(&view, &head, payload, &output);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_reserves, 0);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_commits, 0);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_state.pending_count, 0);
    CHECK(test, memcmp(&desk_jobs_module_refusal_state, &desk_jobs_module_refusal_saved,
                       sizeof desk_jobs_module_refusal_state) == 0);
}

static void t_desk_jobs_module_refusal_tick_missing_hash(ctest_t *test) {
    editorial_pub_due event = helper_make_open(65, HELPER_CHANNEL, 2000).due;
    desk_jobs_init(&desk_jobs_module_refusal_state);
    memset(&desk_jobs_module_refusal_content, 0, sizeof desk_jobs_module_refusal_content);
    CHECK(test, helper_set_playbook(&desk_jobs_module_refusal_state, HELPER_CHANNEL, "site_pb", 0xAA));
    desk_jobs_module_refusal_queue_due(&event);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_state.pending_count, 1);
    desk_jobs_module_refusal_clear_output();
    desk_jobs_module_refusal_snapshot();
    desk_jobs_module_refusal_tick();
    desk_jobs_module_refusal_expect_rejected(test, 6, event.pub_id);
    CHECK(test, memcmp(&desk_jobs_module_refusal_state, &desk_jobs_module_refusal_saved,
                       sizeof desk_jobs_module_refusal_state) == 0);
}

static void t_desk_jobs_module_refusal_tick_existing_pub_bad_state(ctest_t *test) {
    desk_open_req open_request = helper_make_open(1, HELPER_CHANNEL, 1000);
    helper_job_spec spec = {.number = 1, .channel = HELPER_CHANNEL, .due_utc = 1000};
    uint8_t job_id[ASSIST_ID_BYTES];
    desk_jobs_init(&desk_jobs_module_refusal_state);
    memset(&desk_jobs_module_refusal_content, 0, sizeof desk_jobs_module_refusal_content);
    CHECK(test, helper_set_playbook(&desk_jobs_module_refusal_state, HELPER_CHANNEL, "site_pb", 0xAA));
    CHECK(test, helper_open_job(&desk_jobs_module_refusal_state, spec, job_id));
    desk_jobs_module_refusal_state.pending_due[0] = open_request.due;
    desk_jobs_module_refusal_state.pending_used[0] = 1;
    desk_jobs_module_refusal_state.pending_count = 1;
    desk_jobs_module_refusal_content.posts[0].used = 1;
    memcpy(desk_jobs_module_refusal_content.posts[0].post_id, open_request.due.post_id,
           EDITORIAL_ID_BYTES);
    desk_jobs_module_refusal_content.posts[0].revision = open_request.due.revision;
    desk_jobs_module_refusal_content.posts[0].has_approval = 1;
    desk_jobs_module_refusal_content.posts[0].approved_hash[0] = 0x55;
    desk_jobs_module_refusal_clear_output();
    desk_jobs_module_refusal_snapshot();
    desk_jobs_module_refusal_tick();
    desk_jobs_module_refusal_expect_rejected(test, 12, open_request.due.pub_id);
    CHECK(test, memcmp(&desk_jobs_module_refusal_state, &desk_jobs_module_refusal_saved,
                       sizeof desk_jobs_module_refusal_state) == 0);
}

static void t_desk_jobs_module_refusal_pub_due_missing_state(ctest_t *test) {
    editorial_pub_due event = helper_make_open(1, HELPER_CHANNEL, 1000).due;
    unsigned char payload[sizeof event];
    ev_head head = {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, .len = sizeof event, .seq = 1};
    ev_view view;
    ev_out output = {.reserve = desk_jobs_module_refusal_reserve,
                     .commit = desk_jobs_module_refusal_commit,
                     .scratch = desk_jobs_module_refusal_scratch_bytes,
                     .host = NULL};
    memset(&view, 0, sizeof view);
    memcpy(payload, &event, sizeof event);
    desk_jobs_init(&desk_jobs_module_refusal_state);
    desk_jobs_module_refusal_clear_output();
    desk_jobs_module_refusal_snapshot();
    desk_jobs_module.handlers[0].handle(&view, &head, payload, &output);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_reserves, 0);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_commits, 0);
    CHECK(test, memcmp(&desk_jobs_module_refusal_state, &desk_jobs_module_refusal_saved,
                       sizeof desk_jobs_module_refusal_state) == 0);
}

static void t_desk_jobs_module_refusal_tick_missing_state(ctest_t *test) {
    clock_tick tick = {.at_s = 10};
    unsigned char payload[sizeof tick];
    ev_head head = {.kind = ASSIST_CLOCK_TICK, .len = sizeof tick, .seq = 1};
    ev_view view;
    ev_out output = {.reserve = desk_jobs_module_refusal_reserve,
                     .commit = desk_jobs_module_refusal_commit,
                     .scratch = desk_jobs_module_refusal_scratch_bytes,
                     .host = NULL};
    memset(&view, 0, sizeof view);
    memcpy(payload, &tick, sizeof tick);
    desk_jobs_init(&desk_jobs_module_refusal_state);
    desk_jobs_module_refusal_clear_output();
    desk_jobs_module_refusal_snapshot();
    desk_jobs_module.handlers[1].handle(&view, &head, payload, &output);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_reserves, 0);
    CHECK_EQ_U64(test, desk_jobs_module_refusal_commits, 0);
    CHECK(test, memcmp(&desk_jobs_module_refusal_state, &desk_jobs_module_refusal_saved,
                       sizeof desk_jobs_module_refusal_state) == 0);
}

CTEST_SUITE("desk_jobs_module_refusal",
            {"pub_due_ignores_non_desk", t_desk_jobs_module_refusal_pub_due_ignores_non_desk},
            {"pub_due_missing_state", t_desk_jobs_module_refusal_pub_due_missing_state},
            {"tick_missing_state", t_desk_jobs_module_refusal_tick_missing_state},
            {"tick_missing_hash", t_desk_jobs_module_refusal_tick_missing_hash},
            {"tick_existing_pub_bad_state",
             t_desk_jobs_module_refusal_tick_existing_pub_bad_state})
