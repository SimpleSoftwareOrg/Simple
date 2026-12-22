#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"

static void t_type_step_waits_for_input_done_before_capture(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_TYPE, 0, 10);
    memcpy(step.text_ref, "title", 5u);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_SCREEN_WANTED));
    CHECK(test, !run_input_is_done(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(RUN_BENCH_FOREIGN_SCREEN_WANTED));
    CHECK_EQ_I64(test, run_bench_frame(5, 0), EVTEST_OK);
    CHECK(test, !run_bench_has_output_kind(WORK_VERIFY_ASKED));
    CHECK_EQ_I64(test, run_bench_input_done(7), EVTEST_OK);
    CHECK(test, run_input_is_done(run_bench_state()));
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_SCREEN_WANTED));
    CHECK_EQ_U64(test, run_current_phase(run_bench_state()), 2);
    CHECK_EQ_I64(test, run_bench_frame(6, 0), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(WORK_VERIFY_ASKED));
}

static void t_verify_timeout_default_and_setting(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 30);
    CHECK(test, run_bench_open());
    CHECK_EQ_U64(test, run_verify_timeout_limit(run_bench_state()), 5);
    CHECK_EQ_I64(test, run_bench_verify_timeout_set(0), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(6));
    CHECK_EQ_U64(test, run_verify_timeout_limit(run_bench_state()), 5);
    CHECK_EQ_I64(test, run_bench_verify_timeout_set(61), EVTEST_OK);
    CHECK(test, run_bench_out_rejected(6));
    CHECK_EQ_I64(test, run_bench_verify_timeout_set(3), EVTEST_OK);
    CHECK_EQ_U64(test, run_verify_timeout_limit(run_bench_state()), 3);
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_frame(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(2), EVTEST_OK);
    CHECK(test, run_is_active(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_tick(1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 6, 2));
    CHECK_EQ_U64(test, run_last_stop_reason(run_bench_state()), 6);
}

static void t_monitor_down_and_vm_event_stop_run(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 30);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_monitor_down(1, 2), EVTEST_OK);
    CHECK(test, run_monitor_is_down(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 8, 2));
    CHECK_EQ_I64(test, run_bench_monitor_up(2), EVTEST_OK);
    CHECK(test, !run_monitor_is_down(run_bench_state()));
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_monitor_down(2, 1), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 8, 2));
    CHECK_EQ_I64(test, run_bench_monitor_up(3), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_vm_event(3, 3), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 9, 2));
}

static void t_clock_tick_fresh_guard_and_legacy_fold(ctest_t *test) {
    run_step step;
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLOCK_WAKE));
    CHECK_EQ_I64(test, run_bench_clock_tick(10, 9), EVTEST_OK);
    CHECK_EQ_U64(test, run_step_wait_ticks(run_bench_state()), 1);
    CHECK(test, run_bench_has_output_kind(RUN_BENCH_FOREIGN_CLOCK_WAKE));
    CHECK_EQ_I64(test, run_bench_frame(5, 0), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_clock_tick(20, 9), EVTEST_OK);
    CHECK_EQ_U64(test, run_verify_wait_ticks(run_bench_state()), 1);
    CHECK_EQ_I64(test, run_bench_tick(4), EVTEST_OK);
    CHECK(test, run_bench_out_ended(2, 6, 2));
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    run_step step;
    evtest_idle_clock clock = {.time_us = 1000000, .tick_kind = RUN_BENCH_FOREIGN_CLOCK_TICK, .wake_kind = RUN_BENCH_FOREIGN_CLOCK_WAKE};
    run_bench_make_step(&step, WORK_STEP_WAIT, 0, 10);
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_load(&step, 1, 0, 100), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0, 17), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_kit_idle(run_bench_kit(), &clock), EVTEST_IDLE_OK);
}

CTEST_SUITE("run_life",
            {"type_step_waits_for_input_done_before_capture", t_type_step_waits_for_input_done_before_capture},
            {"verify_timeout_default_and_setting", t_verify_timeout_default_and_setting},
            {"monitor_down_and_vm_event_stop_run", t_monitor_down_and_vm_event_stop_run},
            {"clock_tick_fresh_guard_and_legacy_fold", t_clock_tick_fresh_guard_and_legacy_fold},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time})
