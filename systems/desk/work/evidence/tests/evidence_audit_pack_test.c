#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static unsigned char evidence_audit_pack_buffer[256];
static unsigned char evidence_audit_pack_expected[256];
static uint8_t evidence_audit_pack_classes[64];
static evidence_item evidence_audit_pack_items[4];

static void evidence_audit_pack_reset(void) {
    memset(evidence_audit_pack_buffer, 0xA5, sizeof evidence_audit_pack_buffer);
    memset(evidence_audit_pack_expected, 0xA5, sizeof evidence_audit_pack_expected);
    for (uint32_t index = 0; index < 64; index++) {
        evidence_audit_pack_classes[index] = (uint8_t)((index % 2u) + 1u);
    }
}

static void evidence_audit_pack_expect_unchanged(ctest_t *test) {
    CHECK_EQ_MEM(test, evidence_audit_pack_buffer, sizeof evidence_audit_pack_buffer,
                 evidence_audit_pack_expected, sizeof evidence_audit_pack_expected);
}

static void evidence_audit_pack_refuses_null_header(ctest_t *test) {
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(NULL, evidence_audit_pack_classes,
                                                  evidence_audit_pack_buffer, 128u), 0);
    evidence_audit_pack_expect_unchanged(test);
}

static void evidence_audit_pack_refuses_null_classes(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 1;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, NULL, evidence_audit_pack_buffer, 128u), 0);
    evidence_audit_pack_expect_unchanged(test);
}

static void evidence_audit_pack_refuses_null_buffer(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 1;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, evidence_audit_pack_classes, NULL, 128u), 0);
}

static void evidence_audit_pack_refuses_zero_steps(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 0;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, evidence_audit_pack_classes,
                                                  evidence_audit_pack_buffer, 128u), 0);
    evidence_audit_pack_expect_unchanged(test);
}

static void evidence_audit_pack_refuses_65_steps(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 65;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, evidence_audit_pack_classes,
                                                  evidence_audit_pack_buffer, 256u), 0);
    evidence_audit_pack_expect_unchanged(test);
}

static void evidence_audit_pack_accepts_64_steps(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 64;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, evidence_audit_pack_classes,
                                                  evidence_audit_pack_buffer, 105u), 104);
    CHECK_EQ_MEM(test, evidence_audit_pack_buffer, 40, &header, 40);
    CHECK_EQ_MEM(test, evidence_audit_pack_buffer + 40, 64, evidence_audit_pack_classes, 64);
    CHECK_EQ_U64(test, evidence_audit_pack_buffer[104], 0xA5u);
}

static void evidence_audit_pack_refuses_buffer_short_by_one(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 8;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, evidence_audit_pack_classes,
                                                  evidence_audit_pack_buffer, 47u), 0);
    evidence_audit_pack_expect_unchanged(test);
}

static void evidence_audit_pack_accepts_exact_buffer_bytes(ctest_t *test) {
    work_step_classes_set header = {0};
    header.step_count = 8;
    evidence_audit_pack_reset();
    CHECK_EQ_U64(test, evidence_pack_step_classes(&header, evidence_audit_pack_classes,
                                                  evidence_audit_pack_buffer, 48u), 48);
    CHECK_EQ_MEM(test, evidence_audit_pack_buffer + 40, 8, evidence_audit_pack_classes, 8);
    CHECK_EQ_U64(test, evidence_audit_pack_buffer[48], 0xA5u);
}

static void evidence_audit_pack_get_run_refuses_null_arguments(ctest_t *test) {
    evidence_run_info info;
    evidence_run_info sentinel;
    memset(&info, 0xA5, sizeof info);
    memset(&sentinel, 0xA5, sizeof sentinel);
    CHECK(test, evidence_bench_open());
    CHECK(test, !evidence_get_run(NULL, 1, &info));
    CHECK(test, !evidence_get_run(evidence_bench_state(), 1, NULL));
    CHECK_EQ_MEM(test, &info, sizeof info, &sentinel, sizeof sentinel);
}

static void evidence_audit_pack_get_run_refuses_unknown_run(ctest_t *test) {
    evidence_run_info info;
    evidence_run_info sentinel;
    memset(&info, 0xA5, sizeof info);
    memset(&sentinel, 0xA5, sizeof sentinel);
    CHECK(test, evidence_bench_open());
    CHECK(test, !evidence_get_run(evidence_bench_state(), 99, &info));
    CHECK_EQ_MEM(test, &info, sizeof info, &sentinel, sizeof sentinel);
}

static void evidence_audit_pack_list_run_refuses_null_and_unknown(ctest_t *test) {
    evidence_item sentinel;
    memset(evidence_audit_pack_items, 0xA5, sizeof evidence_audit_pack_items);
    memset(&sentinel, 0xA5, sizeof sentinel);
    memcpy(&sentinel, evidence_audit_pack_items, sizeof sentinel);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_U64(test, evidence_list_run(NULL, 1, evidence_audit_pack_items, 4), 0);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 99, evidence_audit_pack_items, 4), 0);
    CHECK_EQ_MEM(test, evidence_audit_pack_items, sizeof sentinel, &sentinel, sizeof sentinel);
}

static void evidence_audit_pack_fate_refuses_null_arguments(ctest_t *test) {
    uint8_t hash[WORK_HASH_BYTES];
    evidence_fate fate;
    evidence_bench_fill(hash, WORK_HASH_BYTES, 3);
    CHECK(test, evidence_bench_open());
    fate = evidence_hash_fate(NULL, hash);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_UNKNOWN);
    CHECK_EQ_U64(test, fate.run_id, 0);
    fate = evidence_hash_fate(evidence_bench_state(), NULL);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_UNKNOWN);
    CHECK_EQ_U64(test, fate.run_id, 0);
}

static void evidence_audit_pack_run_tokens_refuses_null_and_unknown(ctest_t *test) {
    uint64_t tokens_in = 77;
    uint64_t tokens_out = 88;
    CHECK(test, evidence_bench_open());
    CHECK(test, !evidence_run_tokens(NULL, 1, &tokens_in, &tokens_out));
    CHECK_EQ_U64(test, tokens_in, 77);
    CHECK_EQ_U64(test, tokens_out, 88);
    CHECK(test, !evidence_run_tokens(evidence_bench_state(), 1, NULL, &tokens_out));
    CHECK(test, !evidence_run_tokens(evidence_bench_state(), 1, &tokens_in, NULL));
    CHECK(test, !evidence_run_tokens(evidence_bench_state(), 99, &tokens_in, &tokens_out));
    CHECK_EQ_U64(test, tokens_in, 77);
    CHECK_EQ_U64(test, tokens_out, 88);
}

static void evidence_audit_pack_counts_refuse_null_state(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_run_count(NULL), 0);
    CHECK_EQ_U64(test, evidence_frame_count(NULL), 0);
    CHECK_EQ_U64(test, evidence_exchange_count(NULL), 0);
    CHECK_EQ_U64(test, evidence_short_span_s(NULL), 86400);
    CHECK_EQ_U64(test, evidence_keep_span_s(NULL), 7776000);
}

CTEST_SUITE("evidence_audit_pack",
            {"evidence_audit_pack_refuses_null_header",
             evidence_audit_pack_refuses_null_header},
            {"evidence_audit_pack_refuses_null_classes",
             evidence_audit_pack_refuses_null_classes},
            {"evidence_audit_pack_refuses_null_buffer",
             evidence_audit_pack_refuses_null_buffer},
            {"evidence_audit_pack_refuses_zero_steps",
             evidence_audit_pack_refuses_zero_steps},
            {"evidence_audit_pack_refuses_65_steps",
             evidence_audit_pack_refuses_65_steps},
            {"evidence_audit_pack_accepts_64_steps",
             evidence_audit_pack_accepts_64_steps},
            {"evidence_audit_pack_refuses_buffer_short_by_one",
             evidence_audit_pack_refuses_buffer_short_by_one},
            {"evidence_audit_pack_accepts_exact_buffer_bytes",
             evidence_audit_pack_accepts_exact_buffer_bytes},
            {"evidence_audit_pack_get_run_refuses_null_arguments",
             evidence_audit_pack_get_run_refuses_null_arguments},
            {"evidence_audit_pack_get_run_refuses_unknown_run",
             evidence_audit_pack_get_run_refuses_unknown_run},
            {"evidence_audit_pack_list_run_refuses_null_and_unknown",
             evidence_audit_pack_list_run_refuses_null_and_unknown},
            {"evidence_audit_pack_fate_refuses_null_arguments",
             evidence_audit_pack_fate_refuses_null_arguments},
            {"evidence_audit_pack_run_tokens_refuses_null_and_unknown",
             evidence_audit_pack_run_tokens_refuses_null_and_unknown},
            {"evidence_audit_pack_counts_refuse_null_state",
             evidence_audit_pack_counts_refuse_null_state})
