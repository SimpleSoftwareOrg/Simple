#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"

enum { RUN = 1000, PULL = 77, FIRST_S = 30, PENDING_S = 60, HUGE_BYTES = 262144, QUESTIONS = 40 };

static char huge[HUGE_BYTES + 1];

static const char *const malformed[] = {"\n", "null\n", "OPEN 5 3\n", "OPEN 5 3 2\nOPEN 5 3 2\n", "OPEN 5 6 0\n",
                                        "{\"state\":\"OPEN\"}\n"};

static bool asked(void) {
    if (!pull_bench_open() || pull_bench_published(RUN, 42u, PULL) != EVTEST_OK) return false;
    return pull_bench_asks_after(FIRST_S);
}

static bool answered(const char *text) {
    uint64_t step = pull_bench_asking_step();
    bool told;
    if (pull_bench_output(step, text) != EVTEST_OK) return false;
    told = pull_bench_kinds(RUN_PULL_SEEN) == 1u;
    return pull_bench_exit(step, 0, 1u) == EVTEST_OK && told;
}

static void t_a_malformed_answer_changes_nothing_and_is_asked_again(ctest_t *test) {
    CHECK(test, asked());
    for (uint32_t index = 0; index < sizeof malformed / sizeof malformed[0]; index++) {
        CHECK(test, !answered(malformed[index]));
        CHECK_EQ_U64(test, pull_bench_slot(RUN)->has, 0u);
        CHECK_EQ_U64(test, pull_bench_slot(RUN)->misses, 0u);
        CHECK(test, pull_bench_asks_after(PENDING_S));
    }
    CHECK(test, answered("OPEN 5 3 2\n"));
}

static void t_a_huge_answer_is_a_miss(ctest_t *test) {
    uint64_t step;
    memset(huge, '9', HUGE_BYTES);
    memcpy(huge, "OPEN ", 5u);
    CHECK(test, asked());
    step = pull_bench_asking_step();
    CHECK_EQ_I64(test, pull_bench_output(step, huge), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 0u);
    CHECK_EQ_I64(test, pull_bench_output_stream(step, PROC_STREAM_STDOUT, 1u, "OPEN 1 1 0\n"), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 0u);
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 2u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->misses, 1u);
    CHECK(test, pull_bench_asks_after(PENDING_S));
}

static void t_a_rate_limit_is_a_miss_and_keeps_the_counts(ctest_t *test) {
    uint64_t step;
    CHECK(test, asked() && answered("OPEN 5 3 2\n") && pull_bench_asks_after(PENDING_S));
    step = pull_bench_asking_step();
    CHECK_EQ_I64(test, pull_bench_output_stream(step, PROC_STREAM_STDERR, 0u, "OPEN 9 9 0\n"), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 0u);
    CHECK_EQ_I64(test, pull_bench_exit(step, 1, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->misses, 1u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->seen.total, 5u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->seen.pending, 2u);
    CHECK(test, pull_bench_asks_after(PENDING_S));
}

static void t_a_pull_closed_by_hand_is_told_once_and_left(ctest_t *test) {
    CHECK(test, asked() && answered("CLOSED 5 3 0\n"));
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->seen.state, PULL_CLOSED);
    CHECK_EQ_U64(test, run_pull_need(pull_bench_table()).seconds, 0u);
    CHECK_EQ_I64(test, pull_bench_tick(PENDING_S, 200u), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_tick(FIRST_S, 300u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
}

static void t_checks_that_never_appear_are_told_once(ctest_t *test) {
    CHECK(test, asked() && answered("OPEN 0 0 0\n"));
    for (uint32_t question = 0; question < QUESTIONS; question++) {
        CHECK(test, pull_bench_asks_after(PENDING_S));
        CHECK(test, !answered("OPEN 0 0 0\n"));
        CHECK_EQ_U64(test, pull_bench_slot(RUN)->misses, 0u);
    }
    CHECK_EQ_U64(test, pull_bench_runs()->refused, 0u);
    CHECK(test, pull_bench_asks_after(PENDING_S) && answered("OPEN 3 0 3\n"));
}

static void t_four_live_runs_make_the_question_wait(ctest_t *test) {
    CHECK(test, pull_bench_open());
    for (uint64_t run = 1u; run <= RUN_KEEP_ACTIVE_MAX; run++) CHECK_EQ_I64(test, pull_bench_live(run), EVTEST_OK);
    CHECK_EQ_I64(test, pull_bench_published(RUN, 42u, PULL), EVTEST_OK);
    CHECK(test, pull_bench_asks_after(FIRST_S));
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_REFUSED), 1u);
    CHECK_EQ_U64(test, pull_bench_asking_step(), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->misses, 1u);
    CHECK_EQ_I64(test, pull_bench_exit(1u, 0, 0u), EVTEST_OK);
    CHECK(test, pull_bench_asks_after(PENDING_S));
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_REFUSED), 0u);
    CHECK(test, answered("OPEN 5 5 0\n"));
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->misses, 0u);
}

static void t_the_answer_for_an_evicted_pull_is_dropped(ctest_t *test) {
    uint64_t step;
    CHECK(test, asked());
    step = pull_bench_asking_step();
    for (uint32_t next = 1u; next <= RUN_PULL_SLOTS; next++) {
        CHECK_EQ_I64(test, pull_bench_published(RUN + next, 42u, PULL + next), EVTEST_OK);
    }
    CHECK(test, pull_bench_slot(RUN) == NULL);
    CHECK_EQ_I64(test, pull_bench_output(step, "OPEN 5 5 0\n"), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 0u);
    CHECK_EQ_I64(test, pull_bench_exit(step, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_slot(RUN + RUN_PULL_SLOTS)->left_s, FIRST_S);
    CHECK(test, pull_bench_asks_after(FIRST_S));
}

CTEST_SUITE("run_pull_odd",
            {"a_malformed_answer_changes_nothing_and_is_asked_again",
             t_a_malformed_answer_changes_nothing_and_is_asked_again},
            {"a_huge_answer_is_a_miss", t_a_huge_answer_is_a_miss},
            {"a_rate_limit_is_a_miss_and_keeps_the_counts", t_a_rate_limit_is_a_miss_and_keeps_the_counts},
            {"a_pull_closed_by_hand_is_told_once_and_left", t_a_pull_closed_by_hand_is_told_once_and_left},
            {"checks_that_never_appear_are_told_once", t_checks_that_never_appear_are_told_once},
            {"four_live_runs_make_the_question_wait", t_four_live_runs_make_the_question_wait},
            {"the_answer_for_an_evicted_pull_is_dropped", t_the_answer_for_an_evicted_pull_is_dropped})
