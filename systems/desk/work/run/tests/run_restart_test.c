#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static void assert_unknown_no_further_step(ctest_t *test) {
    CHECK_EQ_I64(test, evtest_kit_refold(run_bench_kit()), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_restart(), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLICK));
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_TYPE));
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_KEY));
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_SCREEN_WANTED));
    CHECK(test, !run_bench_has_output_kind(WORK_VERIFY_ASKED));
    CHECK(test, run_bench_out_ended(3, 0, 1));
    CHECK(test, !run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 6);
    CHECK_EQ_U64(test, run_last_result(run_bench_state()), 3);
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 0);
    CHECK_EQ_U64(test, run_last_next_action(run_bench_state()), 1);
}

static void t_restart_in_flight_at_act_ends_unknown(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), 1);
    assert_unknown_no_further_step(test);
}

static void t_restart_in_flight_at_capture_ends_unknown(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), 2);
    assert_unknown_no_further_step(test);
}

static void t_restart_in_flight_at_check_ends_unknown(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(21, 0), EVTEST_OK);
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), 3);
    assert_unknown_no_further_step(test);
}

static void t_restart_when_idle_emits_nothing(ctest_t *test) {
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    CHECK_EQ_U64(test, run_current_state(run_bench_state()), 0);
}

CTEST_SUITE("run_restart",
            {"restart_in_flight_at_act_ends_unknown", t_restart_in_flight_at_act_ends_unknown},
            {"restart_in_flight_at_capture_ends_unknown", t_restart_in_flight_at_capture_ends_unknown},
            {"restart_in_flight_at_check_ends_unknown", t_restart_in_flight_at_check_ends_unknown},
            {"restart_when_idle_emits_nothing", t_restart_when_idle_emits_nothing})
