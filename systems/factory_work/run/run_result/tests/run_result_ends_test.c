#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_result/tests/result_bench.h"
#include "systems/factory_work/run/run_keep/tests/ends_once.h"

enum { RUN = 1000 };

static bool ready(void) {
    return result_bench_open() && result_bench_ended(RUN) == EVTEST_OK;
}

static evtest_rc end(uint16_t kind) {
    return result_bench_end(kind, RUN);
}

static bool restarted(void) {
    return ready() && result_bench_restart() == EVTEST_OK;
}

static void t_the_ends_after_a_restart_change_nothing_twice(ctest_t *test) {
    static const ends_case one = {.ready = restarted, .end = end, .view = result_bench_view, .settled = true};
    CHECK_EQ_U64(test, ends_once(&one), ENDS_ONCE);
}

static void t_a_good_patch_without_a_report_is_ready(ctest_t *test) {
    static const char patch[] = "diff --git a/a.txt b/a.txt\nnew file mode 100644\n--- /dev/null\n+++ b/a.txt\n@@ -0,0 +1 @@\n+x\n";
    static char rows[64];
    run_patch_ready told = {0};
    CHECK(test, ready());
    CHECK_EQ_U64(test, result_bench_output(RUN, (result_bench_piece){PROC_STREAM_STDOUT, 0, patch, sizeof patch - 1u}), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_exit(RUN, 0, false), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_scanned(RUN, 0), EVTEST_OK);
    CHECK(test, result_bench_ready(&told, rows, sizeof rows));
    CHECK(test, told.run_id == RUN && told.verdict == RUN_PATCH_GOOD && told.files == 1u && told.has_report == 0u);
}

CTEST_SUITE("run_result_ends",
            {"the_ends_after_a_restart_change_nothing_twice", t_the_ends_after_a_restart_change_nothing_twice},
            {"a_good_patch_without_a_report_is_ready", t_a_good_patch_without_a_report_is_ready})
