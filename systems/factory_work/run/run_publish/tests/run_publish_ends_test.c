#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_publish/tests/publish_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"
#include "systems/factory_work/run/steps/steps.h"

enum { RUN = 1000 };

static const char patch[] = "diff --git a/README.md b/README.md\nindex 1111111111111111111111111111111111111111.."
                            "2222222222222222222222222222222222222222 100644\n--- a/README.md\n+++ b/README.md\n"
                            "@@ -1 +1 @@\n-one\n+two\n";

static uint64_t id_of(uint8_t step) {
    return steps_id(publish_bench_seq(), (STEPS_PUBLISH_FIRST + step) & UINT8_MAX);
}

static bool ready(void) {
    run_publish_wanted want;
    if (!publish_bench_open()) return false;
    want = publish_bench_order(RUN, patch);
    if (publish_bench_want(&want) != EVTEST_OK) return false;
    if (publish_bench_stored(id_of(PUBLISH_STEP_REQUEST), IO_STORED_OK, PUBLISH_BENCH_REQUEST_FILL) != EVTEST_OK) return false;
    return publish_bench_stored(id_of(PUBLISH_STEP_MESSAGE), IO_STORED_OK, PUBLISH_BENCH_MESSAGE_FILL) == EVTEST_OK;
}

static evtest_rc end(uint16_t kind) {
    return publish_bench_end(kind, id_of(PUBLISH_STEP_SCAN));
}

static void t_a_second_end_of_one_child_changes_nothing(ctest_t *test) {
    static const ends_case one = {.ready = ready, .end = end, .view = publish_bench_view};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static bool restarted(void) {
    return ready() && publish_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = publish_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

CTEST_SUITE("run_publish_ends",
            {"a_second_end_of_one_child_changes_nothing", t_a_second_end_of_one_child_changes_nothing},
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice})
