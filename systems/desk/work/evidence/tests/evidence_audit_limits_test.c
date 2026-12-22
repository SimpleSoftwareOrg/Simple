#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state evidence_audit_limits_saved;

static void evidence_audit_limits_snapshot(void) {
    memcpy(&evidence_audit_limits_saved, evidence_bench_state(), sizeof evidence_audit_limits_saved);
}

static void evidence_audit_limits_expect_same(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_bench_outputs(), 0);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof evidence_audit_limits_saved,
                 &evidence_audit_limits_saved, sizeof evidence_audit_limits_saved);
}

static void evidence_audit_limits_seed_runs(evidence_state *state, uint32_t count, bool live_short) {
    memset(state, 0, sizeof *state);
    state->run_count = count;
    state->next_run_order = count;
    state->frame_count = live_short ? count : 0u;
    for (uint32_t index = 0; index < count; index++) {
        state->runs[index].used = 1u;
        state->runs[index].run_id = index + 1u;
        state->runs[index].order_rank = index + 1u;
        if (!live_short) continue;
        state->frames[index].used = 1u;
        state->frames[index].run_id = index + 1u;
        state->frames[index].retention_class = WORK_RETENTION_SHORT;
        state->frames[index].captured_time_us = evidence_bench_time_us(0);
    }
}

static void evidence_audit_limits_seed_active_run(evidence_state *state, uint32_t count) {
    memset(state, 0, sizeof *state);
    state->run_count = 1;
    state->next_run_order = 1;
    state->has_active_run = 1u;
    state->active_run_id = 1u;
    state->runs[0].used = 1u;
    state->runs[0].run_id = 1u;
    state->runs[0].order_rank = 1u;
    state->runs[0].active = 1u;
    state->runs[0].frame_count = count;
    state->frame_count = count;
    for (uint32_t index = 0; index < count; index++) {
        state->frames[index].used = 1u;
        state->frames[index].run_id = 1u;
        state->frames[index].retention_class = WORK_RETENTION_KEEP;
        state->frames[index].captured_time_us = evidence_bench_time_us(0);
    }
}

static void evidence_audit_limits_seed_exchanges(evidence_state *state, uint32_t count) {
    evidence_audit_limits_seed_active_run(state, 0);
    state->runs[0].exchange_count = count;
    state->exchange_count = count;
    for (uint32_t index = 0; index < count; index++) {
        state->exchanges[index].used = 1u;
        state->exchanges[index].run_id = 1u;
        state->exchanges[index].order_seq = index + 1u;
    }
}

static void evidence_audit_limits_runs_accept_256th(ctest_t *test) {
    static evidence_state state;
    evidence_run_info info;
    evidence_audit_limits_seed_runs(&state, 255, true);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_start_run(300, 1, 2, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 256);
    CHECK(test, evidence_get_run(evidence_bench_state(), 300, &info));
    CHECK_EQ_U64(test, info.active, 1);
}

static void evidence_audit_limits_runs_refuse_257th_when_no_evictable(ctest_t *test) {
    static evidence_state state;
    evidence_run_info info;
    evidence_audit_limits_seed_runs(&state, 256, true);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_limits_snapshot();
    CHECK_EQ_I64(test, evidence_bench_start_run(300, 1, 2, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_limits_expect_same(test);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 256);
    CHECK(test, !evidence_get_run(evidence_bench_state(), 300, &info));
}

static void evidence_audit_limits_runs_evict_oldest_257th(ctest_t *test) {
    static evidence_state state;
    evidence_run_info info;
    evidence_audit_limits_seed_runs(&state, 256, false);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_start_run(300, 1, 2, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 256);
    CHECK(test, !evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK(test, evidence_get_run(evidence_bench_state(), 2, &info));
    CHECK(test, evidence_get_run(evidence_bench_state(), 300, &info));
}

static void evidence_audit_limits_eviction_skips_readback_run(ctest_t *test) {
    static evidence_state state;
    evidence_run_info info;
    evidence_audit_limits_seed_runs(&state, 256, false);
    state.has_active_rb = 1u;
    state.active_rb_run_id = 1u;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_start_run(300, 1, 2, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK(test, !evidence_get_run(evidence_bench_state(), 2, &info));
    CHECK(test, evidence_get_run(evidence_bench_state(), 300, &info));
}

static void evidence_audit_limits_frames_accept_4096th(ctest_t *test) {
    static evidence_state state;
    evidence_bench_frame_args args = {.hash_seed = 7, .step_num = 0, .time_us = evidence_bench_time_us(1)};
    evidence_run_info info;
    evidence_audit_limits_seed_active_run(&state, 4095);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_frame(&args), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 4096);
    CHECK_EQ_U64(test, evidence_bench_state()->frames[4095].used, 1);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK_EQ_U64(test, info.frame_count, 4096);
}

static void evidence_audit_limits_frames_refuse_4097th_when_no_evictable(ctest_t *test) {
    static evidence_state state;
    evidence_bench_frame_args args = {.hash_seed = 7, .step_num = 0, .time_us = evidence_bench_time_us(1)};
    evidence_audit_limits_seed_active_run(&state, 4096);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_limits_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&args), EVTEST_OK);
    evidence_audit_limits_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 4096);
}

static void evidence_audit_limits_exchanges_accept_4096th(ctest_t *test) {
    static evidence_state state;
    evidence_bench_verify_args args = {.run_id = 1, .step_index = 0, .question_code = WORK_QID_SESSION_ALIVE,
                                       .hash_seed = 5, .time_us = evidence_bench_time_us(1)};
    evidence_audit_limits_seed_exchanges(&state, 4095);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&args), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 4096);
    CHECK_EQ_U64(test, evidence_bench_state()->exchanges[4095].used, 1);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].exchange_count, 4096);
}

static void evidence_audit_limits_exchanges_refuse_4097th_when_no_evictable(ctest_t *test) {
    static evidence_state state;
    evidence_bench_verify_args args = {.run_id = 1, .step_index = 0, .question_code = WORK_QID_SESSION_ALIVE,
                                       .answer_code = WORK_VERIFY_YES, .hash_seed = 5,
                                       .time_us = evidence_bench_time_us(1)};
    evidence_audit_replied_args replied = {.run_id = 1, .step_index = 0, .question_kind = WORK_QKIND_STEP,
                                           .hash_seed = 5, .time_us = evidence_bench_time_us(2)};
    evidence_audit_limits_seed_exchanges(&state, 4096);
    state.runs[0].first_seq = 1;
    state.runs[0].last_seq = UINT64_MAX;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_limits_snapshot();
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_answered(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_usage(&args), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_verify_replied(&replied), EVTEST_OK);
    evidence_audit_limits_expect_same(test);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 4096);
}

static void evidence_audit_limits_seed_evictable_exchange(evidence_state *state) {
    memset(state, 0, sizeof *state);
    state->run_count = 2;
    state->next_run_order = 2;
    state->has_active_run = 1;
    state->active_run_id = 2;
    state->exchange_count = 4096;
    state->runs[0].used = 1;
    state->runs[0].run_id = 1;
    state->runs[0].order_rank = 1;
    state->runs[0].exchange_count = 1;
    state->runs[1].used = 1;
    state->runs[1].run_id = 2;
    state->runs[1].order_rank = 2;
    state->runs[1].active = 1;
    state->runs[1].exchange_count = 4095;
    state->exchanges[0].used = 1;
    state->exchanges[0].run_id = 1;
    for (uint32_t index = 1; index < 4096; index++) {
        state->exchanges[index].used = 1;
        state->exchanges[index].run_id = 2;
        state->exchanges[index].order_seq = index + 1u;
    }
}

static void evidence_audit_limits_exchanges_evict_oldest(ctest_t *test) {
    static evidence_state state;
    evidence_bench_verify_args args = {.run_id = 2, .step_index = 0, .question_code = WORK_QID_SESSION_ALIVE,
                                       .hash_seed = 5, .time_us = evidence_bench_time_us(1)};
    evidence_run_info info;
    evidence_audit_limits_seed_evictable_exchange(&state);
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&args), EVTEST_OK);
    CHECK(test, !evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK(test, evidence_get_run(evidence_bench_state(), 2, &info));
    CHECK_EQ_U64(test, info.exchange_count, 4096);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 4096);
    CHECK_EQ_U64(test, evidence_bench_state()->exchanges[0].run_id, 2);
}

static void evidence_audit_limits_run_started_refusal_keeps_active(ctest_t *test) {
    static evidence_state state;
    evidence_run_info info;
    evidence_audit_limits_seed_runs(&state, 256, true);
    state.runs[0].active = 1;
    state.has_active_run = 1;
    state.active_run_id = 1;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_limits_snapshot();
    CHECK_EQ_I64(test, evidence_bench_start_run(300, 1, 2, evidence_bench_time_us(1)), EVTEST_OK);
    evidence_audit_limits_expect_same(test);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 256);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].active, 1);
    CHECK_EQ_U64(test, evidence_bench_state()->has_active_run, 1);
    CHECK(test, !evidence_get_run(evidence_bench_state(), 300, &info));
}

static void evidence_audit_limits_exchange_evicts_inactive_without_orphan(ctest_t *test) {
    static evidence_state state;
    evidence_bench_verify_args args = {.run_id = 1, .step_index = 0, .question_code = WORK_QID_SESSION_ALIVE,
                                       .hash_seed = 5, .time_us = evidence_bench_time_us(1)};
    evidence_audit_limits_seed_exchanges(&state, 4096);
    state.runs[0].active = 0;
    state.has_active_run = 0;
    state.active_run_id = 0;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&args), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_run_count(evidence_bench_state()), 0);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].used, 0);
    CHECK_EQ_U64(test, evidence_bench_state()->runs[0].exchange_count, 0);
    CHECK_EQ_U64(test, evidence_exchange_count(evidence_bench_state()), 0);
    CHECK_EQ_U64(test, evidence_bench_state()->exchanges[0].used, 0);
}

CTEST_SUITE("evidence_audit_limits",
            {"evidence_audit_limits_runs_accept_256th",
             evidence_audit_limits_runs_accept_256th},
            {"evidence_audit_limits_runs_refuse_257th_when_no_evictable",
             evidence_audit_limits_runs_refuse_257th_when_no_evictable},
            {"evidence_audit_limits_runs_evict_oldest_257th",
             evidence_audit_limits_runs_evict_oldest_257th},
            {"evidence_audit_limits_eviction_skips_readback_run",
             evidence_audit_limits_eviction_skips_readback_run},
            {"evidence_audit_limits_frames_accept_4096th",
             evidence_audit_limits_frames_accept_4096th},
            {"evidence_audit_limits_frames_refuse_4097th_when_no_evictable",
             evidence_audit_limits_frames_refuse_4097th_when_no_evictable},
            {"evidence_audit_limits_exchanges_accept_4096th",
             evidence_audit_limits_exchanges_accept_4096th},
            {"evidence_audit_limits_exchanges_refuse_4097th_when_no_evictable",
             evidence_audit_limits_exchanges_refuse_4097th_when_no_evictable},
            {"evidence_audit_limits_exchanges_evict_oldest",
             evidence_audit_limits_exchanges_evict_oldest},
            {"evidence_audit_limits_run_started_refusal_keeps_active",
             evidence_audit_limits_run_started_refusal_keeps_active},
            {"evidence_audit_limits_exchange_evicts_inactive_without_orphan",
             evidence_audit_limits_exchange_evicts_inactive_without_orphan})
