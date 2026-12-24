#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_acting.h"

static const uint8_t spot_asking[] = {WORK_PAGE_STATE_FIND, WORK_PAGE_STATE_SPOT, WORK_PAGE_STATE_SPOT_AGAIN};

static bool spot_waits_for_a_person(void) {
    work_run_ended ended;
    work_guest_click_wanted click;
    return page_bench_said(WORK_RUN_ENDED, &ended, sizeof ended) && ended.result == WORK_RESULT_STOPPED && ended.next_action == WORK_NEXT_PERSON &&
           !acting_clicked(&click) && page_bench_state()->active == 0u;
}

static bool spot_stopped(uint8_t why, uint8_t outcome) {
    return page_bench_stopped(why, outcome) && spot_waits_for_a_person();
}

static void t_the_click_goes_where_the_reader_saw_it_twice(ctest_t *test) {
    const page_run_spot spot = page_bench_link();
    work_guest_click_wanted click;
    CHECK(test, acting_reach(WORK_PAGE_STATE_SPOT_AGAIN));
    CHECK(test, acting_step());
    CHECK(test, acting_clicked(&click));
    CHECK_EQ_U64(test, click.pos_x, spot.point_x);
    CHECK_EQ_U64(test, click.pos_y, spot.point_y);
    CHECK_EQ_U64(test, click.flags, 0u);
    CHECK_EQ_U64(test, page_bench_state()->page_state, WORK_PAGE_STATE_CLICK);
}

static void t_every_answer_but_yes_ends_without_a_click(ctest_t *test) {
    for (size_t idx = 0u; idx < sizeof spot_asking; idx++) {
        for (uint8_t outcome = PAGEREAD_NO; outcome <= PAGEREAD_BAD_REQUEST; outcome++) {
            const page_run_spot nowhere = {0};
            CHECK(test, acting_reach(spot_asking[idx]));
            CHECK_EQ_I64(test, page_bench_found(outcome, &nowhere), EVTEST_OK);
            CHECK(test, spot_stopped(WORK_PAGE_WHY_ANSWER, outcome));
        }
    }
}

static void t_a_control_that_moves_is_not_clicked(ctest_t *test) {
    page_run_spot moved = page_bench_link();
    moved.point_y++;
    CHECK(test, acting_reach(WORK_PAGE_STATE_SPOT));
    CHECK_EQ_I64(test, page_bench_found(PAGEREAD_YES, &moved), EVTEST_OK);
    CHECK(test, spot_stopped(WORK_PAGE_WHY_MOVED, PAGEREAD_YES));
    moved = page_bench_link();
    moved.width++;
    CHECK(test, acting_reach(WORK_PAGE_STATE_SPOT_AGAIN));
    CHECK_EQ_I64(test, page_bench_found(PAGEREAD_YES, &moved), EVTEST_OK);
    CHECK(test, spot_stopped(WORK_PAGE_WHY_MOVED, PAGEREAD_YES));
}

static void t_a_click_that_was_not_taken_is_not_repeated(ctest_t *test) {
    CHECK(test, acting_reach(WORK_PAGE_STATE_CLICK));
    CHECK_EQ_I64(test, page_bench_not_taken(GUEST_REFUSE_BUSY), EVTEST_OK);
    CHECK(test, spot_waits_for_a_person());
}

static void t_a_restart_in_the_click_clicks_nothing_again(ctest_t *test) {
    work_guest_click_wanted click;
    CHECK(test, acting_reach(WORK_PAGE_STATE_CLICK));
    CHECK_EQ_I64(test, page_bench_restart(), EVTEST_OK);
    CHECK(test, !acting_clicked(&click));
    CHECK_EQ_U64(test, page_bench_state()->active, 0u);
}

static void t_a_question_without_an_answer_ends_the_run(ctest_t *test) {
    work_guest_click_wanted click;
    for (size_t idx = 0u; idx < sizeof spot_asking; idx++) {
        CHECK(test, acting_reach(spot_asking[idx]));
        for (uint32_t tick = 0u; tick < 60u && page_bench_state()->active == 1u; tick++) {
            CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
            CHECK(test, !acting_clicked(&click));
        }
        CHECK_EQ_U64(test, page_bench_state()->active, 0u);
    }
}

CTEST_SUITE("page_run_spot",
            {"the_click_goes_where_the_reader_saw_it_twice", t_the_click_goes_where_the_reader_saw_it_twice},
            {"every_answer_but_yes_ends_without_a_click", t_every_answer_but_yes_ends_without_a_click},
            {"a_control_that_moves_is_not_clicked", t_a_control_that_moves_is_not_clicked},
            {"a_click_that_was_not_taken_is_not_repeated", t_a_click_that_was_not_taken_is_not_repeated},
            {"a_restart_in_the_click_clicks_nothing_again", t_a_restart_in_the_click_clicks_nothing_again},
            {"a_question_without_an_answer_ends_the_run", t_a_question_without_an_answer_ends_the_run})
