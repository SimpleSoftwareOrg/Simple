#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"

enum { RUN = 1000, PULL = 77, FIRST_S = 30, PENDING_S = 60, SETTLED_S = 300, STALL_S = 3000, SOON = 5 };

static const char clear_line[] = "OPEN 14 14 0 MERGEABLE\n";
static const char conflict_line[] = "OPEN 14 14 0 CONFLICTING\n";
static const char unknown_line[] = "OPEN 14 14 0 UNKNOWN\n";

static bool asked(void) {
    if (!pull_bench_open() || pull_bench_published(RUN, 42u, PULL) != EVTEST_OK) return false;
    return pull_bench_asks_after(FIRST_S);
}

static bool answer(const char *text, uint32_t counts, uint32_t merges) {
    uint64_t step = pull_bench_asking_step();
    if (pull_bench_output(step, text) != EVTEST_OK) return false;
    if (pull_bench_kinds(RUN_PULL_SEEN) != counts || pull_bench_kinds(RUN_PULL_MERGE) != merges) return false;
    return pull_bench_exit(step, 0, 1u) == EVTEST_OK;
}

static bool told(uint8_t merge) {
    run_pull_merge want = {.run_id = RUN, .pull = PULL, .merge = merge};
    return pull_bench_has(RUN_PULL_MERGE, &want, sizeof want);
}

static void t_a_conflict_is_told_once_beside_green_checks(ctest_t *test) {
    CHECK(test, asked());
    CHECK_EQ_I64(test, pull_bench_output(pull_bench_asking_step(), conflict_line), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 1u);
    CHECK(test, told(RUN_MERGE_CONFLICT));
    CHECK_EQ_I64(test, pull_bench_exit(pull_bench_asking_step(), 0, 1u), EVTEST_OK);
    CHECK(test, pull_bench_asks_after(SETTLED_S));
    CHECK(test, answer(conflict_line, 0u, 0u));
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->seen.merge, PULL_MERGE_CONFLICT);
}

static void t_a_solved_conflict_is_told_without_new_counts(ctest_t *test) {
    CHECK(test, asked() && answer(conflict_line, 1u, 1u) && pull_bench_asks_after(SETTLED_S));
    CHECK_EQ_I64(test, pull_bench_output(pull_bench_asking_step(), clear_line), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_PULL_SEEN), 0u);
    CHECK(test, told(RUN_MERGE_CLEAR));
}

static void t_new_counts_do_not_tell_the_merge_again(ctest_t *test) {
    CHECK(test, asked() && answer("OPEN 14 1 13 CONFLICTING\n", 1u, 1u) && pull_bench_asks_after(PENDING_S));
    CHECK(test, answer(conflict_line, 1u, 0u));
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->seen.merge, PULL_MERGE_CONFLICT);
}

static void t_an_unknown_merge_is_asked_again_in_a_minute(ctest_t *test) {
    CHECK(test, asked() && answer(clear_line, 1u, 1u) && pull_bench_asks_after(SETTLED_S));
    CHECK(test, answer(unknown_line, 0u, 1u) && pull_bench_asks_after(PENDING_S));
    CHECK(test, answer(unknown_line, 0u, 0u) && pull_bench_asks_after(PENDING_S));
    CHECK(test, answer(conflict_line, 0u, 1u) && pull_bench_asks_after(SETTLED_S));
}

static bool unknown_rounds(uint32_t rounds, uint32_t wait_s) {
    for (uint32_t index = 0; index < rounds; index++) {
        if (!answer(unknown_line, 0u, 0u) || !pull_bench_asks_after(wait_s)) return false;
    }
    return true;
}

static bool unknown_begins(void) {
    return asked() && answer(unknown_line, 1u, 1u) && pull_bench_asks_after(PENDING_S);
}

static void t_an_endless_unknown_is_asked_soon_five_times_only(ctest_t *test) {
    CHECK(test, unknown_begins());
    CHECK(test, unknown_rounds(SOON - 1u, PENDING_S));
    CHECK(test, unknown_rounds(SOON, SETTLED_S));
}

static void t_a_known_merge_starts_the_count_over(ctest_t *test) {
    CHECK(test, unknown_begins() && unknown_rounds(SOON - 1u, PENDING_S) && unknown_rounds(1u, SETTLED_S));
    CHECK(test, answer(clear_line, 0u, 1u) && pull_bench_asks_after(SETTLED_S));
    CHECK(test, answer(unknown_line, 0u, 1u) && pull_bench_asks_after(PENDING_S));
    CHECK(test, unknown_rounds(SOON - 1u, PENDING_S) && unknown_rounds(1u, SETTLED_S));
}

static void t_the_wait_after_an_unknown_merge_is_full(ctest_t *test) {
    CHECK(test, asked() && answer(unknown_line, 1u, 1u));
    CHECK_EQ_I64(test, pull_bench_tick(STALL_S, STALL_S), EVTEST_OK);
    CHECK_EQ_U64(test, pull_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_U64(test, pull_bench_slot(RUN)->left_s, PENDING_S);
}

static void t_a_merged_pull_and_a_short_line_tell_no_merge(ctest_t *test) {
    CHECK(test, asked() && answer("OPEN 14 14 0\n", 1u, 0u) && pull_bench_asks_after(SETTLED_S));
    CHECK(test, answer("MERGED 14 14 0 UNKNOWN\n", 1u, 0u));
    CHECK_EQ_U64(test, run_pull_need(pull_bench_table()).seconds, 0u);
}

static void t_a_refold_keeps_the_merge(ctest_t *test) {
    static run_pull_table before;
    CHECK(test, asked() && answer(conflict_line, 1u, 1u));
    memcpy(&before, pull_bench_table(), sizeof before);
    CHECK_EQ_I64(test, pull_bench_refold(), EVTEST_OK);
    CHECK(test, memcmp(&before, pull_bench_table(), sizeof before) == 0);
}

CTEST_SUITE("run_pull_merge",
            {"a_conflict_is_told_once_beside_green_checks", t_a_conflict_is_told_once_beside_green_checks},
            {"a_solved_conflict_is_told_without_new_counts", t_a_solved_conflict_is_told_without_new_counts},
            {"new_counts_do_not_tell_the_merge_again", t_new_counts_do_not_tell_the_merge_again},
            {"an_unknown_merge_is_asked_again_in_a_minute", t_an_unknown_merge_is_asked_again_in_a_minute},
            {"an_endless_unknown_is_asked_soon_five_times_only", t_an_endless_unknown_is_asked_soon_five_times_only},
            {"a_known_merge_starts_the_count_over", t_a_known_merge_starts_the_count_over},
            {"the_wait_after_an_unknown_merge_is_full", t_the_wait_after_an_unknown_merge_is_full},
            {"a_merged_pull_and_a_short_line_tell_no_merge", t_a_merged_pull_and_a_short_line_tell_no_merge},
            {"a_refold_keeps_the_merge", t_a_refold_keeps_the_merge})
