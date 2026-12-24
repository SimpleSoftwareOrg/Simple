#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run/tests/run_bench.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum { RUN_PAGE_ID = 40, RUN_PAGE_SITE = 7, RUN_PAGE_PLAN = 60, RUN_PAGE_PICTURES = 17 };

static evtest_rc run_page_starts(uint32_t run_id) {
    work_page_run_started page = {.run_id = run_id, .site_id = RUN_PAGE_SITE, .step_count = 1u};
    work_run_started started = {.run_id = run_id, .site_id = RUN_PAGE_SITE, .step_count = 1u};
    evtest_rc result = run_bench_step_raw(WORK_PAGE_RUN_STARTED, &page, sizeof page);
    return result == EVTEST_OK ? run_bench_step_raw(WORK_RUN_STARTED, &started, sizeof started) : result;
}

static evtest_rc run_page_ends(uint32_t run_id, uint8_t result, uint8_t stop_reason, uint8_t next_action) {
    work_run_ended ended = {.run_id = run_id, .result = result, .stop_reason = stop_reason, .next_action = next_action};
    return run_bench_step_raw(WORK_RUN_ENDED, &ended, sizeof ended);
}

static evtest_rc run_page_clear(uint16_t site_id, uint8_t stop_reason) {
    work_site_cleared cleared = {.cleared_time_us = 1, .person_id = 4u, .stop_reason = stop_reason};
    site_rest_site_key(site_id, cleared.site_key);
    return run_bench_step_raw(WORK_SITE_CLEARED, &cleared, sizeof cleared);
}

static bool run_page_open(void) {
    run_step steps[2];
    run_bench_make_step(&steps[0], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW, 5u);
    run_bench_make_step(&steps[1], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT, 5u);
    return run_bench_open() && run_bench_load(steps, 2u, 1u, 20u) == EVTEST_OK;
}

static void run_page_want(ctest_t *test, bool starts) {
    CHECK_EQ_I64(test, run_bench_want(0u, RUN_PAGE_PICTURES), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_out_rejected(WORK_REJECT_BUSY), !starts);
    CHECK_EQ_U64(test, run_bench_state()->active, starts);
}

static void t_pictures_wait_for_the_page_run(ctest_t *test) {
    CHECK(test, run_page_open());
    CHECK_EQ_I64(test, run_page_starts(RUN_PAGE_ID), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_state()->active, 0);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_page_ends(RUN_PAGE_ID, WORK_RESULT_DONE, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    run_page_want(test, true);
    CHECK_EQ_U64(test, run_bench_state()->run_id, RUN_PAGE_ID + 1);
}

static void t_pictures_wait_for_the_person(ctest_t *test) {
    CHECK(test, run_page_open());
    CHECK_EQ_I64(test, run_page_starts(RUN_PAGE_ID), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_ends(RUN_PAGE_ID, WORK_RESULT_STOPPED, WORK_STOP_CONTROL_MISSING, WORK_NEXT_PERSON), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_page_clear(RUN_PAGE_SITE + 1, WORK_STOP_NONE), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_page_clear(RUN_PAGE_SITE, WORK_STOP_CAP_REACHED), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_page_clear(RUN_PAGE_SITE, WORK_STOP_CONTROL_MISSING), EVTEST_OK);
    run_page_want(test, true);
}

static evtest_rc run_page_releases(uint32_t run_id, uint8_t page_state) {
    work_page_release_wanted wanted = {.request_num = 5u, .run_id = run_id, .state = page_state};
    return run_bench_step_raw(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted);
}

static evtest_rc run_page_moves(uint32_t run_id, uint8_t page_state) {
    work_page_moved moved = {.run_id = run_id, .state = page_state};
    return run_bench_step_raw(WORK_PAGE_MOVED, &moved, sizeof moved);
}

static void t_pictures_wait_for_the_releases(ctest_t *test) {
    CHECK(test, run_page_open());
    CHECK_EQ_I64(test, run_page_starts(RUN_PAGE_ID), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_ends(RUN_PAGE_ID, WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_releases(RUN_PAGE_ID, WORK_PAGE_STATE_RELEASES), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_clear(RUN_PAGE_SITE, WORK_STOP_NONE), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_bench_restart(), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_moves(RUN_PAGE_ID + 1, WORK_PAGE_STATE_IDLE), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_moves(RUN_PAGE_ID, WORK_PAGE_STATE_LOOK_PAUSE), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_page_moves(RUN_PAGE_ID, WORK_PAGE_STATE_IDLE), EVTEST_OK);
    run_page_want(test, true);
}

static void t_a_stop_by_a_person_waits_too(ctest_t *test) {
    CHECK(test, run_page_open());
    CHECK_EQ_I64(test, run_page_starts(RUN_PAGE_ID), EVTEST_OK);
    CHECK_EQ_I64(test, run_page_ends(RUN_PAGE_ID, WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_NONE), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_bench_restart(), EVTEST_OK);
    run_page_want(test, false);
    CHECK_EQ_I64(test, run_page_clear(RUN_PAGE_SITE, WORK_STOP_NONE), EVTEST_OK);
    run_page_want(test, true);
}

static void t_a_page_plan_is_left_to_the_page_run(ctest_t *test) {
    work_page_plan_loaded header = {.step_count = 1u, .screen_count = 1u, .job = WORK_PAGE_JOB_CHECK_SIGNED_IN};
    work_page_step step = {.wait_ms = 5000u, .kind = WORK_PAGE_STEP_OPEN};
    unsigned char bytes[sizeof header + sizeof step];
    run_bench_fill(header.plan_hash, WORK_HASH_BYTES, RUN_PAGE_PLAN);
    run_bench_fill(header.site_hash, WORK_HASH_BYTES, RUN_PAGE_PLAN);
    header.screen_controls[0] = 1u;
    memcpy(bytes, &header, sizeof header);
    memcpy(bytes + sizeof header, &step, sizeof step);
    CHECK(test, run_page_open());
    CHECK_EQ_I64(test, run_bench_step_raw(WORK_PAGE_PLAN_LOADED, bytes, sizeof bytes), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(0u, RUN_PAGE_PLAN), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_outputs(), 0);
    run_page_want(test, true);
}

CTEST_SUITE("run_page",
            {"pictures_wait_for_the_page_run", t_pictures_wait_for_the_page_run},
            {"pictures_wait_for_the_person", t_pictures_wait_for_the_person},
            {"pictures_wait_for_the_releases", t_pictures_wait_for_the_releases},
            {"a_stop_by_a_person_waits_too", t_a_stop_by_a_person_waits_too},
            {"a_page_plan_is_left_to_the_page_run", t_a_page_plan_is_left_to_the_page_run})
