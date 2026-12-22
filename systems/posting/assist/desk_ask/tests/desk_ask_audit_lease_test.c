#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_state desk_ask_audit_lease_state;
static desk_ask_state desk_ask_audit_lease_saved;

static assist_job_claimed desk_ask_audit_lease_claimed_base(void) {
    assist_job_claimed item = {.lease_seq = 1u, .lease_end_utc = 1800000900, .worker_id = 77u};
    desk_ask_bench_id(item.job_id, 0x11u, 1u);
    return item;
}

static assist_lease_renewed desk_ask_audit_lease_renewed_base(void) {
    assist_lease_renewed item = {.lease_seq = 1u, .lease_end_utc = 1800000950, .worker_id = 77u};
    desk_ask_bench_id(item.job_id, 0x11u, 1u);
    return item;
}

static assist_lease_expired desk_ask_audit_lease_expired_base(void) {
    assist_lease_expired item = {.lease_seq = 1u, .worker_id = 77u, .channel = 7u};
    desk_ask_bench_id(item.job_id, 0x11u, 1u);
    desk_ask_bench_id(item.pub_id, 0x22u, 1u);
    return item;
}

static uint32_t desk_ask_audit_lease_event_len(uint16_t kind) {
    if (kind == ASSIST_JOB_CLAIMED) return ASSIST_JOB_CLAIMED_BYTES;
    if (kind == ASSIST_LEASE_RENEWED) return ASSIST_LEASE_RENEWED_BYTES;
    return ASSIST_LEASE_EXPIRED_BYTES;
}

static void desk_ask_audit_lease_reset(bool seeded) {
    desk_ask_init(&desk_ask_audit_lease_state);
    if (seeded) {
        assist_job_claimed item = desk_ask_audit_lease_claimed_base();
        ev_head head = {.kind = ASSIST_JOB_CLAIMED, .len = sizeof item, .seq = 1u};
        (void)desk_ask_fold(&desk_ask_audit_lease_state, &head, &item);
    }
    memcpy(&desk_ask_audit_lease_saved, &desk_ask_audit_lease_state,
           sizeof desk_ask_audit_lease_state);
}

static bool desk_ask_audit_lease_unapplied_bumped(void) {
    uint32_t before = desk_ask_audit_lease_saved.unapplied;
    uint32_t after = desk_ask_audit_lease_state.unapplied;
    bool same;
    if (after != before + 1u) return false;
    desk_ask_audit_lease_state.unapplied = before;
    same = memcmp(&desk_ask_audit_lease_saved, &desk_ask_audit_lease_state,
                  sizeof desk_ask_audit_lease_state) == 0;
    desk_ask_audit_lease_state.unapplied = after;
    return same;
}

static void desk_ask_audit_lease_expect(ctest_t *test, uint16_t kind,
                                        const void *payload, bool seeded) {
    ev_head head = {.kind = kind, .len = desk_ask_audit_lease_event_len(kind), .seq = 2u};
    bool result;
    desk_ask_audit_lease_reset(seeded);
    result = desk_ask_fold(&desk_ask_audit_lease_state, &head, payload);
    CHECK(test, result);
    CHECK(test, desk_ask_audit_lease_unapplied_bumped());
}

static void t_desk_ask_audit_lease_claimed_seq_zero(ctest_t *test) {
    assist_job_claimed item = desk_ask_audit_lease_claimed_base();
    item.lease_seq = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_JOB_CLAIMED, &item, false);
}

static void t_desk_ask_audit_lease_claimed_seq_over_int64(ctest_t *test) {
    assist_job_claimed item = desk_ask_audit_lease_claimed_base();
    item.lease_seq = (uint64_t)INT64_MAX + 1u;
    desk_ask_audit_lease_expect(test, ASSIST_JOB_CLAIMED, &item, false);
}

static void t_desk_ask_audit_lease_claimed_worker_zero(ctest_t *test) {
    assist_job_claimed item = desk_ask_audit_lease_claimed_base();
    item.worker_id = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_JOB_CLAIMED, &item, false);
}

static void t_desk_ask_audit_lease_claimed_job_zero(ctest_t *test) {
    assist_job_claimed item = desk_ask_audit_lease_claimed_base();
    memset(item.job_id, 0, sizeof item.job_id);
    desk_ask_audit_lease_expect(test, ASSIST_JOB_CLAIMED, &item, false);
}

static void t_desk_ask_audit_lease_claimed_reserved_nonzero(ctest_t *test) {
    assist_job_claimed item = desk_ask_audit_lease_claimed_base();
    item.reserved[0] = 1u;
    desk_ask_audit_lease_expect(test, ASSIST_JOB_CLAIMED, &item, false);
}

static void t_desk_ask_audit_lease_claimed_duplicate_job(ctest_t *test) {
    assist_job_claimed item = desk_ask_audit_lease_claimed_base();
    desk_ask_audit_lease_expect(test, ASSIST_JOB_CLAIMED, &item, true);
}

static void t_desk_ask_audit_lease_claimed_capacity_65(ctest_t *test) {
    assist_job_claimed item;
    ev_head head;
    uint32_t idx;
    desk_ask_init(&desk_ask_audit_lease_state);
    for (idx = 0u; idx < DESK_ASK_LEASES_CAP; idx++) {
        item = desk_ask_audit_lease_claimed_base();
        item.lease_seq = (uint64_t)idx + 1u;
        desk_ask_bench_id(item.job_id, 0x11u, idx + 1u);
        head = (ev_head){.kind = ASSIST_JOB_CLAIMED, .len = sizeof item, .seq = idx + 1u};
        CHECK(test, desk_ask_fold(&desk_ask_audit_lease_state, &head, &item));
    }
    CHECK_EQ_U64(test, desk_ask_active_lease_count(&desk_ask_audit_lease_state), 64u);
    CHECK_EQ_U64(test, desk_ask_audit_lease_state.unapplied, 0u);
    memcpy(&desk_ask_audit_lease_saved, &desk_ask_audit_lease_state,
           sizeof desk_ask_audit_lease_state);
    item = desk_ask_audit_lease_claimed_base();
    item.lease_seq = 65u;
    desk_ask_bench_id(item.job_id, 0x11u, 65u);
    head = (ev_head){.kind = ASSIST_JOB_CLAIMED, .len = sizeof item, .seq = 65u};
    CHECK(test, desk_ask_fold(&desk_ask_audit_lease_state, &head, &item));
    CHECK(test, desk_ask_audit_lease_unapplied_bumped());
    CHECK_EQ_U64(test, desk_ask_active_lease_count(&desk_ask_audit_lease_state), 64u);
}

static void t_desk_ask_audit_lease_renewed_seq_zero(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.lease_seq = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_seq_over_int64(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.lease_seq = (uint64_t)INT64_MAX + 1u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_worker_zero(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.worker_id = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_reserved_nonzero(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.reserved[0] = 1u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_no_slot(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    desk_ask_bench_id(item.job_id, 0x11u, 2u);
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_seq_mismatch(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.lease_seq = 2u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_worker_mismatch(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.worker_id = 88u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_renewed_backward_end(ctest_t *test) {
    assist_lease_renewed item = desk_ask_audit_lease_renewed_base();
    item.lease_end_utc = 1800000800;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_RENEWED, &item, true);
}

static void t_desk_ask_audit_lease_expired_seq_zero(ctest_t *test) {
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    item.lease_seq = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_EXPIRED, &item, false);
}

static void t_desk_ask_audit_lease_expired_worker_zero(ctest_t *test) {
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    item.worker_id = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_EXPIRED, &item, false);
}

static void t_desk_ask_audit_lease_expired_channel_zero(ctest_t *test) {
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    item.channel = 0u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_EXPIRED, &item, false);
}

static void t_desk_ask_audit_lease_expired_channel_seventeen(ctest_t *test) {
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    item.channel = 17u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_EXPIRED, &item, false);
}

static void t_desk_ask_audit_lease_expired_reserved_nonzero(ctest_t *test) {
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    item.reserved[0] = 1u;
    desk_ask_audit_lease_expect(test, ASSIST_LEASE_EXPIRED, &item, false);
}

static void t_desk_ask_audit_lease_expired_seq_over_int64_accepted(ctest_t *test) {
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    ev_head head = {.kind = ASSIST_LEASE_EXPIRED, .len = sizeof item, .seq = 1u};
    item.lease_seq = (uint64_t)INT64_MAX + 1u;
    desk_ask_init(&desk_ask_audit_lease_state);
    CHECK(test, desk_ask_fold(&desk_ask_audit_lease_state, &head, &item));
    CHECK_EQ_U64(test, desk_ask_audit_lease_state.unapplied, 0u);
    CHECK_EQ_U64(test, desk_ask_audit_lease_state.history[0].lease_seq, item.lease_seq);
}

static void t_desk_ask_audit_lease_expired_job_zero_accepted(ctest_t *test) {
    static const uint8_t zero_id[ASSIST_ID_BYTES] = {0};
    assist_lease_expired item = desk_ask_audit_lease_expired_base();
    ev_head head = {.kind = ASSIST_LEASE_EXPIRED, .len = sizeof item, .seq = 1u};
    memset(item.job_id, 0, sizeof item.job_id);
    desk_ask_init(&desk_ask_audit_lease_state);
    CHECK(test, desk_ask_fold(&desk_ask_audit_lease_state, &head, &item));
    CHECK_EQ_U64(test, desk_ask_audit_lease_state.unapplied, 0u);
    CHECK_EQ_MEM(test, desk_ask_audit_lease_state.history[0].job_id, ASSIST_ID_BYTES,
                 zero_id, ASSIST_ID_BYTES);
}

CTEST_SUITE("desk_ask_audit_lease",
            {"lease_claimed_seq_zero", t_desk_ask_audit_lease_claimed_seq_zero},
            {"lease_claimed_seq_over_int64", t_desk_ask_audit_lease_claimed_seq_over_int64},
            {"lease_claimed_worker_zero", t_desk_ask_audit_lease_claimed_worker_zero},
            {"lease_claimed_job_zero", t_desk_ask_audit_lease_claimed_job_zero},
            {"lease_claimed_reserved_nonzero", t_desk_ask_audit_lease_claimed_reserved_nonzero},
            {"lease_claimed_duplicate_job", t_desk_ask_audit_lease_claimed_duplicate_job},
            {"lease_claimed_capacity_65", t_desk_ask_audit_lease_claimed_capacity_65},
            {"lease_renewed_seq_zero", t_desk_ask_audit_lease_renewed_seq_zero},
            {"lease_renewed_seq_over_int64", t_desk_ask_audit_lease_renewed_seq_over_int64},
            {"lease_renewed_worker_zero", t_desk_ask_audit_lease_renewed_worker_zero},
            {"lease_renewed_reserved_nonzero", t_desk_ask_audit_lease_renewed_reserved_nonzero},
            {"lease_renewed_no_slot", t_desk_ask_audit_lease_renewed_no_slot},
            {"lease_renewed_seq_mismatch", t_desk_ask_audit_lease_renewed_seq_mismatch},
            {"lease_renewed_worker_mismatch", t_desk_ask_audit_lease_renewed_worker_mismatch},
            {"lease_renewed_backward_end", t_desk_ask_audit_lease_renewed_backward_end},
            {"lease_expired_seq_zero", t_desk_ask_audit_lease_expired_seq_zero},
            {"lease_expired_worker_zero", t_desk_ask_audit_lease_expired_worker_zero},
            {"lease_expired_channel_zero", t_desk_ask_audit_lease_expired_channel_zero},
            {"lease_expired_channel_seventeen", t_desk_ask_audit_lease_expired_channel_seventeen},
            {"lease_expired_reserved_nonzero", t_desk_ask_audit_lease_expired_reserved_nonzero},
            {"lease_expired_seq_over_int64_accepted",
             t_desk_ask_audit_lease_expired_seq_over_int64_accepted},
            {"lease_expired_job_zero_accepted", t_desk_ask_audit_lease_expired_job_zero_accepted})
