#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

typedef struct page_ending_moved {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
    uint16_t point_x;
} page_ending_moved;

static const page_ending_moved page_ending_moves[] = {{1, 0, 0, 0, 0u}, {0, 1, 0, 0, 0u}, {0, 0, 1, 0, 0u}, {0, 0, 0, 1, 0u}, {0, 0, 0, 0, 1u}};

static void page_ending_stop(ctest_t *test, uint8_t why, uint8_t outcome, uint8_t stop_reason) {
    CHECK(test, page_bench_stopped(why, outcome));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, stop_reason, WORK_NEXT_PERSON));
    CHECK(test, page_bench_releases(1u));
}

static void t_a_link_that_moved_is_not_pressed(ctest_t *test) {
    for (uint32_t idx = 0; idx < sizeof page_ending_moves / sizeof page_ending_moves[0]; idx++) {
        page_run_spot link = page_bench_link();
        work_guest_click_wanted click;
        CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_LOOK_AGAIN));
        link.left += page_ending_moves[idx].left;
        link.top += page_ending_moves[idx].top;
        link.width += page_ending_moves[idx].width;
        link.height += page_ending_moves[idx].height;
        link.point_x = (uint16_t)(link.point_x + page_ending_moves[idx].point_x);
        CHECK_EQ_I64(test, page_bench_found(PAGEREAD_YES, &link), EVTEST_OK);
        page_ending_stop(test, WORK_PAGE_WHY_MOVED, PAGEREAD_YES, WORK_STOP_UNEXPECTED_SCREEN);
        CHECK(test, !page_bench_said(WORK_GUEST_CLICK_WANTED, &click, sizeof click));
    }
}

static void t_every_bad_link_answer_stops(ctest_t *test) {
    for (uint8_t answer = WORK_PAGE_LINK_GOOD + 1; answer <= WORK_PAGE_LINK_MAX; answer++) {
        CHECK(test, page_bench_reach(WORK_PAGE_STATE_LINK));
        CHECK_EQ_I64(test, page_bench_written(answer), EVTEST_OK);
        page_ending_stop(test, WORK_PAGE_WHY_LINK, answer, WORK_STOP_VERIFIER_UNAVAILABLE);
    }
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LINK));
    CHECK_EQ_I64(test, page_bench_written_num(page_bench_state()->open_num + 1u, WORK_PAGE_LINK_GOOD), EVTEST_OK);
    page_ending_stop(test, WORK_PAGE_WHY_ANSWER_NUMBER, 0u, WORK_STOP_VERIFIER_UNAVAILABLE);
}

static void page_ending_silence(ctest_t *test, uint8_t page_state, uint8_t why, uint8_t stop_reason) {
    CHECK(test, page_bench_reach(page_state));
    CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_ACT_LIMIT_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1u);
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    page_ending_stop(test, why, 0u, stop_reason);
}

static void t_an_act_without_an_answer_stops_after_five_seconds(ctest_t *test) {
    page_ending_silence(test, WORK_PAGE_STATE_RELEASE_FIRST, WORK_PAGE_WHY_NOT_TAKEN, WORK_STOP_UNEXPECTED_SCREEN);
    page_ending_silence(test, WORK_PAGE_STATE_LINK, WORK_PAGE_WHY_LINK, WORK_STOP_VERIFIER_UNAVAILABLE);
    page_ending_silence(test, WORK_PAGE_STATE_START_PAGE, WORK_PAGE_WHY_NOT_TAKEN, WORK_STOP_UNEXPECTED_SCREEN);
    page_ending_silence(test, WORK_PAGE_STATE_START_CLICK, WORK_PAGE_WHY_NOT_TAKEN, WORK_STOP_UNEXPECTED_SCREEN);
}

static void t_a_refused_act_stops_with_its_reason(ctest_t *test) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_PAGE));
    CHECK_EQ_I64(test, page_bench_not_taken(GUEST_REFUSE_CAP_ACTIONS), EVTEST_OK);
    page_ending_stop(test, WORK_PAGE_WHY_NOT_TAKEN, GUEST_REFUSE_CAP_ACTIONS, WORK_STOP_CAP_REACHED);
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_CLICK));
    CHECK_EQ_I64(test, page_bench_not_taken(GUEST_REFUSE_CAP_ACTIONS - 1), EVTEST_OK);
    page_ending_stop(test, WORK_PAGE_WHY_NOT_TAKEN, GUEST_REFUSE_CAP_ACTIONS - 1, WORK_STOP_UNEXPECTED_SCREEN);
}

static void t_an_act_nobody_waits_for_stops(ctest_t *test) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LOADING));
    CHECK_EQ_I64(test, page_bench_taken(), EVTEST_OK);
    page_ending_stop(test, WORK_PAGE_WHY_NOT_TAKEN, 0u, WORK_STOP_UNEXPECTED_SCREEN);
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_FIND));
    CHECK_EQ_I64(test, page_bench_released_num(page_bench_state()->last_num), EVTEST_OK);
    page_ending_stop(test, WORK_PAGE_WHY_ANSWER_NUMBER, 0u, WORK_STOP_VERIFIER_UNAVAILABLE);
}

static void t_the_releases_go_out_three_times_and_then_wait(ctest_t *test) {
    work_page_release_wanted wanted;
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_PAGE));
    CHECK_EQ_I64(test, page_bench_not_taken(1u), EVTEST_OK);
    uint64_t number = page_bench_state()->open_num;
    for (uint8_t tries = 2u; tries <= PAGE_RUN_RELEASE_TRIES; tries++) {
        CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_ACT_LIMIT_S), EVTEST_OK);
        CHECK(test, page_bench_said(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted));
        CHECK_EQ_U64(test, wanted.request_num, number);
        CHECK(test, page_bench_releases(tries));
    }
    CHECK_EQ_I64(test, page_bench_ticks(4u * PAGE_RUN_ACT_LIMIT_S), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0u);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
    CHECK_EQ_I64(test, page_bench_released_num(number + 1u), EVTEST_OK);
    CHECK(test, page_bench_releases(PAGE_RUN_RELEASE_TRIES));
    CHECK_EQ_I64(test, page_bench_released(), EVTEST_OK);
    CHECK(test, page_bench_settled());
}

static void t_a_clear_opens_nothing_before_the_releases_are_confirmed(ctest_t *test) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_PAGE));
    CHECK_EQ_I64(test, page_bench_not_taken(1u), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_clear(PAGE_BENCH_SITE_ID), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
    CHECK(test, page_bench_releases(1u));
    CHECK_EQ_I64(test, page_bench_released(), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1u);
}

static void t_a_restart_sends_the_releases_again(ctest_t *test) {
    work_page_release_wanted wanted;
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_PAGE));
    CHECK_EQ_I64(test, page_bench_restart(), EVTEST_OK);
    CHECK(test, page_bench_releases(1u));
    uint64_t number = page_bench_state()->open_num;
    for (uint8_t restarts = 2u; restarts < 6u; restarts++) {
        CHECK_EQ_I64(test, page_bench_restart(), EVTEST_OK);
        CHECK(test, page_bench_said(WORK_PAGE_RELEASE_WANTED, &wanted, sizeof wanted));
        CHECK_EQ_U64(test, wanted.request_num, number);
        CHECK(test, page_bench_releases(restarts < PAGE_RUN_RELEASE_TRIES ? restarts : PAGE_RUN_RELEASE_TRIES));
    }
    CHECK_EQ_I64(test, page_bench_released(), EVTEST_OK);
    CHECK(test, page_bench_settled());
}

static void t_a_guest_that_ends_needs_no_releases(ctest_t *test) {
    work_guest_vm_event gone = {.session_num = 1u, .kind = GUEST_VM_STOP};
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_START_CLICK));
    CHECK_EQ_I64(test, page_bench_not_taken(1u), EVTEST_OK);
    CHECK(test, page_bench_releases(1u));
    CHECK_EQ_I64(test, page_bench_event(WORK_GUEST_VM_EVENT, &gone, sizeof gone), EVTEST_OK);
    CHECK(test, page_bench_settled());
}

CTEST_SUITE("page_run_ending",
            {"a_link_that_moved_is_not_pressed", t_a_link_that_moved_is_not_pressed},
            {"every_bad_link_answer_stops", t_every_bad_link_answer_stops},
            {"an_act_without_an_answer_stops_after_five_seconds", t_an_act_without_an_answer_stops_after_five_seconds},
            {"a_refused_act_stops_with_its_reason", t_a_refused_act_stops_with_its_reason},
            {"an_act_nobody_waits_for_stops", t_an_act_nobody_waits_for_stops},
            {"the_releases_go_out_three_times_and_then_wait", t_the_releases_go_out_three_times_and_then_wait},
            {"a_clear_opens_nothing_before_the_releases_are_confirmed", t_a_clear_opens_nothing_before_the_releases_are_confirmed},
            {"a_restart_sends_the_releases_again", t_a_restart_sends_the_releases_again},
            {"a_guest_that_ends_needs_no_releases", t_a_guest_that_ends_needs_no_releases})
