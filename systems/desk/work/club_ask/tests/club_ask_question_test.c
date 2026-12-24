#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_ask/tests/club_ask_bench.h"

static bool question_refused(const work_yes_wanted *question, uint8_t why) {
    work_yes_answered answer;
    if (!ask_ask(question, 0) || ask_answers(&answer) != 1u || ask_count(WORK_OUTCALL_WANT) != 0u) return false;
    return answer.yes == 0u && answer.why == why && answer.request_num == question->request_num && answer.sender == WORK_SENT_BY_CLUB;
}

static void t_the_question_says_what_is_agreed(ctest_t *test) {
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_PUBLISH));
    CHECK(test, ask_outputs_hold("\"arguments\":{\"action\":\"desk_renew\",\"job_id\":\"11111111111111111111111111111111\","
                                 "\"lease_seq\":42,\"question\":4,\"before\":\"publish\"}", 0u));
    CHECK(test, ask_outputs_hold("club.test.example/mcp", 0u));
}

static void t_without_the_facts_nothing_is_asked(ctest_t *test) {
    const work_yes_wanted question = ask_question(4u, WORK_YES_BEFORE_CHANGE);
    const work_club_job_content job = ask_job();
    CHECK(test, ask_open());
    CHECK(test, question_refused(&question, WORK_YES_WHY_SWITCHED_OFF));
    CHECK(test, ask_open() && ask_config());
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_JOB));
    CHECK(test, ask_open() && ask_config() && ask_job_sent(&job));
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_ACCOUNT));
    CHECK(test, ask_open() && ask_config() && ask_job_sent(&job) && ask_terms(NULL));
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_ACCOUNT));
}

static void t_the_terms_of_the_job_before_do_not_count(ctest_t *test) {
    const work_yes_wanted question = ask_question(4u, WORK_YES_BEFORE_CHANGE);
    work_club_job_content job = ask_job();
    job.lease_seq = ASK_LEASE + 1;
    CHECK(test, ask_ready() && ask_job_sent(&job));
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_ACCOUNT));
    CHECK(test, ask_terms("test_user"));
    work_yes_wanted next = ask_question(5u, WORK_YES_BEFORE_CHANGE);
    CHECK(test, question_refused(&next, WORK_YES_WHY_OTHER_ACCOUNT));
}

static void t_a_run_that_is_not_the_job_is_not_asked_for(ctest_t *test) {
    work_yes_wanted question = ask_question(4u, WORK_YES_BEFORE_CHANGE);
    question.plan_hash[31] ^= 1u;
    CHECK(test, ask_ready());
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_PLAYBOOK));
    question = ask_question(5u, WORK_YES_BEFORE_CHANGE);
    question.text_hash[0] ^= 1u;
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_CONTENT));
    question = ask_question(6u, WORK_YES_BEFORE_CHANGE);
    question.site_id = ASK_SITE + 1;
    CHECK(test, question_refused(&question, WORK_YES_WHY_OTHER_SITE));
}

static void t_a_dry_run_never_asks_to_publish(ctest_t *test) {
    for (uint8_t flags = 1u; flags <= 3u; flags++) {
        const work_yes_wanted question = ask_question(4u, WORK_YES_BEFORE_PUBLISH);
        work_club_job_content job = ask_job();
        job.flags = flags;
        CHECK(test, ask_open() && ask_config() && ask_job_sent(&job) && ask_terms("test_user"));
        CHECK(test, question_refused(&question, WORK_YES_WHY_NOT_ALLOWED));
    }
}

static void t_one_question_at_a_time_and_each_number_once(ctest_t *test) {
    const work_yes_wanted first = ask_question(4u, WORK_YES_BEFORE_CHANGE);
    const work_yes_wanted second = ask_question(5u, WORK_YES_BEFORE_PUBLISH);
    const ask_words words = ask_words_of(4u, "change");
    const ask_mail mail = {.body = ask_go_body(&words), .status = 200u, .at_s = 2};
    work_yes_answered answer;
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, ask_ask(&second, 1));
    CHECK_EQ_U64(test, ask_answers(&answer), 1u);
    CHECK_EQ_U64(test, answer.request_num, 5u);
    CHECK_EQ_U64(test, answer.why, WORK_YES_WHY_OTHER_QUESTION);
    CHECK(test, ask_mailed(&mail));
    CHECK_EQ_U64(test, ask_answers(&answer), 1u);
    CHECK_EQ_U64(test, answer.request_num, 4u);
    CHECK_EQ_U64(test, answer.yes, 1u);
    CHECK(test, ask_ask(&first, 3));
    CHECK_EQ_U64(test, ask_answers(&answer) + ask_count(WORK_OUTCALL_WANT), 0u);
}

static void t_the_key_stands_nowhere(ctest_t *test) {
    static const char *const refusals[] = {"lease_lost: made-up-key-value-1234", "Bearer made-up-key-value-1234"};
    ask_words words = ask_words_of(4u, "change");
    ask_mail mail = {.body = ask_stop_body(&words), .status = 200u, .at_s = 2};
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, ask_outputs_hold("THE_KEYS_NAME", 0u));
    CHECK(test, !ask_outputs_hold("THE_KEYS_NAME", WORK_OUTCALL_REQUEST_HEADERS));
    CHECK(test, ask_mailed(&mail));
    CHECK(test, !ask_outputs_hold(ask_key_value, 0u) && !ask_outputs_hold("THE_KEYS_NAME", 0u));
    for (uint32_t index = 0u; index < 2u; index++) {
        mail.body = ask_body(refusals[index], true);
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, ask_mailed(&mail));
        CHECK_EQ_U64(test, ask_count(WORK_CLUB_ANSWER), 1u);
        CHECK(test, !ask_outputs_hold(ask_key_value, 0u) && !ask_outputs_hold("THE_KEYS_NAME", 0u));
    }
}

CTEST_SUITE("club_ask_question", {"the_question_says_what_is_agreed", t_the_question_says_what_is_agreed},
            {"without_the_facts_nothing_is_asked", t_without_the_facts_nothing_is_asked},
            {"the_terms_of_the_job_before_do_not_count", t_the_terms_of_the_job_before_do_not_count},
            {"a_run_that_is_not_the_job_is_not_asked_for", t_a_run_that_is_not_the_job_is_not_asked_for},
            {"a_dry_run_never_asks_to_publish", t_a_dry_run_never_asks_to_publish},
            {"one_question_at_a_time_and_each_number_once", t_one_question_at_a_time_and_each_number_once},
            {"the_key_stands_nowhere", t_the_key_stands_nowhere})
