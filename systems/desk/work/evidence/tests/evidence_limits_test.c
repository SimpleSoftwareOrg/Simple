#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static void t_pins_module_limits_by_literal_value(ctest_t *test) {
    CHECK_EQ_U64(test, EVIDENCE_MAX_RUNS, 256);
    CHECK_EQ_U64(test, EVIDENCE_MAX_FRAMES, 4096);
    CHECK_EQ_U64(test, EVIDENCE_MAX_EXCHANGES, 4096);
    CHECK_EQ_U64(test, EVIDENCE_MAX_PLAYBOOKS, 64);
    CHECK_EQ_U64(test, EVIDENCE_MAX_SWEEP_PER_TICK, 64);
    CHECK_EQ_U64(test, EVIDENCE_ITEM_FRAME, 1);
    CHECK_EQ_U64(test, EVIDENCE_ITEM_VERIFY, 2);
    CHECK_EQ_U64(test, EVIDENCE_FATE_UNKNOWN, 0);
    CHECK_EQ_U64(test, EVIDENCE_FATE_PRESENT, 1);
    CHECK_EQ_U64(test, EVIDENCE_FATE_REMOVED, 2);
}

static void t_pins_retention_defaults_and_bounds(ctest_t *test) {
    CHECK(test, evidence_bench_open());
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 86400);
    CHECK_EQ_U64(test, evidence_keep_span_s(evidence_bench_state()), 7776000);
    CHECK_EQ_U64(test, WORK_RETENTION_KEEP, 1);
    CHECK_EQ_U64(test, WORK_RETENTION_SHORT, 2);
    CHECK_EQ_U64(test, WORK_SHORT_SPAN_MIN_S, 3600);
    CHECK_EQ_U64(test, WORK_SHORT_SPAN_MAX_S, 2592000);
    CHECK_EQ_U64(test, WORK_KEEP_SPAN_MIN_S, 604800);
    CHECK_EQ_U64(test, WORK_KEEP_SPAN_MAX_S, 63072000);
    CHECK_EQ_U64(test, evidence_short_span_s(NULL), 86400);
    CHECK_EQ_U64(test, evidence_keep_span_s(NULL), 7776000);
}

CTEST_SUITE("evidence_limits",
            {"pins_module_limits_by_literal_value", t_pins_module_limits_by_literal_value},
            {"pins_retention_defaults_and_bounds", t_pins_retention_defaults_and_bounds})
