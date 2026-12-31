#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static manual_fx_state_box manual_refusal_on_state;
static posting_content_state manual_refusal_on_content;
static manual_outcome manual_refusal_on_scratch;
static unsigned char manual_refusal_on_cap_buf[1040];
static uint16_t manual_refusal_on_cap_kind;
static uint32_t manual_refusal_on_cap_len;
static uint32_t manual_refusal_on_cap_count;

static unsigned char *manual_refusal_on_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (len > sizeof manual_refusal_on_cap_buf) return NULL;
    manual_refusal_on_cap_kind = kind;
    manual_refusal_on_cap_len = len;
    manual_refusal_on_cap_count += 1u;
    return manual_refusal_on_cap_buf;
}

static void manual_refusal_on_commit(ev_out *out) {
    (void)out;
}

static void *manual_refusal_on_scratch_get(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof manual_refusal_on_scratch;
    return &manual_refusal_on_scratch;
}

static editorial_pub_due manual_refusal_on_make_due(uint8_t pub_seed, uint8_t post_seed, uint8_t mode) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    manual_fx_fill_id(due.pub_id, pub_seed);
    manual_fx_fill_id(due.post_id, post_seed);
    due.due_utc = 1700000000;
    due.revision = 1;
    due.attempt = 0;
    due.channel = 6;
    due.mode = mode;
    return due;
}

static void manual_refusal_on_queue(manual_fx_state_box *box, const editorial_pub_due *due) {
    unsigned char payload[sizeof(editorial_pub_due)];
    ev_head head = {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, .len = sizeof(editorial_pub_due), .seq = 1};
    memcpy(payload, due, sizeof payload);
    manual_module.selectors[0].folds[4].fold(&box->value, &head, payload);
}

static const ev_out_ops manual_refusal_on_out_ops = {
    .reserve = manual_refusal_on_reserve,
    .commit = manual_refusal_on_commit,
    .scratch = manual_refusal_on_scratch_get,
};

static void manual_refusal_on_run_tick(manual_fx_state_box *box, posting_content_state *content) {
    unsigned char payload[sizeof(clock_tick)];
    clock_tick tick = {.at_s = 10};
    ev_head head = {.kind = ASSIST_CLOCK_TICK, .len = sizeof tick, .seq = 1};
    ev_view_read reads[2] = {{content, sizeof *content, 0}, {&box->value, sizeof box->value, 0}};
    ev_view view = {.reads = reads, .read_count = 2};
    ev_out out = {.ops = &manual_refusal_on_out_ops, .host = NULL};
    memset(manual_refusal_on_cap_buf, 0x5A, sizeof manual_refusal_on_cap_buf);
    manual_refusal_on_cap_kind = 0;
    manual_refusal_on_cap_len = 0;
    manual_refusal_on_cap_count = 0;
    memcpy(payload, &tick, sizeof payload);
    manual_module.handlers[1].handle(&view, &head, payload, &out);
}

static void manual_refusal_on_check_rejected(ctest_t *test, uint8_t reason, const uint8_t *subject) {
    assist_rejected rejected;
    CHECK_EQ_U64(test, manual_refusal_on_cap_count, 1);
    CHECK_EQ_U64(test, manual_refusal_on_cap_kind, ASSIST_REJECTED);
    CHECK_EQ_U64(test, manual_refusal_on_cap_len, sizeof rejected);
    memcpy(&rejected, manual_refusal_on_cap_buf, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, reason);
    CHECK_EQ_MEM(test, rejected.subject, ASSIST_ID_BYTES, subject, ASSIST_ID_BYTES);
    CHECK(test, memchr(manual_refusal_on_cap_buf + manual_refusal_on_cap_len, 0x5A,
                       sizeof manual_refusal_on_cap_buf - manual_refusal_on_cap_len) ==
               manual_refusal_on_cap_buf + manual_refusal_on_cap_len);
}

static void t_pub_due_fold_refuses_when_pending_full(ctest_t *test) {
    editorial_pub_due due;
    manual_fx_state_begin(&manual_refusal_on_state);
    for (uint8_t seed = 1; seed <= 64; seed++) {
        due = manual_refusal_on_make_due(seed, seed, EDITORIAL_MODE_MANUAL);
        manual_refusal_on_queue(&manual_refusal_on_state, &due);
    }
    CHECK_EQ_U64(test, manual_refusal_on_state.value.pending_count, 64);
    manual_fx_state_mark(&manual_refusal_on_state);
    due = manual_refusal_on_make_due(65, 65, EDITORIAL_MODE_MANUAL);
    manual_refusal_on_queue(&manual_refusal_on_state, &due);
    CHECK(test, manual_fx_state_guard_unapplied(&manual_refusal_on_state, 1));
    CHECK_EQ_U64(test, manual_refusal_on_state.value.pending_count, 64);
}

static void t_clock_tick_rejects_pending_due_when_hash_missing(ctest_t *test) {
    editorial_pub_due due;
    uint8_t subject[ASSIST_ID_BYTES];
    manual_fx_state_begin(&manual_refusal_on_state);
    memset(&manual_refusal_on_content, 0, sizeof manual_refusal_on_content);
    due = manual_refusal_on_make_due(71, 72, EDITORIAL_MODE_MANUAL);
    memcpy(subject, due.pub_id, ASSIST_ID_BYTES);
    manual_refusal_on_queue(&manual_refusal_on_state, &due);
    manual_fx_state_mark(&manual_refusal_on_state);
    manual_refusal_on_run_tick(&manual_refusal_on_state, &manual_refusal_on_content);
    manual_refusal_on_check_rejected(test, ASSIST_REJECTED_NOT_FOUND, subject);
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_on_state));
}

static void t_clock_tick_rejects_pending_due_when_manual_open_ignores(ctest_t *test) {
    manual_fx_spec spec = {.seed = 73, .channel = 6, .due_utc = 1700000000};
    editorial_pub_due due;
    uint8_t subject[ASSIST_ID_BYTES];
    manual_fx_state_begin(&manual_refusal_on_state);
    memset(&manual_refusal_on_content, 0, sizeof manual_refusal_on_content);
    CHECK(test, manual_fx_open_and_fold(&manual_refusal_on_state.value, &spec, subject));
    manual_fx_fill_id(manual_refusal_on_content.posts[0].post_id, 73);
    manual_refusal_on_content.posts[0].used = 1;
    manual_refusal_on_content.posts[0].revision = 1;
    manual_refusal_on_content.posts[0].has_approval = 1;
    manual_refusal_on_content.posts[0].approved_hash[0] = 0x55;
    due = manual_refusal_on_make_due(0, 73, EDITORIAL_MODE_MANUAL);
    memcpy(due.pub_id, subject, ASSIST_ID_BYTES);
    manual_refusal_on_state.value.pending_due[0] = due;
    manual_refusal_on_state.value.pending_used[0] = 1;
    manual_refusal_on_state.value.pending_count = 1;
    manual_fx_state_mark(&manual_refusal_on_state);
    manual_refusal_on_run_tick(&manual_refusal_on_state, &manual_refusal_on_content);
    manual_refusal_on_check_rejected(test, ASSIST_REJECTED_BAD_STATE, subject);
    CHECK(test, manual_fx_state_guard_same(&manual_refusal_on_state));
}

CTEST_SUITE("manual_refusal_on",
            {"pub_due_fold_refuses_when_pending_full", t_pub_due_fold_refuses_when_pending_full},
            {"clock_tick_rejects_pending_due_when_hash_missing",
             t_clock_tick_rejects_pending_due_when_hash_missing},
            {"clock_tick_rejects_pending_due_when_manual_open_ignores",
             t_clock_tick_rejects_pending_due_when_manual_open_ignores})
