#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state evidence_audit_input_saved;
static unsigned char evidence_audit_input_raw[8192];
static work_step evidence_audit_input_steps[64];
static uint8_t evidence_audit_input_classes[64];

static void evidence_audit_input_snapshot(void) {
    memcpy(&evidence_audit_input_saved, evidence_bench_state(), sizeof evidence_audit_input_saved);
}

static void evidence_audit_input_expect_same(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_bench_outputs(), 0);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof evidence_audit_input_saved,
                 &evidence_audit_input_saved, sizeof evidence_audit_input_saved);
}

static void evidence_audit_input_playbook_refuses_zero_steps(ctest_t *test) {
    work_playbook_loaded header = {0};
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 7);
    header.step_count = 0;
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_PLAYBOOK_LOADED, &header, sizeof header,
                                               evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 0);
}

static void evidence_audit_input_playbook_accepts_64_steps(ctest_t *test) {
    evidence_run_info info;
    memset(evidence_audit_input_steps, 0, sizeof evidence_audit_input_steps);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(3, evidence_audit_input_steps, 64,
                                                    evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 1);
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 3, 4, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK_EQ_U64(test, info.playbook_version, 1);
}

static void evidence_audit_input_playbook_refuses_65_steps(ctest_t *test) {
    work_playbook_loaded header = {0};
    uint32_t total = (uint32_t)(sizeof header + 65u * WORK_STEP_BYTES);
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 8);
    header.step_count = 65;
    memset(evidence_audit_input_raw, 0, total);
    memcpy(evidence_audit_input_raw, &header, sizeof header);
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_PLAYBOOK_LOADED, evidence_audit_input_raw, total,
                                               evidence_bench_time_us(1)), EVTEST_INVALID);
    evidence_audit_input_expect_same(test);
}

static void evidence_audit_input_playbook_refuses_bad_tail_length(ctest_t *test) {
    work_playbook_loaded header = {0};
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 9);
    header.step_count = 1;
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_PLAYBOOK_LOADED, &header, sizeof header,
                                               evidence_bench_time_us(1)), EVTEST_INVALID);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_PLAYBOOK_LOADED, &header,
                                               sizeof header + WORK_STEP_BYTES - 1u,
                                               evidence_bench_time_us(2)), EVTEST_INVALID);
    evidence_audit_input_expect_same(test);
}

static void evidence_audit_input_playbook_capacity_accepts_64(ctest_t *test) {
    work_step step;
    memset(&step, 0, sizeof step);
    CHECK(test, evidence_bench_open());
    for (uint32_t index = 0; index < 64; index++) {
        uint8_t seed = (uint8_t)(index + 1u);
        CHECK_EQ_I64(test, evidence_bench_load_playbook(seed, &step, 1, evidence_bench_time_us(1)), EVTEST_OK);
    }
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 64);
}

static void evidence_audit_input_playbook_capacity_drops_65th(ctest_t *test) {
    work_step step;
    memset(&step, 0, sizeof step);
    CHECK(test, evidence_bench_open());
    for (uint32_t index = 0; index < 64; index++) {
        uint8_t seed = (uint8_t)(index + 1u);
        CHECK_EQ_I64(test, evidence_bench_load_playbook(seed, &step, 1, evidence_bench_time_us(1)), EVTEST_OK);
    }
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_load_playbook(65, &step, 1, evidence_bench_time_us(2)), EVTEST_OK);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 64);
}

static void evidence_audit_input_step_classes_capacity_drops_65th(ctest_t *test) {
    work_step step;
    memset(&step, 0, sizeof step);
    evidence_audit_input_classes[0] = WORK_RETENTION_KEEP;
    CHECK(test, evidence_bench_open());
    for (uint32_t index = 0; index < 64; index++) {
        uint8_t seed = (uint8_t)(index + 1u);
        CHECK_EQ_I64(test, evidence_bench_load_playbook(seed, &step, 1, evidence_bench_time_us(1)), EVTEST_OK);
    }
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_set_classes(65, evidence_audit_input_classes, 1,
                                                  evidence_bench_time_us(2)), EVTEST_OK);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 64);
}

static void evidence_audit_input_step_classes_refuses_zero_steps(ctest_t *test) {
    work_step_classes_set header = {0};
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 12);
    header.step_count = 0;
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_STEP_CLASSES_SET, &header, sizeof header,
                                               evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 0);
}

static void evidence_audit_input_step_classes_refuses_65_steps(ctest_t *test) {
    work_step_classes_set header = {0};
    uint32_t total = (uint32_t)(sizeof header + 65u * WORK_STEP_CLASS_BYTES);
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 13);
    header.step_count = 65;
    memset(evidence_audit_input_raw, 0, total);
    memcpy(evidence_audit_input_raw, &header, sizeof header);
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_STEP_CLASSES_SET, evidence_audit_input_raw, total,
                                               evidence_bench_time_us(1)), EVTEST_INVALID);
    evidence_audit_input_expect_same(test);
}

static void evidence_audit_input_step_classes_refuses_invalid_class(ctest_t *test) {
    work_step_classes_set header = {0};
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 14);
    header.step_count = 2;
    memcpy(evidence_audit_input_raw, &header, sizeof header);
    evidence_audit_input_raw[sizeof header] = WORK_RETENTION_KEEP;
    evidence_audit_input_raw[sizeof header + 1u] = 3;
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_STEP_CLASSES_SET, evidence_audit_input_raw,
                                               sizeof header + 2u, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->playbook_count, 0);
}

static void evidence_audit_input_step_classes_refuses_bad_tail_length(ctest_t *test) {
    work_step_classes_set header = {0};
    evidence_bench_fill(header.playbook_hash, WORK_HASH_BYTES, 15);
    header.step_count = 1;
    CHECK(test, evidence_bench_open());
    evidence_audit_input_snapshot();
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_STEP_CLASSES_SET, &header, sizeof header,
                                               evidence_bench_time_us(1)), EVTEST_INVALID);
    evidence_audit_input_expect_same(test);
    CHECK_EQ_I64(test, evidence_bench_step_raw(WORK_STEP_CLASSES_SET, &header, sizeof header + 2u,
                                               evidence_bench_time_us(2)), EVTEST_INVALID);
    evidence_audit_input_expect_same(test);
}

CTEST_SUITE("evidence_audit_input",
            {"evidence_audit_input_playbook_refuses_zero_steps",
             evidence_audit_input_playbook_refuses_zero_steps},
            {"evidence_audit_input_playbook_accepts_64_steps",
             evidence_audit_input_playbook_accepts_64_steps},
            {"evidence_audit_input_playbook_refuses_65_steps",
             evidence_audit_input_playbook_refuses_65_steps},
            {"evidence_audit_input_playbook_refuses_bad_tail_length",
             evidence_audit_input_playbook_refuses_bad_tail_length},
            {"evidence_audit_input_playbook_capacity_accepts_64",
             evidence_audit_input_playbook_capacity_accepts_64},
            {"evidence_audit_input_playbook_capacity_drops_65th",
             evidence_audit_input_playbook_capacity_drops_65th},
            {"evidence_audit_input_step_classes_capacity_drops_65th",
             evidence_audit_input_step_classes_capacity_drops_65th},
            {"evidence_audit_input_step_classes_refuses_zero_steps",
             evidence_audit_input_step_classes_refuses_zero_steps},
            {"evidence_audit_input_step_classes_refuses_65_steps",
             evidence_audit_input_step_classes_refuses_65_steps},
            {"evidence_audit_input_step_classes_refuses_invalid_class",
             evidence_audit_input_step_classes_refuses_invalid_class},
            {"evidence_audit_input_step_classes_refuses_bad_tail_length",
             evidence_audit_input_step_classes_refuses_bad_tail_length})
