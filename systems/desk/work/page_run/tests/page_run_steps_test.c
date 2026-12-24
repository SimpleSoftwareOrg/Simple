#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

static void t_a_good_page_is_looked_at_twice(ctest_t *test) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LOADING));
    uint64_t first = page_bench_state()->open_num;
    CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOOK_PAUSE);
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOOK_PAUSE);
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOOK);
    CHECK(test, page_bench_state()->open_num > first);
    CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
    CHECK(test, page_bench_ended(WORK_RESULT_DONE, WORK_STOP_NONE, WORK_NEXT_NONE));
    CHECK(test, !page_bench_stopped(WORK_PAGE_WHY_ANSWER, 0u));
}

static void t_the_start_says_both_hashes(ctest_t *test) {
    work_page_run_started page;
    work_run_started started;
    work_page_asked asked;
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
    memset(plan_hash, PAGE_BENCH_PLAN, sizeof plan_hash);
    memset(site_hash, PAGE_BENCH_SITE, sizeof site_hash);
    CHECK(test, page_bench_start());
    CHECK(test, page_bench_said(WORK_PAGE_RUN_STARTED, &page, sizeof page));
    CHECK(test, page_bench_said(WORK_RUN_STARTED, &started, sizeof started));
    CHECK(test, page_bench_through());
    CHECK(test, page_bench_said(WORK_PAGE_ASKED, &asked, sizeof asked));
    CHECK_EQ_MEM(test, page.plan_hash, WORK_HASH_BYTES, plan_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, page.site_hash, WORK_HASH_BYTES, site_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, asked.plan_hash, WORK_HASH_BYTES, plan_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, asked.site_hash, WORK_HASH_BYTES, site_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, started.playbook_hash, WORK_HASH_BYTES, plan_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, started.run_id, page.run_id);
    CHECK_EQ_U64(test, asked.run_id, page.run_id);
}

static void page_waits_for(ctest_t *test, uint8_t outcome) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LOAD_PAUSE));
    for (uint32_t second = page_bench_state()->waited_s + 1u; second < PAGE_BENCH_WAIT_MS / 1000; second++) {
        CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
        CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOADING);
        CHECK_EQ_I64(test, page_bench_answer(outcome), EVTEST_OK);
        CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOAD_PAUSE);
    }
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_answer(outcome), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_NOT_THERE, outcome));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON));
}

static void t_a_page_may_take_its_time_and_no_more(ctest_t *test) {
    page_waits_for(test, PAGEREAD_WRONG_ADDRESS);
    page_waits_for(test, PAGEREAD_NONE);
    page_waits_for(test, PAGEREAD_UNMARKED);
}

static void t_a_long_screen_is_asked_in_parts(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.controls = 17u;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_through());
    for (uint8_t part = 0; part < 3u; part++) {
        CHECK_EQ_U64(test, page_bench_state()->part, part);
        CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOADING);
        CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
    }
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOOK_PAUSE);
}

static void t_a_part_that_is_missing_starts_the_look_anew(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.controls = 9u;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_through());
    CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_NONE), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_LOADING);
    CHECK_EQ_U64(test, page_bench_state()->part, 0);
}

static void t_two_steps_go_one_after_the_other(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.steps = 2u;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_through());
    for (uint16_t step = 0; step < 2u; step++) {
        CHECK_EQ_U64(test, page_bench_state()->step_index, step);
        CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
        CHECK_EQ_I64(test, page_bench_ticks(2u), EVTEST_OK);
        CHECK_EQ_I64(test, page_bench_answer(PAGEREAD_YES), EVTEST_OK);
    }
    CHECK(test, page_bench_ended(WORK_RESULT_DONE, WORK_STOP_NONE, WORK_NEXT_NONE));
}

CTEST_SUITE("page_run_steps",
            {"a_good_page_is_looked_at_twice", t_a_good_page_is_looked_at_twice},
            {"the_start_says_both_hashes", t_the_start_says_both_hashes},
            {"a_page_may_take_its_time_and_no_more", t_a_page_may_take_its_time_and_no_more},
            {"a_long_screen_is_asked_in_parts", t_a_long_screen_is_asked_in_parts},
            {"a_part_that_is_missing_starts_the_look_anew", t_a_part_that_is_missing_starts_the_look_anew},
            {"two_steps_go_one_after_the_other", t_two_steps_go_one_after_the_other})
