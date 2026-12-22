#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_container/tests/container_bench.h"

static void t_a_restart_sends_no_kill_for_any_run(ctest_t *test) {
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_STARTED, 1000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_want(1001u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 0u);
    CHECK_EQ_U64(test, container_bench_slot(1000u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, container_bench_slot(1001u)->state, RUN_STATE_UNKNOWN);
}

static void t_a_restart_with_no_open_run_sends_nothing(ctest_t *test) {
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_EXITED, 1000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 0u);
}

CTEST_SUITE("run_container_restart",
            {"a_restart_sends_no_kill_for_any_run", t_a_restart_sends_no_kill_for_any_run},
            {"a_restart_with_no_open_run_sends_nothing", t_a_restart_with_no_open_run_sends_nothing})
