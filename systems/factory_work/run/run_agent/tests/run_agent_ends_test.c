#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_agent/tests/agent_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { RUN = 1000 };

static const char started[] = "{\"type\":\"step_start\"}\n";

static bool ready(void) {
    if (!agent_bench_open() || agent_bench_want(RUN) != EVTEST_OK) return false;
    return agent_bench_chunk(RUN, 0u, started, sizeof started - 1u) == EVTEST_OK;
}

static evtest_rc end(uint16_t kind) {
    return agent_bench_end(kind, RUN, 0u);
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = agent_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_agent_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing})
