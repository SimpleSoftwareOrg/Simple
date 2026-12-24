#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_yes/tests/run_yes_bench.h"

static uint8_t yes_why(const work_yes_wanted *question, int64_t after_s) {
    static work_yes_answered answer;
    if (yes_ask(question, after_s, &answer) != 1u) return UINT8_MAX;
    return answer.yes == (answer.why == WORK_YES_WHY_NONE ? 1u : 0u) ? answer.why : UINT8_MAX;
}

static uint8_t yes_start_why(uint8_t text_seed, uint16_t site_id, int64_t after_s) {
    static uint8_t plan[WORK_HASH_BYTES], site[WORK_HASH_BYTES], text[WORK_HASH_BYTES];
    memset(plan, 10, sizeof plan);
    memset(site, 11, sizeof site);
    memset(text, text_seed, sizeof text);
    const run_yes_start start = {.plan_hash = plan, .site_hash = site, .text_hash = text, .time_us = yes_now + after_s * yes_second, .site_id = site_id};
    return run_yes_start_problem(&yes_storage, &start);
}

static void t_the_yes_answers_its_own_run(ctest_t *test) {
    static work_yes_answered answer;
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_running(&given));
    CHECK_EQ_U64(test, yes_ask(&question, 5, &answer), 1u);
    CHECK_EQ_U64(test, answer.yes, 1u);
    CHECK_EQ_U64(test, answer.why, WORK_YES_WHY_NONE);
    CHECK_EQ_U64(test, answer.request_num, 1u);
    CHECK_EQ_U64(test, answer.run_id, YES_RUN);
    CHECK_EQ_U64(test, answer.before, WORK_YES_BEFORE_CHANGE);
    CHECK_EQ_U64(test, answer.sender, WORK_SENT_BY_HOST);
    CHECK_EQ_I64(test, answer.asked_time_us, yes_now + 5 * yes_second);
    CHECK_EQ_I64(test, answer.end_time_us, given.end_time_us);
}

static void t_a_plan_that_is_not_our_test_page_never_gets_the_hosts_yes(ctest_t *test) {
    static work_yes_answered answer;
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_open(0u));
    CHECK(test, yes_give(&given, 0));
    CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_SWITCHED_OFF);
    CHECK(test, yes_run_starts(YES_RUN));
    CHECK_EQ_U64(test, yes_ask(&question, 5, &answer), 1u);
    CHECK_EQ_U64(test, answer.yes, 0u);
    CHECK_EQ_U64(test, answer.why, WORK_YES_WHY_SWITCHED_OFF);
    CHECK_EQ_U64(test, answer.sender, 0u);
}

static void t_another_plan_loaded_later_does_not_lend_its_mark(ctest_t *test) {
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_running(&given));
    CHECK(test, yes_plan(20u, 1u));
    CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_OTHER_PLAN);
    CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 5), WORK_YES_WHY_OTHER_PLAN);
}

static void t_without_a_yes_nothing_starts(ctest_t *test) {
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_open(1u));
    CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_NOT_GIVEN);
    CHECK(test, yes_run_starts(YES_RUN));
    CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_NOT_GIVEN);
}

static void t_a_yes_is_for_one_run(ctest_t *test) {
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_open(1u));
    CHECK(test, yes_give(&given, 0));
    CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_NONE);
    CHECK(test, yes_run_starts(YES_RUN));
    CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_USED);
    CHECK(test, yes_run_ends(YES_RUN));
    CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 3), WORK_YES_WHY_USED);
    CHECK(test, yes_run_starts(YES_RUN + 1u));
    question.run_id = YES_RUN + 1u;
    CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_USED);
}

static void t_each_field_of_the_yes_counts(ctest_t *test) {
    static const uint8_t wanted[] = {WORK_YES_WHY_OTHER_PLAYBOOK, WORK_YES_WHY_OTHER_PLAYBOOK, WORK_YES_WHY_OTHER_TEXT, WORK_YES_WHY_OTHER_SITE};
    for (size_t field = 0u; field < sizeof wanted; field++) {
        work_run_yes_set given = yes_event();
        uint8_t *const hashes[] = {given.plan_hash, given.site_hash, given.text_hash, given.site_key};
        hashes[field][31] ^= 1u;
        CHECK(test, yes_open(1u));
        CHECK(test, yes_give(&given, 0));
        CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), wanted[field]);
    }
    const work_run_yes_set given = yes_event();
    CHECK(test, yes_running(&given));
    work_yes_wanted question = yes_question(1u);
    question.text_hash[0] ^= 1u;
    CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_OTHER_TEXT);
    question = yes_question(2u);
    question.site_id++;
    CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_OTHER_SITE);
}

static void t_a_yes_ends_in_the_middle_of_a_run(ctest_t *test) {
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_running(&given));
    CHECK_EQ_U64(test, yes_why(&question, 599), WORK_YES_WHY_NONE);
    question.request_num = 2u;
    CHECK_EQ_U64(test, yes_why(&question, 600), WORK_YES_WHY_OVER);
    question.request_num = 3u;
    CHECK_EQ_U64(test, yes_why(&question, -1), WORK_YES_WHY_OVER);
}

static void t_taken_back_by_anybody(ctest_t *test) {
    for (uint8_t sender = WORK_SENT_BY_HOST; sender <= WORK_SENT_BY_MAX; sender++) {
        const work_run_yes_set given = yes_event();
        const work_run_yes_set back = {.sender = sender};
        work_yes_wanted question = yes_question(1u);
        CHECK(test, yes_running(&given));
        CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_NONE);
        CHECK(test, yes_give(&back, 6));
        question.request_num = 2u;
        CHECK_EQ_U64(test, yes_why(&question, 7), WORK_YES_WHY_TAKEN_BACK);
        CHECK(test, yes_give(&given, 8));
        question.request_num = 3u;
        CHECK_EQ_U64(test, yes_why(&question, 9), WORK_YES_WHY_TAKEN_BACK);
    }
}

static work_run_yes_set yes_faulty(uint32_t fault) {
    work_run_yes_set event = yes_event();
    if (fault == 0u) event.sender = WORK_SENT_BY_CLUB;
    if (fault == 1u) event.person_id = 0u;
    if (fault == 2u) event.end_time_us = event.given_time_us + (int64_t)(WORK_YES_HOST_MOST_S + 1) * yes_second;
    if (fault == 3u) event.end_time_us = event.given_time_us;
    if (fault == 4u) event.given_time_us += 60 * yes_second;
    if (fault == 5u) memset(event.plan_hash, 0, sizeof event.plan_hash);
    if (fault == 6u) memset(event.site_hash, 0, sizeof event.site_hash);
    if (fault == 7u) memset(event.text_hash, 0, sizeof event.text_hash);
    if (fault == 8u) memset(event.site_key, 0, sizeof event.site_key);
    return event;
}

static void t_a_yes_that_is_not_whole_is_none(ctest_t *test) {
    const work_run_yes_set good = yes_event();
    for (uint32_t fault = 0u; fault < 9u; fault++) {
        const work_run_yes_set given = yes_faulty(fault);
        CHECK(test, yes_open(1u));
        CHECK(test, yes_give(&given, 0));
        CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_NOT_GIVEN);
        CHECK(test, yes_give(&good, 0));
        CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_NONE);
        CHECK(test, yes_give(&given, 0));
        CHECK_EQ_U64(test, yes_start_why(12u, YES_SITE, 1), WORK_YES_WHY_TAKEN_BACK);
    }
}

static void t_a_question_is_answered_once(ctest_t *test) {
    static work_yes_answered answer;
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(5u);
    CHECK(test, yes_running(&given));
    CHECK_EQ_U64(test, yes_ask(&question, 5, &answer), 1u);
    CHECK_EQ_U64(test, yes_ask(&question, 6, &answer), 0u);
    question.request_num = 4u;
    CHECK_EQ_U64(test, yes_ask(&question, 6, &answer), 0u);
    question = yes_question(6u);
    question.run_id++;
    CHECK_EQ_U64(test, yes_ask(&question, 6, &answer), 0u);
    CHECK(test, yes_run_ends(YES_RUN));
    question = yes_question(7u);
    CHECK_EQ_U64(test, yes_ask(&question, 7, &answer), 0u);
}

static void t_the_state_comes_back_from_the_log(ctest_t *test) {
    static run_yes_state before;
    const work_run_yes_set given = yes_event();
    work_yes_wanted question = yes_question(1u);
    CHECK(test, yes_running(&given));
    CHECK_EQ_U64(test, yes_why(&question, 5), WORK_YES_WHY_NONE);
    before = yes_storage;
    CHECK_EQ_I64(test, evtest_kit_refold(&yes_kit), EVTEST_OK);
    CHECK_EQ_MEM(test, &before, sizeof before, &yes_storage, sizeof yes_storage);
}

CTEST_SUITE("run_yes_host",
            {"the_yes_answers_its_own_run", t_the_yes_answers_its_own_run},
            {"a_plan_that_is_not_our_test_page_never_gets_the_hosts_yes", t_a_plan_that_is_not_our_test_page_never_gets_the_hosts_yes},
            {"another_plan_loaded_later_does_not_lend_its_mark", t_another_plan_loaded_later_does_not_lend_its_mark},
            {"without_a_yes_nothing_starts", t_without_a_yes_nothing_starts},
            {"a_yes_is_for_one_run", t_a_yes_is_for_one_run},
            {"each_field_of_the_yes_counts", t_each_field_of_the_yes_counts},
            {"a_yes_ends_in_the_middle_of_a_run", t_a_yes_ends_in_the_middle_of_a_run},
            {"taken_back_by_anybody", t_taken_back_by_anybody},
            {"a_yes_that_is_not_whole_is_none", t_a_yes_that_is_not_whole_is_none},
            {"a_question_is_answered_once", t_a_question_is_answered_once},
            {"the_state_comes_back_from_the_log", t_the_state_comes_back_from_the_log})
