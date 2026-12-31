#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static manual_state test_state;
static manual_outcome test_outcome;
static manual_history_view test_history;
static posting_content_state manual_pc_state;
static unsigned char manual_cap_buf[1024];
static uint16_t manual_cap_kind;
static uint32_t manual_cap_len;
static uint32_t manual_cap_rejects;
static uint32_t manual_cap_opens;

static unsigned char *manual_cap_reserve(ev_out *evout, uint16_t kind, uint32_t len) {
    (void)evout;
    if (len > sizeof manual_cap_buf) return NULL;
    manual_cap_kind = kind;
    manual_cap_len = len;
    return manual_cap_buf;
}

static void manual_cap_commit(ev_out *evout) {
    ev_head head = {.kind = manual_cap_kind, .len = manual_cap_len, .seq = 1u};
    (void)evout;
    if (manual_cap_kind == ASSIST_REJECTED) {
        manual_cap_rejects += 1u;
    } else if (manual_cap_kind == ASSIST_MANUAL_OPENED) {
        manual_cap_opens += 1u;
        manual_module.selectors[0].folds[0].fold(&test_state, &head, manual_cap_buf);
    }
}

static void *manual_cap_scratch(ev_out *evout, uint32_t *bytes) {
    (void)evout;
    *bytes = sizeof test_outcome;
    return &test_outcome;
}

static const ev_out_ops manual_cap_out_ops = {.reserve = manual_cap_reserve, .commit = manual_cap_commit, .scratch = manual_cap_scratch};

static void manual_cap_tick(void) {
    clock_tick tick = {.at_s = 10u};
    ev_head head = {.kind = ASSIST_CLOCK_TICK, .len = sizeof tick, .seq = 1u};
    ev_view_read reads[2] = {{&manual_pc_state, sizeof manual_pc_state, 0}, {&test_state, sizeof test_state, 0}};
    ev_view view = {.reads = reads, .read_count = 2};
    ev_out evout = {.ops = &manual_cap_out_ops, .host = NULL};
    manual_module.handlers[1].handle(&view, &head, (const unsigned char *)&tick, &evout);
    manual_module.selectors[0].folds[5].fold(&test_state, &head, (const unsigned char *)&tick);
}

static void t_pending_hash_failures_release_slots_for_next_pack(ctest_t *test) {
    manual_open_req req;
    ev_head head = {.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, .len = sizeof req.due, .seq = 1u};
    manual_init(&test_state);
    memset(&manual_pc_state, 0, sizeof manual_pc_state);
    manual_cap_rejects = 0u;
    manual_cap_opens = 0u;
    for (uint8_t seed = 1u; seed <= 64u; seed++) {
        manual_fx_make_open_req(&req, seed, 6u, (int64_t)seed * 100);
        CHECK(test, manual_pub_key(req.due.post_id, req.due.revision, req.due.channel, req.due.pub_id));
        manual_module.selectors[0].folds[4].fold(&test_state, &head, (const unsigned char *)&req.due);
    }
    CHECK_EQ_U64(test, test_state.pending_count, 64);
    for (uint32_t step = 0u; step < 64u; step++) manual_cap_tick();
    CHECK_EQ_U64(test, manual_cap_rejects, 64);
    CHECK_EQ_U64(test, test_state.pending_count, 0);
    manual_fx_make_open_req(&req, 65u, 6u, 9900);
    CHECK(test, manual_pub_key(req.due.post_id, req.due.revision, req.due.channel, req.due.pub_id));
    manual_pc_state.posts[0].used = 1u;
    memcpy(manual_pc_state.posts[0].post_id, req.due.post_id, ASSIST_ID_BYTES);
    manual_pc_state.posts[0].revision = req.due.revision;
    manual_pc_state.posts[0].has_approval = 1u;
    manual_pc_state.posts[0].approved_hash[0] = 0x55u;
    manual_module.selectors[0].folds[4].fold(&test_state, &head, (const unsigned char *)&req.due);
    manual_cap_tick();
    CHECK_EQ_U64(test, manual_cap_opens, 1);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
}

static void open_one(uint8_t seed, uint8_t channel, int64_t due_utc, uint8_t pub_id[ASSIST_ID_BYTES]) {
    manual_fx_spec spec = {.seed = seed, .channel = channel, .due_utc = due_utc};
    (void)manual_fx_open_and_fold(&test_state, &spec, pub_id);
}

static void t_due_manual_opens_one_pack_one_alert_and_waits(ctest_t *test) {
    uint64_t seq = 0;
    manual_open_req req;
    assist_manual_opened opened;
    assist_manual_alerted alerted;
    editorial_pub_waits_person wait;
    manual_pack_summary summary;
    manual_init(&test_state);
    manual_fx_make_open_req(&req, 1, 6, 1700000000);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 1);
    CHECK_EQ_U64(test, test_outcome.emit_count, 3);
    CHECK_EQ_U64(test, test_outcome.emits[0].kind, 16390);
    CHECK_EQ_U64(test, test_outcome.emits[1].kind, 16393);
    CHECK_EQ_U64(test, test_outcome.emits[2].kind, 4107);
    memcpy(&opened, test_outcome.emits[0].payload, sizeof opened);
    memcpy(&alerted, test_outcome.emits[1].payload, sizeof alerted);
    memcpy(&wait, test_outcome.emits[2].payload, sizeof wait);
    CHECK_EQ_U64(test, wait.reason, 1);
    CHECK_EQ_U64(test, wait.channel, 6);
    CHECK_EQ_U64(test, alerted.channel, 6);
    CHECK_EQ_U64(test, memcmp(opened.pub_id, wait.pub_id, 16), 0);
    CHECK_EQ_U64(test, memcmp(opened.pub_id, alerted.pub_id, 16), 0);
    manual_fx_fold_outcome(&test_state, &test_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
    CHECK(test, manual_pack_of(&test_state, opened.pub_id, &summary));
    CHECK_EQ_U64(test, summary.alerted, 1);
    CHECK_EQ_U64(test, summary.state, 1);
}

static void t_second_due_opens_nothing_and_raises_nothing(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_open_req req;
    manual_init(&test_state);
    open_one(2, 6, 1700000000, pub_id);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
    manual_fx_make_open_req(&req, 2, 6, 1700000500);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 3);
    CHECK_EQ_U64(test, test_outcome.emit_count, 0);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 1);
}

static void t_open_rejects_non_manual_mode_and_bad_fields(ctest_t *test) {
    manual_open_req req;
    assist_rejected rejected;
    manual_init(&test_state);
    manual_fx_make_open_req(&req, 3, 6, 100);
    req.due.mode = EDITORIAL_MODE_API;
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 3);
    req.due.mode = EDITORIAL_MODE_MANUAL;
    req.due.channel = 17;
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 4);
    req.due.channel = 6;
    req.due.pub_id[0] = 0xAA;
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 11);
}

static void t_open_cap_refuses_sixty_fifth_pack(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_open_req req;
    assist_rejected rejected;
    manual_close_req close_req;
    uint64_t seq = 500;
    manual_init(&test_state);
    for (uint8_t seed = 1; seed <= 64; seed++) {
        open_one(seed, 6, (int64_t)seed * 100, pub_id);
    }
    CHECK_EQ_U64(test, manual_open_count(&test_state), 64);
    manual_fx_make_open_req(&req, 65, 6, 9900);
    CHECK(test, !manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.emit_count, 1);
    CHECK_EQ_U64(test, test_outcome.emits[0].kind, 16388);
    memcpy(&rejected, test_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 1);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 64);
    memset(&close_req, 0, sizeof close_req);
    memcpy(close_req.pub_id, pub_id, ASSIST_ID_BYTES);
    close_req.person = 7;
    close_req.close_reason = ASSIST_MANUAL_CLOSE_CANCELLED;
    CHECK(test, manual_close_unposted(&test_state, &close_req, &test_outcome));
    manual_fx_fold_outcome(&test_state, &test_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 63);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 1);
    manual_fx_fold_outcome(&test_state, &test_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&test_state), 64);
}

static void t_pack_stays_open_across_time_alone(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    manual_pack_summary summary;
    manual_open_req req;
    manual_init(&test_state);
    open_one(12, 6, 1700000000, pub_id);
    manual_fx_make_open_req(&req, 12, 6, 1900000000);
    CHECK(test, manual_open(&test_state, &req, &test_outcome));
    CHECK_EQ_U64(test, test_outcome.status, 3);
    CHECK_EQ_U64(test, test_outcome.emit_count, 0);
    CHECK(test, manual_pack_of(&test_state, pub_id, &summary));
    CHECK_EQ_U64(test, summary.state, 1);
    CHECK(test, !manual_history_of(&test_state, pub_id, &test_history));
}

static void t_limits_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MANUAL_OPEN_CAP, 64);
    CHECK_EQ_U64(test, MANUAL_HISTORY_CAP, 4096);
    CHECK_EQ_U64(test, MANUAL_IMAGE_BASE_MAX, 256);
    CHECK_EQ_U64(test, MANUAL_EMIT_MAX, 3);
    CHECK_EQ_U64(test, MANUAL_OPEN_PACK_BYTES, 96);
    CHECK_EQ_U64(test, MANUAL_HISTORY_RECORD_BYTES, 552);
    CHECK_EQ_U64(test, MANUAL_STATE_BYTES, 2270568);
    CHECK_EQ_U64(test, MANUAL_CHECK_MAX, 4);
}

CTEST_SUITE("manual_open",
            {"due_manual_opens_one_pack_one_alert_and_waits", t_due_manual_opens_one_pack_one_alert_and_waits},
            {"second_due_opens_nothing_and_raises_nothing", t_second_due_opens_nothing_and_raises_nothing},
            {"open_rejects_non_manual_mode_and_bad_fields", t_open_rejects_non_manual_mode_and_bad_fields},
            {"open_cap_refuses_sixty_fifth_pack", t_open_cap_refuses_sixty_fifth_pack},
            {"pack_stays_open_across_time_alone", t_pack_stays_open_across_time_alone},
            {"limits_and_sizes_pinned", t_limits_and_sizes_pinned},
            {"pending_hash_failures_release_slots_for_next_pack",
             t_pending_hash_failures_release_slots_for_next_pack})
