#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_issues/tests/list_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

static uint64_t asked;

static bool ready(void) {
    if (!list_bench_open() || list_bench_start() != EVTEST_OK) return false;
    asked = list_bench_book()->step_id;
    return asked != 0u;
}

static evtest_rc end(uint16_t kind) {
    return list_bench_end(kind, asked);
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = list_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_issues_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing})
