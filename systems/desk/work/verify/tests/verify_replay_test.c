#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify/tests/verify_bench.h"

static vb_trace trace_first;
static vb_trace trace_second;
static verify_state saved_state;

static void vb_replay_setup(ctest_t *test, vb_trace *trace) {
    static work_step pb_steps[3];
    static work_step rb_steps[1];
    memset(trace, 0, sizeof *trace);
    vb_make_step(&pb_steps[0], WORK_STEP_TYPE, 0);
    vb_make_step(&pb_steps[1], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW);
    vb_make_step(&pb_steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    vb_make_step(&rb_steps[0], WORK_STEP_WAIT, 0);
    CHECK(test, vb_open());
    CHECK_EQ_I64(test, vb_load_playbook(pb_steps, 3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_load_readback(rb_steps, 1, 3, 60), EVTEST_OK);
}

static void vb_run_replay_sequence(ctest_t *test, vb_trace *trace) {
    const uint8_t fields[2] = {1, 3};
    vb_ask pv_ask = {1, 1, 55, 5};
    vb_ask rb_ask = {1, 0, 90, 7};
    vb_replay_setup(test, trace);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_preview(pv_ask, fields, 2), EVTEST_OK);
    vb_record_outputs(trace);
    CHECK_EQ_I64(test, vb_answer(pv_ask, 1), EVTEST_OK);
    vb_record_outputs(trace);
    CHECK_EQ_I64(test, vb_answer(pv_ask, 1), EVTEST_OK);
    vb_record_outputs(trace);
    CHECK_EQ_I64(test, vb_step_started(1, 2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    vb_record_outputs(trace);
    CHECK_EQ_I64(test, vb_address(1, 0, "https://site.test.example/post/9"), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(90, 0), EVTEST_OK);
    vb_record_outputs(trace);
    CHECK_EQ_I64(test, vb_answer(rb_ask, 4), EVTEST_OK);
    vb_record_outputs(trace);
}

static void t_replay_gives_identical_events_and_refold_state(ctest_t *test) {
    vb_run_replay_sequence(test, &trace_first);
    memcpy(&saved_state, vb_state(), sizeof saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(vb_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &saved_state, sizeof saved_state, vb_state(), sizeof saved_state);
    vb_run_replay_sequence(test, &trace_second);
    CHECK_EQ_U64(test, trace_first.count, trace_second.count);
    CHECK_EQ_MEM(test, &trace_first, sizeof trace_first, &trace_second, sizeof trace_second);
}

static void t_limits_pinned_by_literal_value(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_PREVIEW_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, WORK_READBACK_STEPS_MAX, 16);
    CHECK_EQ_U64(test, WORK_READBACK_URL_MAX, 512);
    CHECK_EQ_U64(test, WORK_READBACK_TRIES_DEFAULT, 3);
    CHECK_EQ_U64(test, WORK_READBACK_SPACING_DEFAULT, 60);
    CHECK_EQ_U64(test, WORK_READBACK_TRIES_MAX, 16);
    CHECK_EQ_U64(test, WORK_READBACK_SPACING_MAX, 3600);
    CHECK_EQ_U64(test, WORK_QID_PREVIEW_MATCHES, 5);
    CHECK_EQ_U64(test, WORK_QID_READBACK_OUTCOME, 7);
    CHECK_EQ_U64(test, WORK_GATE_REFUSE_NOT_READY, 1);
    CHECK_EQ_U64(test, WORK_GATE_REFUSE_PREVIEW, 2);
    CHECK_EQ_U64(test, WORK_GATE_REFUSE_APPROVAL, 3);
    CHECK_EQ_U64(test, WORK_GATE_REFUSE_LOCKED, 4);
    CHECK_EQ_U64(test, WORK_STOP_PREVIEW_DIFFERS, 3);
    CHECK_EQ_U64(test, WORK_STOP_VERIFIER_UNAVAILABLE, 6);
    CHECK_EQ_U64(test, WORK_STOP_VERIFIER_REFUSED, 10);
    CHECK_EQ_U64(test, WORK_VERIFY_REFUSED, 9);
    CHECK_EQ_U64(test, WORK_VERIFY_MAX, 9);
}

CTEST_SUITE("verify_replay",
            {"replay_gives_identical_events_and_refold_state",
             t_replay_gives_identical_events_and_refold_state},
            {"limits_pinned_by_literal_value", t_limits_pinned_by_literal_value})
