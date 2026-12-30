#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

static void t_the_same_key_twice_is_one_wait(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked asked = {.run = 1, .key = 77, .about = 10, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked other = {.run = 2, .key = 77, .about = 10, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&asked));
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 1);
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 1)), 1);
    CHECK(test, waits_bench_ask(&other));
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 2)), 1);
    CHECK(test, waits_bench_answer(10, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 2);
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 2);
    CHECK(test, waits_bench_folds_again());
}

static void t_key_zero_is_deduplicated(ctest_t *test) {
    uint64_t seq = 0;
    crew_wait_asked asked = {.run = 4, .key = 0, .about = 20, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    CHECK(test, waits_bench_ask(&asked));
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 4)), 1);
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 1);
    CHECK(test, waits_bench_answer(20, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_ask(&asked));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 2);
    CHECK(test, waits_bench_folds_again());
}

static void check_refused(ctest_t *test, uint64_t run, uint64_t key) {
    crew_wait_over over = {0};
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.run, run);
    CHECK_EQ_U64(test, over.key, key);
    CHECK_EQ_U64(test, over.why, CREW_WAIT_GONE);
    CHECK_EQ_U64(test, over.result, 0);
}

static void t_four_waits_per_run_limit(ctest_t *test) {
    CHECK(test, waits_bench_open());
    for (uint64_t key = 1; key <= WAITS_PER_RUN; key++) {
        crew_wait_asked asked = {.run = 9, .key = key, .about = key, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
    }
    crew_wait_asked repeat = {.run = 9, .key = 4, .about = 4, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked extra = {.run = 9, .key = 5, .about = 5, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_ask(&repeat));
    CHECK_EQ_U64(test, waits_bench_book()->dropped_waits, 0);
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 1);
    CHECK_EQ_U64(test, waits_bench_total(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_ask(&extra));
    check_refused(test, 9, 5);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_waits, 1);
    CHECK(test, waits_bench_ask(&extra));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_waits, 1);
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 9)), WAITS_PER_RUN);
    CHECK(test, waits_bench_folds_again());
}

static void t_sixty_four_active_runs_limit(ctest_t *test) {
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked asked = {.run = run, .key = 1, .about = run, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
    }
    crew_wait_asked extra = {.run = WAITS_RUNS + 1, .key = 1, .about = 999, .what = CREW_WAIT_FOR_ANSWER};
    CHECK_EQ_U64(test, waits_bench_total(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_ask(&extra));
    check_refused(test, WAITS_RUNS + 1, 1);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_runs, 1);
    CHECK(test, waits_find_run(waits_bench_book(), WAITS_RUNS + 1) == NULL);
    CHECK(test, waits_bench_folds_again());
}

static void ask_answer(ctest_t *test, uint64_t run, uint64_t key, uint64_t about) {
    crew_wait_asked asked = {.run = run, .key = key, .about = about, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_ask(&asked));
}

static void t_refused_run_ends_once(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) ask_answer(test, run, 1, run);
    ask_answer(test, 65, 7, 999);
    check_refused(test, 65, 7);
    ask_answer(test, 65, 7, 999);
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK(test, waits_bench_answer(1, &seq));
    ask_answer(test, 65, 7, 999);
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 65)), 0);
    ask_answer(test, 65, 8, 999);
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 65)), 1);
    ask_answer(test, 65, 7, 999);
    CHECK_EQ_U64(test, waits_active_count(waits_find_run(waits_bench_book(), 65)), 1);
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 3);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_runs, 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_sixty_four_refusals_are_remembered(ctest_t *test) {
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) ask_answer(test, run, 1, run);
    for (uint64_t key = 1; key <= WAITS_REFUSED; key++) ask_answer(test, 65, key, 999);
    ask_answer(test, 65, 1, 999);
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    CHECK_EQ_U64(test, waits_bench_book()->dropped_runs, WAITS_REFUSED);
    ask_answer(test, 65, WAITS_REFUSED + 1, 999);
    check_refused(test, 65, WAITS_REFUSED + 1);
    ask_answer(test, 65, 2, 999);
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    ask_answer(test, 65, 1, 999);
    check_refused(test, 65, 1);
    CHECK(test, waits_bench_folds_again());
}

static void t_idle_run_is_evicted_for_new_run(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked asked = {.run = run, .key = 1, .about = run, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
    }
    CHECK(test, waits_bench_answer(1, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 1);
    crew_wait_asked replacement = {.run = WAITS_RUNS + 1, .key = 1, .about = 999, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_ask(&replacement));
    CHECK_EQ_U64(test, waits_bench_book()->dropped_runs, 0);
    CHECK(test, waits_find_run(waits_bench_book(), WAITS_RUNS + 1) != NULL);
    CHECK(test, waits_bench_folds_again());
}

static void complete_keys(ctest_t *test, uint64_t run, uint64_t first, uint64_t last) {
    uint64_t seq = 0;
    for (uint64_t key = first; key <= last; key++) {
        crew_wait_asked asked = {.run = run, .key = key, .about = key, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&asked));
        CHECK(test, waits_bench_answer(key, &seq));
    }
}

static void t_done_keys_ring_evicts_oldest_after_sixteen(ctest_t *test) {
    crew_wait_asked still_done = {.run = 1, .key = 1, .about = 1, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    complete_keys(test, 1, 1, WAITS_DONE_PER_RUN);
    CHECK(test, waits_bench_ask(&still_done));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), 0);
    complete_keys(test, 1, 17, 17);
    CHECK(test, waits_key_done(waits_find_run(waits_bench_book(), 1), 17));
    CHECK(test, !waits_key_done(waits_find_run(waits_bench_book(), 1), 1));
    CHECK(test, waits_bench_folds_again());
}

static void tick_keys(ctest_t *test, uint64_t run, uint64_t first, uint64_t last) {
    for (uint64_t key = first; key <= last; key++) {
        crew_wait_asked next = {.run = run, .key = key, .about = 50, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&next));
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
    }
}

static void t_repeat_after_still_and_rest_is_ignored(ctest_t *test) {
    crew_wait_over over = {0};
    crew_wait_asked first = {.run = 8, .key = 1, .about = 50, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
    crew_wait_asked fourth = {.run = 8, .key = 4, .about = 50, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
    CHECK(test, waits_bench_open());
    tick_keys(test, 8, 1, 1);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_STILL);
    CHECK(test, waits_bench_ask(&first));
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 1);
    tick_keys(test, 8, 2, 4);
    CHECK(test, waits_bench_over_at(0, &over));
    CHECK_EQ_U64(test, over.why, CREW_WAIT_REST);
    CHECK(test, waits_bench_ask(&fourth));
    CHECK_EQ_U64(test, waits_bench_book()->repeated_keys, 2);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_key",
            {"the_same_key_twice_is_one_wait", t_the_same_key_twice_is_one_wait},
            {"key_zero_is_deduplicated", t_key_zero_is_deduplicated},
            {"four_waits_per_run_limit", t_four_waits_per_run_limit},
            {"sixty_four_active_runs_limit", t_sixty_four_active_runs_limit},
            {"refused_run_ends_once", t_refused_run_ends_once},
            {"sixty_four_refusals_are_remembered", t_sixty_four_refusals_are_remembered},
            {"idle_run_is_evicted_for_new_run", t_idle_run_is_evicted_for_new_run},
            {"done_keys_ring_evicts_oldest_after_sixteen", t_done_keys_ring_evicts_oldest_after_sixteen},
            {"repeat_after_still_and_rest_is_ignored", t_repeat_after_still_and_rest_is_ignored})
