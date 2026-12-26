#include "ctest/ctest.h"
#include "systems/desk/work/page_run/tests/page_run_bench.h"

typedef struct page_answer_row {
    uint8_t outcome;
    uint8_t stop_reason;
} page_answer_row;

static const page_answer_row page_answer_rows[] = {
    {PAGEREAD_NO, WORK_STOP_UNEXPECTED_SCREEN},      {PAGEREAD_SIGN_IN, WORK_STOP_UNEXPECTED_SCREEN},
    {PAGEREAD_CHALLENGE, WORK_STOP_UNEXPECTED_SCREEN}, {PAGEREAD_SEVERAL, WORK_STOP_CONTROL_MISSING},
    {PAGEREAD_ABOVE, WORK_STOP_UNEXPECTED_SCREEN},   {PAGEREAD_BELOW, WORK_STOP_UNEXPECTED_SCREEN},
    {PAGEREAD_UNUSABLE, WORK_STOP_VERIFIER_UNAVAILABLE}, {PAGEREAD_SILENT, WORK_STOP_VERIFIER_UNAVAILABLE},
    {PAGEREAD_BAD_REQUEST, WORK_STOP_VERIFIER_UNAVAILABLE}, {PAGEREAD_UNFOCUSED, WORK_STOP_UNEXPECTED_SCREEN},
};

static const page_answer_row page_answer_second[] = {
    {PAGEREAD_NONE, WORK_STOP_CONTROL_MISSING}, {PAGEREAD_WRONG_ADDRESS, WORK_STOP_UNEXPECTED_SCREEN},
    {PAGEREAD_UNMARKED, WORK_STOP_UNEXPECTED_SCREEN},
};

static void page_answer_must_stop(ctest_t *test, uint8_t page_state, const page_answer_row *row) {
    CHECK(test, page_bench_reach(page_state));
    CHECK_EQ_I64(test, page_bench_answer(row->outcome), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_ANSWER, row->outcome));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, row->stop_reason, WORK_NEXT_PERSON));
}

static void t_every_other_answer_is_a_stop(ctest_t *test) {
    for (uint32_t idx = 0; idx < sizeof page_answer_rows / sizeof page_answer_rows[0]; idx++) {
        page_answer_must_stop(test, WORK_PAGE_STATE_LOADING, &page_answer_rows[idx]);
        page_answer_must_stop(test, WORK_PAGE_STATE_LOOK, &page_answer_rows[idx]);
    }
}

static void t_the_second_look_waits_for_nothing(ctest_t *test) {
    for (uint32_t idx = 0; idx < sizeof page_answer_second / sizeof page_answer_second[0]; idx++) {
        page_answer_must_stop(test, WORK_PAGE_STATE_LOOK, &page_answer_second[idx]);
    }
}

static void t_an_answer_to_another_question_stops(ctest_t *test) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LOOK));
    uint64_t open = page_bench_state()->open_num;
    CHECK_EQ_I64(test, page_bench_answer_num(open - 1u, PAGEREAD_YES), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_ANSWER_NUMBER, 0u));
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LOOK_PAUSE));
    CHECK_EQ_I64(test, page_bench_answer_num(page_bench_state()->last_num, PAGEREAD_YES), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_ANSWER_NUMBER, 0u));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_VERIFIER_UNAVAILABLE, WORK_NEXT_PERSON));
}

static void t_no_answer_at_all_stops(ctest_t *test) {
    CHECK(test, page_bench_reach(WORK_PAGE_STATE_LOOK));
    CHECK_EQ_I64(test, page_bench_ticks(PAGE_RUN_ANSWER_LIMIT_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1);
    CHECK_EQ_I64(test, page_bench_ticks(1u), EVTEST_OK);
    CHECK(test, page_bench_stopped(WORK_PAGE_WHY_NO_ANSWER, 0u));
    CHECK(test, page_bench_ended(WORK_RESULT_STOPPED, WORK_STOP_VERIFIER_UNAVAILABLE, WORK_NEXT_PERSON));
}

static void t_an_answer_from_an_earlier_run_is_not_heard(ctest_t *test) {
    CHECK(test, page_bench_begin());
    uint64_t old = page_bench_state()->open_num;
    work_run_stop_wanted wanted = {.reason = WORK_STOP_REQ_NOT_ALLOWED};
    CHECK_EQ_I64(test, page_bench_event(WORK_RUN_STOP_WANTED, &wanted, sizeof wanted), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
    CHECK_EQ_I64(test, page_bench_released(), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK(test, page_bench_rejected(WORK_REJECT_BUSY));
    CHECK_EQ_I64(test, page_bench_clear(PAGE_BENCH_SITE_ID), EVTEST_OK);
    CHECK_EQ_I64(test, page_bench_want(PAGE_BENCH_PLAN), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_state()->active, 1);
    uint64_t open = page_bench_state()->open_num;
    CHECK(test, open > old);
    CHECK_EQ_I64(test, page_bench_answer_num(old, PAGEREAD_YES), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_I64(test, page_bench_released_num(old), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_I64(test, page_bench_written_num(old, WORK_PAGE_LINK_GOOD), EVTEST_OK);
    CHECK_EQ_U64(test, page_bench_count(), 0);
    CHECK_EQ_U64(test, page_bench_state()->open_num, open);
}

CTEST_SUITE("page_run_answers",
            {"every_other_answer_is_a_stop", t_every_other_answer_is_a_stop},
            {"the_second_look_waits_for_nothing", t_the_second_look_waits_for_nothing},
            {"an_answer_to_another_question_stops", t_an_answer_to_another_question_stops},
            {"no_answer_at_all_stops", t_no_answer_at_all_stops},
            {"an_answer_from_an_earlier_run_is_not_heard", t_an_answer_from_an_earlier_run_is_not_heard})
