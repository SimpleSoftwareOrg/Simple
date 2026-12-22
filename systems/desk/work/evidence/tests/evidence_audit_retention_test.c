#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state evidence_audit_retention_saved;

static void evidence_audit_retention_snapshot(void) {
    memcpy(&evidence_audit_retention_saved, evidence_bench_state(), sizeof evidence_audit_retention_saved);
}

static void evidence_audit_retention_expect_same(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_bench_outputs(), 0);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof evidence_audit_retention_saved,
                 &evidence_audit_retention_saved, sizeof evidence_audit_retention_saved);
}

static void evidence_audit_retention_refuses(ctest_t *test, uint32_t short_span, uint32_t keep_span) {
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_retention(86400u, 7776000u, evidence_bench_time_us(0)), EVTEST_OK);
    evidence_audit_retention_snapshot();
    CHECK_EQ_I64(test, evidence_bench_set_retention(short_span, keep_span, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_retention_expect_same(test);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 86400);
    CHECK_EQ_U64(test, evidence_keep_span_s(evidence_bench_state()), 7776000);
}

static void evidence_audit_retention_accepts_bounds(ctest_t *test) {
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_retention(3600u, 604800u, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 3600);
    CHECK_EQ_U64(test, evidence_keep_span_s(evidence_bench_state()), 604800);
    CHECK_EQ_I64(test, evidence_bench_set_retention(2592000u, 63072000u, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 2592000);
    CHECK_EQ_U64(test, evidence_keep_span_s(evidence_bench_state()), 63072000);
}

static void evidence_audit_retention_refuses_short_below_min(ctest_t *test) {
    evidence_audit_retention_refuses(test, 3599u, 604800u);
}

static void evidence_audit_retention_refuses_short_above_max(ctest_t *test) {
    evidence_audit_retention_refuses(test, 2592001u, 604800u);
}

static void evidence_audit_retention_refuses_keep_below_min(ctest_t *test) {
    evidence_audit_retention_refuses(test, 3600u, 604799u);
}

static void evidence_audit_retention_refuses_keep_above_max(ctest_t *test) {
    evidence_audit_retention_refuses(test, 3600u, 63072001u);
}

static void evidence_audit_retention_refuses_short_above_keep(ctest_t *test) {
    evidence_audit_retention_refuses(test, 604801u, 604800u);
}

CTEST_SUITE("evidence_audit_retention",
            {"evidence_audit_retention_accepts_bounds",
             evidence_audit_retention_accepts_bounds},
            {"evidence_audit_retention_refuses_short_below_min",
             evidence_audit_retention_refuses_short_below_min},
            {"evidence_audit_retention_refuses_short_above_max",
             evidence_audit_retention_refuses_short_above_max},
            {"evidence_audit_retention_refuses_keep_below_min",
             evidence_audit_retention_refuses_keep_below_min},
            {"evidence_audit_retention_refuses_keep_above_max",
             evidence_audit_retention_refuses_keep_above_max},
            {"evidence_audit_retention_refuses_short_above_keep",
             evidence_audit_retention_refuses_short_above_keep})
