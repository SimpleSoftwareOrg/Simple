#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static void t_stop_landmark_failed(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, WORK_STEP_FLAG_LANDMARK, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(5, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 1, 2));
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 1);
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 5);
}

static void t_stop_unexpected_screen(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(7, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 2, 2));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 2);
}

static void t_stop_preview_differs(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(8, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 3, 2));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 3);
}

static void t_stop_cap_reached(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 3);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(3), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 4, 2));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 4);
}

static void t_stop_person_at_console(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_lock(), EVTEST_OK);
    CHECK(test, run_console_is_locked(run_bench_state()));
    CHECK(test, run_bench_out_ended(2, 5, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 5);
}

static void t_stop_verifier_unavailable(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(11, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_UNAVAILABLE, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 6, 2));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 6);
}

static void t_stop_verifier_bad_reply_counts_unavailable(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(12, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(99, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 6, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 6);
}

static void t_stop_verifier_refused(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(13, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_REFUSED, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, WORK_STOP_VERIFIER_REFUSED, 2));
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 2);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, run_bench_state()->last_frame_hash[0], 13);
}

static void t_stop_verifier_refused_at_submit_is_unknown(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_gate_open(1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(4, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(5, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_REFUSED, 1, 1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(3, WORK_STOP_VERIFIER_REFUSED, 2));
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 3);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), WORK_STOP_VERIFIER_REFUSED);
    CHECK_EQ_U64(test, run_bench_state()->last_frame_hash[0], 5);
}

static void t_stop_submit_gate_closed(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(3, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    CHECK(test, run_bench_out_ended(2, 7, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 7);
}

static void t_stop_names_why_the_desk_did_not_type(ctest_t *test) {
    static const uint8_t why[][2] = {{GUEST_FAILED_STUCK_KEY, WORK_STOP_KEY_STUCK},
                                     {GUEST_FAILED_FOCUS_ELSEWHERE, WORK_STOP_FOCUS_MOVED},
                                     {GUEST_FAILED_WORD_NOT_SHOWN, WORK_STOP_WORD_NOT_SHOWN},
                                     {6, WORK_STOP_UNEXPECTED_SCREEN}};
    for (size_t index = 0; index < sizeof why / sizeof why[0]; index++) {
        run_step step;
        run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
        CHECK(test, run_bench_open());
        CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
        CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
        CHECK_EQ_I64(test, run_bench_driver_refused(why[index][0]), EVTEST_OK);
        CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), why[index][1]);
    }
}

CTEST_SUITE("run_stops",
            {"stop_names_why_the_desk_did_not_type", t_stop_names_why_the_desk_did_not_type},
            {"stop_landmark_failed", t_stop_landmark_failed},
            {"stop_unexpected_screen", t_stop_unexpected_screen},
            {"stop_preview_differs", t_stop_preview_differs},
            {"stop_cap_reached", t_stop_cap_reached},
            {"stop_person_at_console", t_stop_person_at_console},
            {"stop_verifier_unavailable", t_stop_verifier_unavailable},
            {"stop_verifier_bad_reply_counts_unavailable", t_stop_verifier_bad_reply_counts_unavailable},
            {"stop_verifier_refused", t_stop_verifier_refused},
            {"stop_verifier_refused_at_submit_is_unknown", t_stop_verifier_refused_at_submit_is_unknown},
            {"stop_submit_gate_closed", t_stop_submit_gate_closed})
