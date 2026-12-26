#include "ctest/ctest.h"
#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

static void open_sixty_four_runs(ctest_t *test, uint32_t warm_s) {
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked asked = {.run = run, .key = 1, .about = run, .warm_s = warm_s, .what = CREW_WAIT_FOR_LANDING};
        CHECK(test, waits_bench_ask(&asked));
    }
}

static void put_all_to_rest(ctest_t *test) {
    for (uint64_t key = 1; key <= 4; key++) {
        for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
            crew_wait_asked asked = {.run = run, .key = key, .about = run, .warm_s = 300, .what = CREW_WAIT_FOR_ANSWER};
            CHECK(test, waits_bench_ask(&asked));
        }
        waits_bench_pass(270);
        CHECK(test, waits_bench_tick(270));
        CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_RUNS);
    }
}

static void t_sixty_four_waiting_runs_cause_no_steps(ctest_t *test) {
    CHECK(test, waits_bench_open());
    open_sixty_four_runs(test, 600);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 540);
    waits_bench_pass(539);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 1);
    CHECK_EQ_U64(test, waits_bench_total(CREW_KIND_WAIT_OVER), 0);
    waits_bench_pass(1);
    CHECK(test, waits_bench_tick(540));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_RUNS);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_sixty_four_resting_runs_silent_for_one_hour(ctest_t *test) {
    CHECK(test, waits_bench_open());
    put_all_to_rest(test);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 0);
    waits_bench_pass(3600);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 0);
    CHECK_EQ_U64(test, waits_bench_wake_count(), 0);
    CHECK_EQ_U64(test, waits_bench_total(CREW_KIND_WAIT_OVER), WAITS_RUNS * 4);
    CHECK(test, waits_bench_folds_again());
}

static void t_more_than_sixty_four_expiring_waits_finish(ctest_t *test) {
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked first = {.run = run, .key = 1, .about = 1, .warm_s = 600, .what = CREW_WAIT_FOR_LIMIT};
        crew_wait_asked second = {.run = run, .key = 2, .about = 2, .warm_s = 600, .what = CREW_WAIT_FOR_LIMIT};
        CHECK(test, waits_bench_ask(&first));
        CHECK(test, waits_bench_ask(&second));
    }
    waits_bench_pass(540);
    CHECK(test, waits_bench_tick(540));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_EMIT_MOST);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 1);
    waits_bench_pass(1);
    CHECK(test, waits_bench_tick(1));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_EMIT_MOST);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 0);
    CHECK(test, waits_bench_folds_again());
}

static void t_more_than_sixty_four_matching_waits_finish(ctest_t *test) {
    uint64_t seq = 0;
    CHECK(test, waits_bench_open());
    for (uint64_t run = 1; run <= WAITS_RUNS; run++) {
        crew_wait_asked first = {.run = run, .key = 1, .about = 888, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
        crew_wait_asked second = {.run = run, .key = 2, .about = 888, .warm_s = 600, .what = CREW_WAIT_FOR_ANSWER};
        CHECK(test, waits_bench_ask(&first));
        CHECK(test, waits_bench_ask(&second));
    }
    CHECK(test, waits_bench_answer(888, &seq));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_EMIT_MOST);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 1);
    waits_bench_pass(1);
    CHECK(test, waits_bench_tick(1));
    CHECK_EQ_U64(test, waits_bench_count(CREW_KIND_WAIT_OVER), WAITS_EMIT_MOST);
    CHECK_EQ_U64(test, waits_need(waits_bench_book(), waits_bench_now()).seconds, 0);
    CHECK(test, waits_bench_folds_again());
}

CTEST_SUITE("waits_idle",
            {"sixty_four_waiting_runs_cause_no_steps", t_sixty_four_waiting_runs_cause_no_steps},
            {"sixty_four_resting_runs_silent_for_one_hour", t_sixty_four_resting_runs_silent_for_one_hour},
            {"more_than_sixty_four_expiring_waits_finish", t_more_than_sixty_four_expiring_waits_finish},
            {"more_than_sixty_four_matching_waits_finish", t_more_than_sixty_four_matching_waits_finish})
