#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_issues/tests/issues_bench.h"
#include "systems/factory_work/run/steps/steps.h"

static const char two_rows[] = "5\tfive\n60\tsixty\n";

static uint64_t step_of(void) {
    return issues_bench_book()->step_id;
}

static void open_listed(ctest_t *test) {
    CHECK(test, issues_bench_open());
    CHECK_EQ_I64(test, issues_bench_start(), EVTEST_OK);
    CHECK_EQ_I64(test, issues_bench_output(step_of(), PROC_STREAM_STDOUT, two_rows), EVTEST_OK);
    CHECK_EQ_I64(test, issues_bench_exit(step_of(), 0, 1u), EVTEST_OK);
}

static void t_the_first_start_asks_once(ctest_t *test) {
    run_wanted want;
    memset(&want, 0, sizeof want);
    CHECK(test, issues_bench_open());
    CHECK_EQ_I64(test, issues_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_ISSUES_WANTED), 1u);
    CHECK(test, issues_bench_wanted(&want, "gh-issuesgh"));
    CHECK_EQ_U64(test, want.run_id, step_of());
    CHECK_EQ_U64(test, steps_field(want.run_id), STEPS_ISSUES);
    CHECK_EQ_U64(test, want.arg_count, 0u);
    CHECK_EQ_U64(test, want.wall_limit_ms, RUN_ISSUES_STEP_WALL_MS);
    CHECK_EQ_I64(test, issues_bench_ask(), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, issues_bench_book()->asking, 1u);
}

static void t_the_list_is_read_and_kept(ctest_t *test) {
    const run_issues_book *book = issues_bench_book();
    open_listed(test);
    CHECK_EQ_U64(test, book->count, 2u);
    CHECK_EQ_MEM(test, book->text, book->text_bytes, two_rows, sizeof two_rows - 1u);
    CHECK_EQ_U64(test, book->asking, 0u);
    CHECK(test, book->at_us > 0);
    CHECK_EQ_I64(test, issues_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_ISSUES_WANTED), 0u);
    CHECK_EQ_I64(test, issues_bench_refold(), EVTEST_OK);
}

static void t_the_same_step_runs_twice(ctest_t *test) {
    uint64_t first;
    open_listed(test);
    first = step_of();
    CHECK_EQ_I64(test, issues_bench_ask(), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_WANTED), 1u);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_REFUSED), 0u);
    CHECK(test, step_of() != first);
    CHECK_EQ_I64(test, issues_bench_output(first, PROC_STREAM_STDOUT, "9\tstale\n"), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_ISSUES_LISTED), 0u);
    CHECK_EQ_I64(test, issues_bench_output(step_of(), PROC_STREAM_STDERR, "9\tnoise\n"), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_ISSUES_LISTED), 0u);
    CHECK_EQ_I64(test, issues_bench_output(step_of(), PROC_STREAM_STDOUT, "7\tseven\n"), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_ISSUES_LISTED), 1u);
    CHECK_EQ_I64(test, issues_bench_exit(step_of(), 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_book()->count, 1u);
}

static void t_a_silent_program_lists_nothing(ctest_t *test) {
    open_listed(test);
    CHECK_EQ_I64(test, issues_bench_ask(), EVTEST_OK);
    CHECK_EQ_I64(test, issues_bench_exit(step_of(), 0, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_ISSUES_LISTED), 1u);
    CHECK_EQ_U64(test, issues_bench_book()->count, 0u);
    CHECK_EQ_U64(test, issues_bench_book()->asking, 0u);
}

static void t_a_failure_keeps_the_old_list(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED};
    static const uint8_t reasons[] = {RUN_WHY_ENDED, RUN_WHY_ENDED, RUN_WHY_ENDED, RUN_WHY_REFUSED};
    open_listed(test);
    for (uint32_t index = 0; index < 4u; index++) {
        CHECK_EQ_I64(test, issues_bench_ask(), EVTEST_OK);
        CHECK_EQ_I64(test, issues_bench_end(kinds[index], step_of()), EVTEST_OK);
        CHECK(test, issues_bench_failed(reasons[index]));
    }
    CHECK_EQ_I64(test, issues_bench_ask(), EVTEST_OK);
    CHECK_EQ_I64(test, issues_bench_exit(step_of(), 1, 0u), EVTEST_OK);
    CHECK(test, issues_bench_failed(RUN_WHY_EXIT));
    CHECK_EQ_U64(test, issues_bench_book()->reason, RUN_WHY_EXIT);
    CHECK_EQ_U64(test, issues_bench_book()->count, 2u);
    CHECK_EQ_U64(test, issues_bench_book()->asking, 0u);
}

static void t_a_restart_ends_the_lost_step(ctest_t *test) {
    CHECK(test, issues_bench_open());
    CHECK_EQ_I64(test, issues_bench_start(), EVTEST_OK);
    CHECK_EQ_I64(test, issues_bench_start(), EVTEST_OK);
    CHECK(test, issues_bench_failed(RUN_WHY_ENDED));
    CHECK_EQ_U64(test, issues_bench_book()->asking, 0u);
    CHECK_EQ_I64(test, issues_bench_ask(), EVTEST_OK);
    CHECK_EQ_U64(test, issues_bench_kinds(RUN_WANTED), 1u);
    CHECK(test, !run_issues_mine(NULL, 1u));
    CHECK_EQ_U64(test, run_issues_text(NULL).len, 0u);
}

CTEST_SUITE("run_issues",
            {"the_first_start_asks_once", t_the_first_start_asks_once},
            {"the_list_is_read_and_kept", t_the_list_is_read_and_kept},
            {"the_same_step_runs_twice", t_the_same_step_runs_twice},
            {"a_silent_program_lists_nothing", t_a_silent_program_lists_nothing},
            {"a_failure_keeps_the_old_list", t_a_failure_keeps_the_old_list},
            {"a_restart_ends_the_lost_step", t_a_restart_ends_the_lost_step})
