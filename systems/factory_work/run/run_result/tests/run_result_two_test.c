#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_result/tests/result_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { FIRST = 11, SECOND = 12, ENDS = 5 };

static void two_removing(ctest_t *test) {
    CHECK(test, result_bench_open());
    CHECK_EQ_U64(test, result_bench_cut_short(FIRST, RUN_AGENT_CAUSE_LOST), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_cut_short(SECOND, RUN_AGENT_CAUSE_LOST), EVTEST_OK);
}

static uint64_t clear_of(uint32_t slot) {
    return result_bench_table()->slots[slot].clear_id;
}

static void t_two_removals_at_one_start_have_two_ids(ctest_t *test) {
    uint64_t first;
    uint64_t second;
    two_removing(test);
    CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 2u);
    first = clear_of(0u);
    second = clear_of(1u);
    CHECK(test, first != second);
    CHECK_EQ_U64(test, result_bench_step_exit(first, 0), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_table()->slots[0].state, RUN_RESULT_SLOT_WAITING);
    CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_REMOVING);
    CHECK_EQ_U64(test, result_bench_step_exit(second, 0), EVTEST_OK);
    CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_WAITING);
    CHECK_EQ_U64(test, result_bench_kinds(RUN_PATCH_FAILED), 0u);
}

static void t_an_end_of_a_removal_sent_at_a_start_also_sends_the_queued_one(ctest_t *test) {
    static const uint16_t ends[ENDS] = {RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN,
                                        RUN_PROC_START_REFUSED};
    for (uint32_t index = 0; index < ENDS; index++) {
        two_removing(test);
        CHECK_EQ_U64(test, result_bench_restart(), EVTEST_OK);
        CHECK_EQ_U64(test, result_bench_refused_step(clear_of(1u), RUN_REFUSED_AT_CAPACITY), EVTEST_OK);
        CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_QUEUED);
        CHECK_EQ_U64(test, result_bench_other_end(ends[index], clear_of(0u)), EVTEST_OK);
        CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 2u);
        CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_REMOVING);
    }
}

static void t_a_second_run_of_a_task_is_refused(ctest_t *test) {
    static const uint64_t tasks[] = {7u, 0u};
    for (uint32_t index = 0; index < sizeof tasks / sizeof tasks[0]; index++) {
        run_patch_failed failed = {0};
        CHECK(test, result_bench_open());
        CHECK_EQ_U64(test, result_bench_cut_short_of(FIRST, tasks[index]), EVTEST_OK);
        CHECK_EQ_U64(test, result_bench_cut_short_of(SECOND, tasks[index]), EVTEST_OK);
        CHECK(test, result_bench_failed(&failed));
        CHECK_EQ_U64(test, failed.run_id, SECOND);
        CHECK_EQ_U64(test, failed.reason, RUN_RESULT_WHY_BAD);
        CHECK_EQ_U64(test, result_bench_kinds(RUN_WANTED), 0u);
        CHECK_EQ_U64(test, result_bench_table()->slots[1].state, RUN_RESULT_SLOT_FREE);
    }
}

CTEST_SUITE("run_result_two",
            {"two_removals_at_one_start_have_two_ids", t_two_removals_at_one_start_have_two_ids},
            {"an_end_of_a_removal_sent_at_a_start_also_sends_the_queued_one",
             t_an_end_of_a_removal_sent_at_a_start_also_sends_the_queued_one},
            {"a_second_run_of_a_task_is_refused", t_a_second_run_of_a_task_is_refused})
