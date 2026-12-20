#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static void check_fate_after_sweep(ctest_t *test, const uint8_t *short_hash,
                                   const uint8_t *keep_hash, const uint8_t *unknown_hash) {
    evidence_fate fate;
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    fate = evidence_hash_fate(evidence_bench_state(), short_hash);
    CHECK_EQ_U64(test, fate.status, 2);
    CHECK_EQ_U64(test, fate.run_id, 4);
    CHECK_EQ_U64(test, fate.step_index, 0);
    CHECK_EQ_I64(test, fate.removed_time_us, evidence_bench_time_us(86401));
    fate = evidence_hash_fate(evidence_bench_state(), keep_hash);
    CHECK_EQ_U64(test, fate.status, 1);
    CHECK_EQ_U64(test, fate.retention_class, 1);
    fate = evidence_hash_fate(evidence_bench_state(), unknown_hash);
    CHECK_EQ_U64(test, fate.status, 0);
}

static void t_fate_reports_present_removed_and_unknown_hashes(ctest_t *test) {
    uint8_t classes[2] = {2, 1};
    uint8_t short_hash[32];
    uint8_t keep_hash[32];
    uint8_t unknown_hash[32];
    evidence_bench_frame_args short_frame = {.hash_seed = 71, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 72, .step_num = 1, .time_us = evidence_bench_time_us(0)};
    evidence_fate fate;
    evidence_bench_fill(short_hash, 32, 71);
    evidence_bench_fill(keep_hash, 32, 72);
    evidence_bench_fill(unknown_hash, 32, 73);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(20, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(4, 20, 21, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    fate = evidence_hash_fate(evidence_bench_state(), short_hash);
    CHECK_EQ_U64(test, fate.status, 1);
    CHECK_EQ_U64(test, fate.retention_class, 2);
    check_fate_after_sweep(test, short_hash, keep_hash, unknown_hash);
}

static void t_fate_stays_present_when_shared_hash_still_kept(ctest_t *test) {
    uint8_t classes[2] = {2, 1};
    uint8_t shared_hash[32];
    evidence_bench_frame_args first = {.hash_seed = 80, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args second = {.hash_seed = 80, .step_num = 1, .time_us = evidence_bench_time_us(0)};
    evidence_fate fate;
    evidence_bench_fill(shared_hash, 32, 80);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(30, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(5, 30, 31, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&first), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&second), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    fate = evidence_hash_fate(evidence_bench_state(), shared_hash);
    CHECK_EQ_U64(test, fate.status, 1);
    CHECK_EQ_U64(test, fate.retention_class, 1);
}

CTEST_SUITE("evidence_fate",
            {"fate_reports_present_removed_and_unknown_hashes", t_fate_reports_present_removed_and_unknown_hashes},
            {"fate_stays_present_when_shared_hash_still_kept", t_fate_stays_present_when_shared_hash_still_kept})
