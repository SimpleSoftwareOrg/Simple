#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_said/tests/said_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { RUN = 1000 };

static bool ready(void) {
    if (!said_bench_open() || said_bench_run(RUN) != EVTEST_OK) return false;
    return said_bench_chunk(RUN, PROC_STREAM_STDOUT, 0u) == EVTEST_OK;
}

static evtest_rc end(uint16_t kind) {
    return said_bench_end(kind, RUN, 1u);
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = said_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static bool restarted(void) {
    return ready() && said_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = said_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_said_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing},
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice})
