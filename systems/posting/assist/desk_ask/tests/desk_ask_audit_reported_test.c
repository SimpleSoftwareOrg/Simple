#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_state desk_ask_audit_reported_state;
static desk_ask_state desk_ask_audit_reported_saved;
static unsigned char desk_ask_audit_reported_payload[ASSIST_JOB_REPORTED_BYTES + ASSIST_REPORT_TAIL_MAX + 16u];

static assist_job_reported desk_ask_audit_reported_base(void) {
    assist_job_reported item = {.lease_seq = 1u, .worker_id = 77u, .channel = 7u,
                                .result = ASSIST_RESULT_FAILED, .stop_reason = ASSIST_STOP_NONE};
    desk_ask_bench_id(item.job_id, 0x11u, 1u);
    desk_ask_bench_id(item.pub_id, 0x22u, 1u);
    return item;
}

static bool desk_ask_audit_reported_unapplied_bumped(void) {
    uint32_t before = desk_ask_audit_reported_saved.unapplied;
    uint32_t after = desk_ask_audit_reported_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_ask_audit_reported_state.unapplied = before;
    same = memcmp(&desk_ask_audit_reported_saved, &desk_ask_audit_reported_state,
                  sizeof desk_ask_audit_reported_state) == 0;
    desk_ask_audit_reported_state.unapplied = after;
    return same;
}

static void desk_ask_audit_reported_expect(ctest_t *test, const assist_job_reported *item,
                                           uint32_t tail_len) {
    ev_head head = {.kind = ASSIST_JOB_REPORTED, .len = ASSIST_JOB_REPORTED_BYTES + tail_len, .seq = 1u};
    bool result;
    desk_ask_init(&desk_ask_audit_reported_state);
    memset(desk_ask_audit_reported_payload, 0, sizeof desk_ask_audit_reported_payload);
    memcpy(desk_ask_audit_reported_payload, item, sizeof *item);
    memcpy(&desk_ask_audit_reported_saved, &desk_ask_audit_reported_state,
           sizeof desk_ask_audit_reported_state);
    result = desk_ask_fold(&desk_ask_audit_reported_state, &head, desk_ask_audit_reported_payload);
    CHECK(test, result);
    CHECK(test, desk_ask_audit_reported_unapplied_bumped());
}

static void t_desk_ask_audit_reported_lease_seq_zero(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.lease_seq = 0u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_worker_zero(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.worker_id = 0u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_channel_zero(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.channel = 0u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_channel_seventeen(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.channel = 17u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_result_zero(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.result = 0u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_result_five(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.result = 5u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_submitted_two(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.submitted = 2u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_evidence_count_nine(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.evidence_count = 9u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_stopped_stop_zero(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.result = ASSIST_RESULT_STOPPED;
    item.stop_reason = ASSIST_STOP_NONE;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_non_stopped_stop_one(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.stop_reason = ASSIST_STOP_PLAYBOOK;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_non_live_url(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.url_bytes = 1u;
    desk_ask_audit_reported_expect(test, &item, 1u);
}

static void t_desk_ask_audit_reported_reserved_nonzero(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.reserved[0] = 1u;
    desk_ask_audit_reported_expect(test, &item, 0u);
}

static void t_desk_ask_audit_reported_evidence_bytes_mismatch(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.evidence_count = 1u;
    item.evidence_bytes = 0u;
    desk_ask_audit_reported_expect(test, &item, ASSIST_HASH_BYTES);
}

static void t_desk_ask_audit_reported_url_513(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.result = ASSIST_RESULT_LIVE;
    item.url_bytes = 513u;
    desk_ask_audit_reported_expect(test, &item, 513u);
}

static void t_desk_ask_audit_reported_tail_len_mismatch(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    desk_ask_audit_reported_expect(test, &item, 1u);
}

static void desk_ask_audit_reported_accept(ctest_t *test, const assist_job_reported *item) {
    ev_head head = {.kind = ASSIST_JOB_REPORTED, .len = ASSIST_JOB_REPORTED_BYTES, .seq = 1u};
    desk_ask_init(&desk_ask_audit_reported_state);
    memset(desk_ask_audit_reported_payload, 0, sizeof desk_ask_audit_reported_payload);
    memcpy(desk_ask_audit_reported_payload, item, sizeof *item);
    CHECK(test, desk_ask_fold(&desk_ask_audit_reported_state, &head,
                              desk_ask_audit_reported_payload));
    CHECK_EQ_U64(test, desk_ask_audit_reported_state.unapplied, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_reported_state.history[0].state, DESK_ASK_HIST_REPORTED);
    CHECK_EQ_U64(test, desk_ask_audit_reported_state.history[0].lease_seq, item->lease_seq);
    CHECK_EQ_MEM(test, desk_ask_audit_reported_state.history[0].job_id, ASSIST_ID_BYTES,
                 item->job_id, ASSIST_ID_BYTES);
}

static void t_desk_ask_audit_reported_seq_over_int64_accepted(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    item.lease_seq = (uint64_t)INT64_MAX + 1u;
    desk_ask_audit_reported_accept(test, &item);
}

static void t_desk_ask_audit_reported_job_zero_accepted(ctest_t *test) {
    assist_job_reported item = desk_ask_audit_reported_base();
    memset(item.job_id, 0, sizeof item.job_id);
    desk_ask_audit_reported_accept(test, &item);
}

CTEST_SUITE("desk_ask_audit_reported",
            {"reported_lease_seq_zero", t_desk_ask_audit_reported_lease_seq_zero},
            {"reported_worker_zero", t_desk_ask_audit_reported_worker_zero},
            {"reported_channel_zero", t_desk_ask_audit_reported_channel_zero},
            {"reported_channel_seventeen", t_desk_ask_audit_reported_channel_seventeen},
            {"reported_result_zero", t_desk_ask_audit_reported_result_zero},
            {"reported_result_five", t_desk_ask_audit_reported_result_five},
            {"reported_submitted_two", t_desk_ask_audit_reported_submitted_two},
            {"reported_evidence_count_nine", t_desk_ask_audit_reported_evidence_count_nine},
            {"reported_stopped_stop_zero", t_desk_ask_audit_reported_stopped_stop_zero},
            {"reported_non_stopped_stop_one", t_desk_ask_audit_reported_non_stopped_stop_one},
            {"reported_non_live_url", t_desk_ask_audit_reported_non_live_url},
            {"reported_reserved_nonzero", t_desk_ask_audit_reported_reserved_nonzero},
            {"reported_evidence_bytes_mismatch", t_desk_ask_audit_reported_evidence_bytes_mismatch},
            {"reported_url_513", t_desk_ask_audit_reported_url_513},
            {"reported_tail_len_mismatch", t_desk_ask_audit_reported_tail_len_mismatch},
            {"reported_seq_over_int64_accepted", t_desk_ask_audit_reported_seq_over_int64_accepted},
            {"reported_job_zero_accepted", t_desk_ask_audit_reported_job_zero_accepted})
