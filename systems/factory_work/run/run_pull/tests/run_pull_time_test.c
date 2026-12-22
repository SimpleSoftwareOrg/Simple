#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"

enum { RUN = 1000, PULL = 77, IDLE_S = 90000, FIRST_S = 30, PENDING_S = 60, STALL_S = 500 };

static const char pending_line[] = "OPEN 5 3 2\n";

static bool published_and_asked(void) {
    if (!pull_bench_open() || pull_bench_published(RUN, 42u, PULL) != EVTEST_OK) return false;
    if (!pull_bench_asks_after(FIRST_S)) return false;
    return pull_bench_asking_step() != 0u;
}

static void t_a_pull_published_after_idle_hours_is_followed(ctest_t *test) {
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(RUN, 42u, PULL), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(IDLE_S, IDLE_S), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->life_s, RUN_PULL_LIFE_S);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->left_s, FIRST_S);
    CHECK_EQ_I64(test, pull_bench_tick(FIRST_S - 2u, IDLE_S + FIRST_S - 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, pull_bench_tick(0u, IDLE_S + FIRST_S), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    uint64_t step;
    CHECK(test, pull_bench_open());
    CHECK_EQ_I64(test, pull_bench_published(RUN, 42u, PULL), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_idle(), EVTEST_IDLE_OK);
    step = pull_bench_asking_step();
    CHECK_EQ_I64(test, pull_bench_output(step, pending_line), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_idle(), EVTEST_IDLE_OK);
    CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_TIMED_OUT, pull_bench_asking_step()), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_idle(), EVTEST_IDLE_OK);
}

static void t_the_wait_after_an_answer_is_full_and_the_life_goes_on(ctest_t *test) {
    uint64_t step;
    uint32_t life_s;
    CHECK(test, published_and_asked());
    step = pull_bench_asking_step();
    life_s = pull_bench_slot(RUN)->life_s;
    CHECK_EQ_I64(test, pull_bench_output(step, pending_line), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(STALL_S - 1u, 1000u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->left_s, PENDING_S);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->life_s, life_s - STALL_S);
}

static void t_the_wait_after_a_miss_is_full(ctest_t *test) {
    CHECK(test, published_and_asked());
    CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_TIMED_OUT, pull_bench_asking_step()), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(STALL_S, 1000u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->left_s, PENDING_S);
}

static void t_a_stall_in_the_wait_asks_at_once(ctest_t *test) {
    CHECK(test, published_and_asked());
    CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_KILLED, pull_bench_asking_step()), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(0u, 1000u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(STALL_S, 1501u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 1u);
}

static void t_a_day_of_waiting_ends_the_questions(ctest_t *test) {
    CHECK(test, published_and_asked());
    CHECK_EQ_I64(test, pull_bench_end(RUN_PROC_KILLED, pull_bench_asking_step()), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(RUN_PULL_LIFE_S, 90000u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, !run_pull_waiting(pull_bench_slot(RUN)));
    CHECK_EQ_U64(test, run_pull_need(pull_bench_table()).seconds, 0u);
}

CTEST_SUITE("run_pull_time",
            {"a_pull_published_after_idle_hours_is_followed", t_a_pull_published_after_idle_hours_is_followed},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time},
            {"the_wait_after_an_answer_is_full_and_the_life_goes_on",
             t_the_wait_after_an_answer_is_full_and_the_life_goes_on},
            {"the_wait_after_a_miss_is_full", t_the_wait_after_a_miss_is_full},
            {"a_stall_in_the_wait_asks_at_once", t_a_stall_in_the_wait_asks_at_once},
            {"a_day_of_waiting_ends_the_questions", t_a_day_of_waiting_ends_the_questions})
