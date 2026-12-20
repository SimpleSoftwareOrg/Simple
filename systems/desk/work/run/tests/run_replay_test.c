#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static run_bench_trace trace_first;
static run_bench_trace trace_second;
static run_state saved_state;

static void play_one_step(ctest_t *test, run_bench_trace *trace, uint16_t step_index, uint8_t frame_seed) {
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_frame(frame_seed, step_index), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, step_index), EVTEST_OK);
    run_bench_record_outputs(trace);
}

static void play_script(ctest_t *test, run_bench_trace *trace) {
    run_step steps[3];
    memset(trace, 0, sizeof *trace);
    run_bench_make_step(&steps[0], WORK_STEP_MOVE, WORK_STEP_FLAG_LANDMARK, 10);
    run_bench_make_step(&steps[1], WORK_STEP_TYPE, WORK_STEP_FLAG_PREVIEW, 10);
    memcpy(steps[1].text_ref, "body_text", 9);
    run_bench_make_step(&steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 3, 2, 100), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 2), EVTEST_OK);
    run_bench_record_outputs(trace);
    play_one_step(test, trace, 0, 1);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_frame(2, 1), EVTEST_OK);
    run_bench_record_outputs(trace);
    CHECK_EQ_I64(test, run_bench_preview_ended(1, 1, 1, 1), EVTEST_OK);
    run_bench_record_outputs(trace);
    play_one_step(test, trace, 2, 3);
    CHECK_EQ_I64(test, run_bench_readback_ended(1, WORK_RB_RES_LIVE, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    run_bench_record_outputs(trace);
}

static void t_replay_produces_identical_events_and_state(ctest_t *test) {
    play_script(test, &trace_first);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 1);
    memcpy(&saved_state, run_bench_state(), sizeof saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(run_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, memcmp(&saved_state, run_bench_state(), sizeof saved_state), 0);
    play_script(test, &trace_second);
    CHECK(test, trace_first.count > 0);
    CHECK_EQ_U64(test, trace_first.count, trace_second.count);
    CHECK_EQ_I64(test, memcmp(&trace_first, &trace_second, sizeof trace_first), 0);
}

CTEST_SUITE("run_replay",
            {"replay_produces_identical_events_and_state", t_replay_produces_identical_events_and_state})
