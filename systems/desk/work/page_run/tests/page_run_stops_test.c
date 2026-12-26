#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

static const uint8_t page_stops_states[] = {
    WORK_PAGE_STATE_LOADING, WORK_PAGE_STATE_LOAD_PAUSE, WORK_PAGE_STATE_LOOK_PAUSE, WORK_PAGE_STATE_LOOK,
    WORK_PAGE_STATE_RELEASE_FIRST, WORK_PAGE_STATE_LINK, WORK_PAGE_STATE_START_PAGE, WORK_PAGE_STATE_START_PAUSE,
    WORK_PAGE_STATE_START_FIND, WORK_PAGE_STATE_START_LOOK, WORK_PAGE_STATE_START_LOOK_PAUSE, WORK_PAGE_STATE_START_LOOK_AGAIN,
    WORK_PAGE_STATE_START_CLICK,
};

enum { PAGE_STOPS_STATES = sizeof page_stops_states / sizeof page_stops_states[0] };

static void page_stops_late_answer_is_silent(ctest_t *test, uint64_t asked) {
    CHECK(test, page_bench_releases(1u));
    CHECK_EQ_I64(test, page_bench_answer_num(asked, PAGEREAD_YES), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_I64(test, page_bench_written_num(asked, WORK_PAGE_LINK_GOOD), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_I64(test, page_bench_taken(), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_I64(test, page_bench_released(), EVTEST_OK);
    CHECK(test, page_bench_settled());
    CHECK_EQ_I64(test, page_bench_ticks(3u), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_U64(test, page_bench_state()->active, 0);
}

static void t_the_persons_stop_works_in_every_state(ctest_t *test) {
    work_run_stop_wanted wanted = {.reason = WORK_STOP_REQ_NOT_ALLOWED};
    for (uint32_t idx = 0; idx < PAGE_STOPS_STATES; idx++) {
        CHECK(test, page_bench_reach(page_stops_states[idx]));
        uint64_t asked = page_bench_state()->last_num;
        CHECK_EQ_I64(test, page_bench_event(WORK_RUN_STOP_WANTED, &wanted, sizeof wanted), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_STOP_WANTED, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_NONE));
        page_stops_late_answer_is_silent(test, asked);
    }
}

static void t_a_person_at_the_desk_stops_every_state(ctest_t *test) {
    work_guest_console_locked locked;
    memset(&locked, 0, sizeof locked);
    for (uint32_t idx = 0; idx < PAGE_STOPS_STATES; idx++) {
        CHECK(test, page_bench_reach(page_stops_states[idx]));
        uint64_t asked = page_bench_state()->last_num;
        CHECK_EQ_I64(test, page_bench_event(WORK_GUEST_CONSOLE_LOCKED, &locked, sizeof locked), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_PERSON, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_PERSON_AT_CONSOLE, WORK_NEXT_PERSON));
        page_stops_late_answer_is_silent(test, asked);
    }
}

static void t_a_restart_stops_every_state(ctest_t *test) {
    for (uint32_t idx = 0; idx < PAGE_STOPS_STATES; idx++) {
        CHECK(test, page_bench_reach(page_stops_states[idx]));
        uint64_t asked = page_bench_state()->last_num;
        CHECK_EQ_I64(test, page_bench_restart(), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_RESTART, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_PERSON));
        page_stops_late_answer_is_silent(test, asked);
    }
}

static void t_a_new_description_stops_every_state(ctest_t *test) {
    page_bench_plan same = page_bench_usual();
    page_bench_plan changed = page_bench_usual();
    changed.site_seed = PAGE_BENCH_SITE + 1;
    for (uint32_t idx = 0; idx < PAGE_STOPS_STATES; idx++) {
        CHECK(test, page_bench_reach(page_stops_states[idx]));
        CHECK_EQ_I64(test, page_bench_load(&same), EVTEST_OK);
        CHECK_EQ_U64(test, page_bench_count(), 0);
        CHECK_EQ_I64(test, page_bench_load(&changed), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_DESCRIPTION, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_PERSON));
    }
}

static void t_a_lost_guest_stops_every_state(ctest_t *test) {
    work_guest_monitor_down down = {.session_num = 1u, .reason = 1u};
    work_guest_vm_event gone = {.session_num = 1u, .kind = GUEST_VM_STOP};
    for (uint32_t idx = 0; idx < PAGE_STOPS_STATES; idx++) {
        CHECK(test, page_bench_reach(page_stops_states[idx]));
        CHECK_EQ_I64(test, page_bench_event(WORK_GUEST_MONITOR_DOWN, &down, sizeof down), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_MONITOR_DOWN, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_MONITOR_DOWN, WORK_NEXT_PERSON));
        CHECK(test, page_bench_reach(page_stops_states[idx]));
        CHECK_EQ_I64(test, page_bench_event(WORK_GUEST_VM_EVENT, &gone, sizeof gone), EVTEST_OK);
        CHECK(test, page_bench_stopped(WORK_PAGE_WHY_GUEST_GONE, 0u));
        CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_VM_GONE, WORK_NEXT_PERSON));
        CHECK(test, page_bench_settled());
    }
}

static void t_a_stop_for_another_run_is_not_ours(ctest_t *test) {
    work_run_stop_wanted other_run = {.run_id = 99u, .reason = WORK_STOP_REQ_NOT_ALLOWED};
    work_run_stop_wanted other_job = {.reason = WORK_STOP_REQ_NOT_ALLOWED};
    memset(other_job.job_id, 9, sizeof other_job.job_id);
    CHECK(test, page_bench_begin());
    CHECK_EQ_I64(test, page_bench_event(WORK_RUN_STOP_WANTED, &other_run, sizeof other_run), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_event(WORK_RUN_STOP_WANTED, &other_job, sizeof other_job), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1);
}

CTEST_SUITE("page_run_stops",
            {"the_persons_stop_works_in_every_state", t_the_persons_stop_works_in_every_state},
            {"a_person_at_the_desk_stops_every_state", t_a_person_at_the_desk_stops_every_state},
            {"a_restart_stops_every_state", t_a_restart_stops_every_state},
            {"a_new_description_stops_every_state", t_a_new_description_stops_every_state},
            {"a_lost_guest_stops_every_state", t_a_lost_guest_stops_every_state},
            {"a_stop_for_another_run_is_not_ours", t_a_stop_for_another_run_is_not_ours})
