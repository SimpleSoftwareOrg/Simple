#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static void t_step_limit_is_sixty_four(ctest_t *test) {
    static run_step steps[64];
    for (uint32_t index = 0; index < 64; index++) {
        run_bench_make_step(&steps[index], WORK_STEP_WAIT, 0, 10);
    }
    CHECK_EQ_U64(test, RUN_MAX_STEPS, 64);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 64, 63, 1000), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_current_step(run_bench_state()), 0);
}

static void t_wait_tick_cap_stops_run(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 2);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_step_wait_ticks(run_bench_state()), 1);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 4, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 4);
}

static void t_total_wait_budget_cap_stops_run(ctest_t *test) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_CLICK, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(steps, 2, 1, 3), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(2), EVTEST_OK);
    CHECK_EQ_U64(test, run_total_wait_ticks(run_bench_state()), 2);
    CHECK_EQ_I64(test, run_bench_input_done(1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 4, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 4);
}

static void t_step_cap_stops_run_before_extra_step(ctest_t *test) {
    run_step steps[3];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[1], WORK_STEP_WAIT, 0, 10);
    run_bench_make_step(&steps[2], WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load_capped(steps, 3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, run_steps_taken(run_bench_state()), 2);
    CHECK_EQ_I64(test, run_bench_frame(2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_YES, 1, 1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 4, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 4);
}

static void t_repeat_cap_retries_then_stops(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    step.max_repeats = 2;
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_U64(test, run_step_attempts(run_bench_state()), 2);
    CHECK_EQ_I64(test, run_bench_frame(2, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_answer(WORK_VERIFY_NO, 1, 0), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 4, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 4);
}

CTEST_SUITE("run_caps",
            {"step_limit_is_sixty_four", t_step_limit_is_sixty_four},
            {"wait_tick_cap_stops_run", t_wait_tick_cap_stops_run},
            {"total_wait_budget_cap_stops_run", t_total_wait_budget_cap_stops_run},
            {"step_cap_stops_run_before_extra_step", t_step_cap_stops_run_before_extra_step},
            {"repeat_cap_retries_then_stops", t_repeat_cap_retries_then_stops})
