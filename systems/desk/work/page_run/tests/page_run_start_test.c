#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

static evtest_rc page_start_other(uint32_t run_id) {
    work_run_started started = {.run_id = run_id, .site_id = 3u, .step_count = 2u};
    return page_bench_event(WORK_RUN_STARTED, &started, sizeof started);
}

static evtest_rc page_start_other_ends(uint32_t run_id, uint8_t result, uint8_t next_action) {
    work_run_ended ended = {.run_id = run_id, .result = result, .next_action = next_action};
    return page_bench_event(WORK_RUN_ENDED, &ended, sizeof ended);
}

static bool page_start_load(void) {
    page_bench_plan plan = page_bench_usual();
    return page_bench_open() && page_bench_load(&plan) == EVTEST_OK;
}

static void t_a_plan_that_is_not_loaded_is_not_ours(ctest_t *test) {
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_NO_PLAYBOOK));
    CHECK(test, page_start_load());
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN + 1), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_NO_PLAYBOOK));
    CHECK_EQ_U64(test, page_bench_state()->active, 0);
}

static void t_a_start_is_refused_while_the_other_run_goes_on(ctest_t *test) {
    CHECK(test, page_start_load());
    CHECK_EQ_I64(test, page_start_other(5u), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
    CHECK_EQ_I64(test, page_start_other_ends(5u, WORK_RESULT_DONE, WORK_NEXT_NONE), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1);
    CHECK_EQ_U64(test, page_bench_state()->run_id, 6);
}

static void t_a_start_is_refused_while_a_person_is_needed(ctest_t *test) {
    work_person_needed needed = {.run_id = 5u, .stop_reason = WORK_STOP_CONTROL_MISSING};
    site_rest_site_key(3u, needed.site_key);
    CHECK(test, page_start_load());
    CHECK_EQ_I64(test, page_start_other(5u), EVTEST_OK);
    CHECK_EQ_I64(test, page_start_other_ends(5u, WORK_RESULT_STOPPED, WORK_NEXT_PERSON), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_event(WORK_PERSON_NEEDED, &needed, sizeof needed), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
    CHECK_EQ_I64(test, page_bench_clear(3u), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1);
}

static void t_a_second_start_is_refused(ctest_t *test) {
    CHECK(test, page_bench_begin());
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
}

static void t_a_plan_with_other_steps_or_jobs_is_refused(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.kind = WORK_PAGE_STEP_CLICK;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BAD_STEP));
    plan = page_bench_usual();
    plan.job = WORK_PAGE_JOB_CREATE;
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BAD_STEP));
}

static void t_a_plan_without_its_description_is_refused(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.site_seed = 0u;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BAD_PLAYBOOK));
    CHECK_EQ_U64(test, page_bench_state()->has_plan, 0);
}

static void t_a_plan_that_the_state_does_not_keep_starts_nothing(ctest_t *test) {
    page_bench_plan plan = page_bench_usual();
    plan.controls = 0u;
    CHECK(test, page_bench_open());
    CHECK_EQ_I64(test, page_bench_load(&plan), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->has_plan, 0);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_NO_PLAYBOOK));
}

static void t_a_locked_desk_starts_nothing(ctest_t *test) {
    work_guest_console_locked locked;
    work_page_asked asked;
    memset(&locked, 0, sizeof locked);
    CHECK(test, page_start_load());
    CHECK_EQ_I64(test, page_bench_event(WORK_GUEST_CONSOLE_LOCKED, &locked, sizeof locked), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, !page_bench_said(WORK_PAGE_ASKED, &asked, sizeof asked));
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_PERSON, 0u));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_PERSON_AT_CONSOLE, WORK_NEXT_PERSON));
}

CTEST_SUITE("page_run_start",
            {"a_plan_that_is_not_loaded_is_not_ours", t_a_plan_that_is_not_loaded_is_not_ours},
            {"a_start_is_refused_while_the_other_run_goes_on", t_a_start_is_refused_while_the_other_run_goes_on},
            {"a_start_is_refused_while_a_person_is_needed", t_a_start_is_refused_while_a_person_is_needed},
            {"a_second_start_is_refused", t_a_second_start_is_refused},
            {"a_plan_with_other_steps_or_jobs_is_refused", t_a_plan_with_other_steps_or_jobs_is_refused},
            {"a_plan_without_its_description_is_refused", t_a_plan_without_its_description_is_refused},
            {"a_plan_that_the_state_does_not_keep_starts_nothing", t_a_plan_that_the_state_does_not_keep_starts_nothing},
            {"a_locked_desk_starts_nothing", t_a_locked_desk_starts_nothing})
