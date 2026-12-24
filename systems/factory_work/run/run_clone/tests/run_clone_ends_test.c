#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_clone/tests/clone_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { RUN = 1000 };

static bool ready(void) {
    return clone_bench_open() && clone_bench_want(RUN, NULL) == EVTEST_OK;
}

static evtest_rc end(uint16_t kind) {
    return clone_bench_end(kind, clone_step_id(RUN, CLONE_STEP_COPY));
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = clone_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static bool restarted(void) {
    return ready() && clone_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = clone_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_clone_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing},
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice})
