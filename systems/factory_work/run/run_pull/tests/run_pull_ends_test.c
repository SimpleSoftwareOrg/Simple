#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { RUN = 1000, ISSUE = 42, PULL = 77, FIRST_WAIT_S = 30 };

static uint64_t asked;

static bool ready(void) {
    if (!pull_bench_open() || pull_bench_published(RUN, ISSUE, PULL) != EVTEST_OK) return false;
    if (!pull_bench_asks_after(FIRST_WAIT_S)) return false;
    asked = pull_bench_asking_step();
    return asked != 0u;
}

static evtest_rc end(uint16_t kind) {
    return pull_bench_end(kind, asked);
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = pull_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static bool restarted(void) {
    return ready() && pull_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = pull_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_pull_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing},
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice})
