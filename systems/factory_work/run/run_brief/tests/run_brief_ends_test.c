#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_brief/tests/brief_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { RUN = 1000 };

static bool ready(void) {
    return brief_bench_open() && brief_bench_want(RUN, BRIEF_BENCH_ISSUE) == EVTEST_OK;
}

static evtest_rc end(uint16_t kind) {
    return brief_bench_end(kind, brief_step_id(RUN, BRIEF_STEP_ISSUE));
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = brief_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static bool restarted(void) {
    return ready() && brief_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = brief_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_brief_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing},
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice})
