#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

static uint64_t asked;

static bool ready(void) {
    if (!disk_bench_open() || disk_bench_watch(RUN_DISK_WATCH_ON) != EVTEST_OK) return false;
    if (disk_bench_tick(0u, 1u) != EVTEST_OK) return false;
    asked = disk_bench_step_id();
    return asked != 0u;
}

static evtest_rc end(uint16_t kind) {
    return disk_bench_end(kind, asked);
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = disk_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static bool restarted(void) {
    return ready() && disk_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = disk_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_disk_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing},
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice})
