#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/tests/guardbench.h"

static void t_quiet_after_ten_minutes(ctest_t *test) {
    int64_t last_us;
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_minutes(2));
    last_us = guardbench_now_us;
    CHECK(test, guardbench_refuse_often(0, 2) && guardbench_seconds(600));
    CHECK_EQ_U64(test, guardbench_told.quiet, 0);
    CHECK(test, guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_told.quiet, 1);
    CHECK_EQ_U64(test, guardbench_told.last_quiet.count, 5);
    CHECK_EQ_I64(test, guardbench_told.last_quiet.last_us, last_us);
    CHECK(test, guardbench_minutes(30));
    CHECK_EQ_U64(test, guardbench_told.quiet, 1);
}

static void t_both_reports_say_which_system_they_are_of(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_minutes(11));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.quiet, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.system, GUARDBENCH_SYSTEM);
    CHECK_EQ_U64(test, guardbench_told.last_quiet.system, GUARDBENCH_SYSTEM);
}

static void t_after_the_quiet_it_is_ready_again(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_minutes(11));
    CHECK_EQ_U64(test, guardbench_told.quiet, 1);
    CHECK(test, guardbench_refuse_often(1, 2) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK(test, guardbench_refuse_often(1, 1) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 2);
    CHECK_EQ_U64(test, guardbench_told.last_many.kind, GUARDBENCH_ASK + 1);
    CHECK(test, guardbench_minutes(10));
    CHECK_EQ_U64(test, guardbench_told.quiet, 2);
    CHECK_EQ_U64(test, guardbench_told.last_quiet.count, 3);
}

static void t_two_refused_steps_end_without_a_word(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 2) && guardbench_minutes(10));
    CHECK_EQ_U64(test, guardbench_counts()->episode, 2);
    CHECK_EQ_U64(test, guardbench_recent(0), 2);
    CHECK(test, guardbench_seconds(60));
    CHECK_EQ_U64(test, guardbench_counts()->episode, 0);
    CHECK_EQ_U64(test, guardbench_recent(0), 0);
    CHECK_EQ_U64(test, guardbench_row(0)->total, 2);
    CHECK_EQ_U64(test, guardbench_told.many + guardbench_told.quiet, 0);
}

static void t_a_steady_drip_is_never_quiet(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3));
    for (uint32_t index = 0; index < 5; index++) CHECK(test, guardbench_minutes(10) && guardbench_refuse_often(0, 1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.quiet, 0);
    CHECK_EQ_U64(test, guardbench_counts()->episode, 8);
}

static void t_a_wait_after_idle_time_keeps_its_ten_minutes(ctest_t *test) {
    evtest_idle_clock clock = {.tick_kind = GUARDBENCH_TICK, .wake_kind = GUARDBENCH_WAKE};
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_minutes(1) && guardbench_refuse_often(0, 1));
    clock.time_us = guardbench_now_us;
    CHECK_EQ_I64(test, evtest_kit_idle(&guardbench_kit, &clock), EVTEST_IDLE_OK);
}

static void t_a_quiet_in_a_refused_step_waits_ten_more_minutes(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 3) && guardbench_minutes(10));
    CHECK(test, guardbench_refuse_tick(STEPGUARD_LOOK_S - 1));
    CHECK(test, guardbench_minutes(10));
    CHECK_EQ_U64(test, guardbench_told.quiet, 0);
    CHECK(test, guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.quiet, 1);
    CHECK_EQ_U64(test, guardbench_told.last_quiet.count, 4);
}

CTEST_SUITE("stepguard_quiet",
            {"quiet_after_ten_minutes", t_quiet_after_ten_minutes},
            {"both_reports_say_which_system_they_are_of", t_both_reports_say_which_system_they_are_of},
            {"after_the_quiet_it_is_ready_again", t_after_the_quiet_it_is_ready_again},
            {"two_refused_steps_end_without_a_word", t_two_refused_steps_end_without_a_word},
            {"a_steady_drip_is_never_quiet", t_a_steady_drip_is_never_quiet},
            {"a_wait_after_idle_time_keeps_its_ten_minutes", t_a_wait_after_idle_time_keeps_its_ten_minutes},
            {"a_quiet_in_a_refused_step_waits_ten_more_minutes", t_a_quiet_in_a_refused_step_waits_ten_more_minutes})
