#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_ask/tests/club_ask_bench.h"

static bool time_go_at(uint64_t number, int64_t at_s) {
    const ask_words words = ask_words_of(number, "change");
    const ask_mail mail = {.body = ask_go_body(&words), .status = 200u, .at_s = at_s};
    return ask_mailed(&mail);
}

static bool time_no(uint8_t why) {
    work_yes_answered answer;
    return ask_answers(&answer) == 1u && answer.yes == 0u && answer.why == why && answer.end_time_us == 0;
}

static bool time_silent(void) {
    work_yes_answered answer;
    return ask_answers(&answer) == 0u;
}

static bool time_run_ends(uint32_t run_id) {
    const work_run_ended event = {.run_id = run_id, .result = WORK_RESULT_STOPPED, .next_action = WORK_NEXT_NONE};
    return ask_send(WORK_RUN_ENDED, &event, sizeof event, 3);
}

static void t_no_answer_in_ten_seconds_is_a_no(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    for (int64_t second = 1; second < 10; second++) {
        CHECK(test, ask_tick(0u, second));
        CHECK(test, time_silent());
        CHECK_EQ_U64(test, ask_count(WORK_CLOCK_WAKE), 1u);
    }
    CHECK(test, ask_tick(0u, 9));
    CHECK(test, time_no(WORK_YES_WHY_NO_ANSWER));
    CHECK_EQ_U64(test, ask_storage.open, 0u);
}

static void t_a_late_answer_changes_nothing(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, ask_tick(9u, 5));
    CHECK(test, time_no(WORK_YES_WHY_NO_ANSWER));
    CHECK(test, time_go_at(4u, 6));
    CHECK(test, time_silent());
    CHECK_EQ_U64(test, ask_count(WORK_OUTCALL_RESULT), 1u);
}

static void t_a_late_answer_without_a_tick_is_a_no(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, time_go_at(4u, 10));
    CHECK(test, time_no(WORK_YES_WHY_NO_ANSWER));
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, time_go_at(4u, 9));
    CHECK(test, !time_no(WORK_YES_WHY_NO_ANSWER));
}

static void t_a_clock_set_back_is_a_no(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, time_go_at(4u, -1));
    CHECK(test, time_no(WORK_YES_WHY_NO_ANSWER));
}

static void t_the_answer_for_another_run_is_not_heard(ctest_t *test) {
    work_yes_wanted next = ask_question(5u, WORK_YES_BEFORE_CHANGE);
    work_yes_answered answer;
    next.run_id = ASK_RUN + 1;
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, time_run_ends(ASK_RUN));
    CHECK(test, ask_ask(&next, 4));
    CHECK(test, time_go_at(4u, 5));
    CHECK(test, time_silent());
    CHECK_EQ_U64(test, ask_count(WORK_OUTCALL_RESULT), 1u);
    CHECK(test, ask_go(6));
    CHECK(test, time_go_at(5u, 7));
    CHECK_EQ_U64(test, ask_answers(&answer), 1u);
    CHECK_EQ_U64(test, answer.yes, 1u);
    CHECK_EQ_U64(test, answer.run_id, ASK_RUN + 1);
}

static void t_the_answer_to_the_question_before_is_a_no(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, time_go_at(3u, 2));
    CHECK(test, time_no(WORK_YES_WHY_OTHER_QUESTION));
}

static void t_a_question_of_an_ended_run_is_not_sent(ctest_t *test) {
    const work_yes_wanted question = ask_question(4u, WORK_YES_BEFORE_CHANGE);
    CHECK(test, ask_ready());
    CHECK(test, ask_ask(&question, 0));
    CHECK(test, time_run_ends(ASK_RUN));
    CHECK(test, ask_go(4));
    CHECK_EQ_U64(test, ask_count(WORK_OUTCALL_REQUEST_HEADERS), 0u);
    CHECK_EQ_U64(test, ask_count(WORK_OUTCALL_RESULT), 1u);
}

static void t_a_restart_ends_the_question_with_a_no(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    uint64_t flight = ask_storage.flight_seq;
    CHECK_EQ_I64(test, evtest_kit_start(&ask_kit, 2u, ask_now + 2000000), EVTEST_OK);
    CHECK(test, time_no(WORK_YES_WHY_RESTART));
    ask_storage.flight_seq = flight;
    CHECK(test, time_go_at(4u, 3));
    CHECK(test, time_silent());
}

static void t_a_call_that_ends_without_an_answer_is_a_no(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    outcall_done event = {.call = ask_storage.call + 1u, .service = CLUB_ASK_SERVICE, .operation = CLUB_ASK_OPERATION,
                          .outcome = OUTCALL_OUTCOME_LOST};
    CHECK(test, ask_send(WORK_OUTCALL_DONE, &event, sizeof event, 2));
    CHECK(test, time_silent());
    event.call = ask_storage.call;
    CHECK(test, ask_send(WORK_OUTCALL_DONE, &event, sizeof event, 2));
    CHECK(test, time_no(WORK_YES_WHY_NO_ANSWER));
}

CTEST_SUITE("club_ask_time", {"no_answer_in_ten_seconds_is_a_no", t_no_answer_in_ten_seconds_is_a_no},
            {"a_late_answer_changes_nothing", t_a_late_answer_changes_nothing},
            {"a_late_answer_without_a_tick_is_a_no", t_a_late_answer_without_a_tick_is_a_no},
            {"a_clock_set_back_is_a_no", t_a_clock_set_back_is_a_no},
            {"the_answer_for_another_run_is_not_heard", t_the_answer_for_another_run_is_not_heard},
            {"the_answer_to_the_question_before_is_a_no", t_the_answer_to_the_question_before_is_a_no},
            {"a_question_of_an_ended_run_is_not_sent", t_a_question_of_an_ended_run_is_not_sent},
            {"a_restart_ends_the_question_with_a_no", t_a_restart_ends_the_question_with_a_no},
            {"a_call_that_ends_without_an_answer_is_a_no", t_a_call_that_ends_without_an_answer_is_a_no})
