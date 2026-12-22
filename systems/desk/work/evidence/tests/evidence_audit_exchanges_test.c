#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state evidence_audit_exchanges_saved;

static void evidence_audit_exchanges_snapshot(void) {
    memcpy(&evidence_audit_exchanges_saved, evidence_bench_state(), sizeof evidence_audit_exchanges_saved);
}

static void evidence_audit_exchanges_expect_same(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_bench_outputs(), 0);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof evidence_audit_exchanges_saved,
                 &evidence_audit_exchanges_saved, sizeof evidence_audit_exchanges_saved);
}

static void evidence_audit_exchanges_seed_landmark_run(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->run_count = 1;
    state->next_run_order = 1;
    state->runs[0].used = 1;
    state->runs[0].run_id = WORK_LANDMARK_RUN_ID;
    state->runs[0].order_rank = 1;
}

static void evidence_audit_frames_exchanges_unknown_run_dropped(ctest_t *test) {
    evidence_bench_verify_args asked = {.run_id = 99, .step_index = 0, .question_code = 1, .hash_seed = 1,
                                        .time_us = evidence_bench_time_us(1)};
    evidence_bench_verify_args answered = {.run_id = 99, .step_index = 0, .question_code = 1, .answer_code = 1,
                                           .hash_seed = 1, .time_us = evidence_bench_time_us(2)};
    evidence_audit_replied_args replied = {.run_id = 99, .step_index = 0, .question_kind = WORK_QKIND_STEP,
                                           .hash_seed = 1, .time_us = evidence_bench_time_us(3)};
    CHECK(test, evidence_bench_open());
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&asked), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_answered(&answered), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_usage(&answered), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_verify_replied(&replied), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_exchanges_landmark_run_id_dropped(ctest_t *test) {
    static evidence_state state;
    evidence_bench_verify_args args = {.run_id = WORK_LANDMARK_RUN_ID, .step_index = 0, .question_code = 1,
                                       .answer_code = 1, .hash_seed = 1, .time_us = evidence_bench_time_us(1)};
    evidence_audit_replied_args replied = {.run_id = WORK_LANDMARK_RUN_ID, .step_index = 0,
                                           .question_kind = WORK_QKIND_STEP, .hash_seed = 1,
                                           .time_us = evidence_bench_time_us(2)};
    evidence_audit_exchanges_seed_landmark_run(&state);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_answered(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_verify_replied(&replied), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_verify_usage_landmark_run_dropped(ctest_t *test) {
    static evidence_state state;
    evidence_bench_verify_args args = {.run_id = WORK_LANDMARK_RUN_ID, .step_index = 0, .question_code = 1,
                                       .answer_code = 1, .hash_seed = 1, .tokens_in = 5, .tokens_out = 7,
                                       .time_us = evidence_bench_time_us(1)};
    evidence_audit_exchanges_seed_landmark_run(&state);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_bench_verify_usage(&args), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 0);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].exchange_count, 0);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].tokens_in, 0);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].tokens_out, 0);
}

static void evidence_audit_frames_replied_landmark_question_dropped(ctest_t *test) {
    evidence_audit_replied_args replied = {.run_id = 1, .step_index = 0, .question_kind = WORK_QKIND_LANDMARK,
                                           .hash_seed = 1, .time_us = evidence_bench_time_us(1)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_audit_verify_replied(&replied), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_exchanges_step_above_max_dropped(ctest_t *test) {
    evidence_bench_verify_args args = {.run_id = 1, .step_index = 64, .question_code = 1, .answer_code = 1,
                                       .hash_seed = 1, .time_us = evidence_bench_time_us(1)};
    evidence_audit_replied_args replied = {.run_id = 1, .step_index = 64, .question_kind = WORK_QKIND_STEP,
                                           .hash_seed = 1, .time_us = evidence_bench_time_us(2)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_answered(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_usage(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_verify_replied(&replied), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_readback_unknown_run_dropped(ctest_t *test) {
    CHECK(test, evidence_bench_open());
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_audit_readback_started(77, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_I64(test, evidence_audit_readback_ended(77, evidence_bench_time_us(2)), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->has_active_rb, 0);
}

static void evidence_audit_frames_step_and_run_ended_unknown_dropped(ctest_t *test) {
    CHECK(test, evidence_bench_open());
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_audit_step_ended(99, 0, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_I64(test, evidence_bench_end_run(99, 1, evidence_bench_time_us(2)), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
}

static void evidence_audit_frames_step_started_above_max_keeps_current(ctest_t *test) {
    static evidence_state state;
    memset(&state, 0, sizeof state);
    state.run_count = 1;
    state.next_run_order = 1;
    state.has_active_run = 1;
    state.active_run_id = 1;
    state.current_step_index = 5;
    state.runs[0].used = 1;
    state.runs[0].run_id = 1;
    state.runs[0].order_rank = 1;
    state.runs[0].active = 1;
    state.runs[0].first_seq = 1;
    state.runs[0].last_seq = UINT64_MAX;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_audit_step_started(1, 64, WORK_PHASE_ACT, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->current_step_index, 5);
}

static void evidence_audit_frames_step_started_unknown_run_keeps_current(ctest_t *test) {
    static evidence_state state;
    memset(&state, 0, sizeof state);
    state.run_count = 1;
    state.next_run_order = 1;
    state.has_active_run = 1;
    state.active_run_id = 1;
    state.runs[0].used = 1;
    state.runs[0].run_id = 1;
    state.runs[0].order_rank = 1;
    state.runs[0].active = 1;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_exchanges_snapshot();
    CHECK_EQ_I64(test, evidence_audit_step_started(99, 5, WORK_PHASE_ACT, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_exchanges_expect_same(test);
    CHECK_EQ_U64(test, evidence_bench_state()->current_step_index, 0);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].last_seq, 0);
}

CTEST_SUITE("evidence_audit_exchanges",
            {"evidence_audit_frames_exchanges_unknown_run_dropped",
             evidence_audit_frames_exchanges_unknown_run_dropped},
            {"evidence_audit_frames_exchanges_landmark_run_id_dropped",
             evidence_audit_frames_exchanges_landmark_run_id_dropped},
            {"evidence_audit_frames_verify_usage_landmark_run_dropped",
             evidence_audit_frames_verify_usage_landmark_run_dropped},
            {"evidence_audit_frames_replied_landmark_question_dropped",
             evidence_audit_frames_replied_landmark_question_dropped},
            {"evidence_audit_frames_exchanges_step_above_max_dropped",
             evidence_audit_frames_exchanges_step_above_max_dropped},
            {"evidence_audit_frames_readback_unknown_run_dropped",
             evidence_audit_frames_readback_unknown_run_dropped},
            {"evidence_audit_frames_step_and_run_ended_unknown_dropped",
             evidence_audit_frames_step_and_run_ended_unknown_dropped},
            {"evidence_audit_frames_step_started_above_max_keeps_current",
             evidence_audit_frames_step_started_above_max_keeps_current},
            {"evidence_audit_frames_step_started_unknown_run_keeps_current",
             evidence_audit_frames_step_started_unknown_run_keeps_current})
