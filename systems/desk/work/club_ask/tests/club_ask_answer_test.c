#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_ask/tests/club_ask_bench.h"

enum { ANSWER_ROWS = 9, ANSWER_SECOND = 1000000 };

typedef struct answer_row {
    ask_words words;
    uint8_t why;
} answer_row;

static bool answer_judged(const char *body, uint8_t why, uint8_t code) {
    const ask_mail mail = {.body = body, .status = 200u, .at_s = 2};
    work_yes_answered answer;
    if (!ask_mailed(&mail) || ask_answers(&answer) != 1u || ask_count(WORK_OUTCALL_RESULT) != 1u) return false;
    return answer.yes == (why == 0u ? 1u : 0u) && answer.why == why && answer.code == code && ask_storage.open == 0u;
}

static void t_a_go_that_is_equal_in_every_field_is_a_yes(ctest_t *test) {
    static const char *const names[] = {"open", "change", "publish", "lease"};
    for (uint8_t before = 1u; before <= WORK_YES_BEFORE_MAX; before++) {
        ask_words words = ask_words_of(4u, names[before - 1u]);
        work_yes_answered answer;
        CHECK(test, ask_asked(4u, before));
        CHECK(test, answer_judged(ask_go_body(&words), WORK_YES_WHY_NONE, 0u));
        CHECK_EQ_U64(test, ask_answers(&answer), 1u);
        CHECK_EQ_U64(test, answer.request_num, 4u);
        CHECK_EQ_U64(test, answer.run_id, ASK_RUN);
        CHECK_EQ_U64(test, answer.before, before);
        CHECK_EQ_U64(test, answer.sender, WORK_SENT_BY_CLUB);
        CHECK_EQ_I64(test, answer.asked_time_us, ask_now);
        CHECK_EQ_I64(test, answer.end_time_us, ask_now + 20 * ANSWER_SECOND);
    }
}

static void t_a_yes_ends_with_the_lease(ctest_t *test) {
    ask_words words = ask_words_of(4u, "change");
    work_yes_answered answer;
    words.lease_end_s = ask_now / ANSWER_SECOND + 12;
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged(ask_go_body(&words), WORK_YES_WHY_NONE, 0u));
    CHECK_EQ_U64(test, ask_answers(&answer), 1u);
    CHECK_EQ_I64(test, answer.end_time_us, ask_now + 12 * ANSWER_SECOND);
    words.lease_end_s = ask_now / ANSWER_SECOND + 2;
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged(ask_go_body(&words), WORK_YES_WHY_UNUSABLE, 0u));
}

static void answer_make_rows(answer_row rows[ANSWER_ROWS]) {
    static const uint8_t reasons[ANSWER_ROWS] = {
        WORK_YES_WHY_OTHER_QUESTION, WORK_YES_WHY_OTHER_QUESTION, WORK_YES_WHY_OTHER_JOB, WORK_YES_WHY_OTHER_JOB, WORK_YES_WHY_OTHER_CONTENT,
        WORK_YES_WHY_OTHER_TEXT, WORK_YES_WHY_OTHER_SITE, WORK_YES_WHY_OTHER_PLAYBOOK, WORK_YES_WHY_OTHER_FLAGS};
    for (uint32_t index = 0u; index < ANSWER_ROWS; index++) rows[index] = (answer_row){ask_words_of(4u, "change"), reasons[index]};
    rows[0].words.before = "open";
    rows[1].words.question = 3u;
    rows[2].words.lease_seq = ASK_LEASE - 1u;
    rows[3].words.job_id = "11111111111111111111111111111112";
    rows[4].words.content = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbc";
    rows[5].words.text = "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccd";
    rows[6].words.site = ASK_SITE + 1u;
    rows[7].words.playbook = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab";
    rows[8].words.flags = 1u;
}

static void t_a_go_that_differs_in_one_field_is_a_no(ctest_t *test) {
    static answer_row rows[ANSWER_ROWS];
    answer_make_rows(rows);
    for (uint32_t index = 0u; index < ANSWER_ROWS; index++) {
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, answer_judged(ask_go_body(&rows[index].words), rows[index].why, 0u));
    }
}

static void t_another_account_is_a_no(ctest_t *test) {
    static const char *const others[] = {"test_user2", "test_use", "Test_user"};
    for (uint32_t index = 0u; index < 3u; index++) {
        ask_words words = ask_words_of(4u, "change");
        words.account = others[index];
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, answer_judged(ask_go_body(&words), WORK_YES_WHY_OTHER_ACCOUNT, 0u));
    }
}

static void t_a_stop_is_a_no_with_its_code(ctest_t *test) {
    static const uint8_t codes[] = {1u, 14u, 21u, 22u, 62u, 63u};
    for (uint32_t index = 0u; index < sizeof codes; index++) {
        ask_words words = ask_words_of(4u, "change");
        words.code = codes[index];
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, answer_judged(ask_stop_body(&words), WORK_YES_WHY_CLUB_STOPS, codes[index]));
    }
    ask_words other = ask_words_of(3u, "change");
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged(ask_stop_body(&other), WORK_YES_WHY_OTHER_QUESTION, 0u));
}

static void t_a_refusal_is_a_no_that_says_which(ctest_t *test) {
    static const struct { const char *text; uint8_t why; } rows[] = {
        {"lease_lost", WORK_YES_WHY_LEASE_LOST}, {"job_unknown", WORK_YES_WHY_NOT_ALLOWED}, {"not_allowed", WORK_YES_WHY_NOT_ALLOWED},
        {"invalid_argument: before", WORK_YES_WHY_OLD_CLUB}, {"unavailable", WORK_YES_WHY_UNUSABLE}, {"", WORK_YES_WHY_UNUSABLE}};
    for (uint32_t index = 0u; index < sizeof rows / sizeof rows[0]; index++) {
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, answer_judged(ask_body(rows[index].text, true), rows[index].why, 0u));
    }
}

static void t_an_unreadable_answer_is_a_no(ctest_t *test) {
    ask_words words = ask_words_of(4u, "change");
    static char whole[ASK_BODY_ROOM];
    const size_t len = strlen(ask_go_body(&words));
    memcpy(whole, ask_go_body(&words), len + 1u);
    for (size_t cut = 1u; cut < len; cut += 7u) {
        char kept = whole[cut];
        whole[cut] = '\0';
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, answer_judged(whole, WORK_YES_WHY_UNUSABLE, 0u));
        whole[cut] = kept;
    }
    words.more = ",\"extra\":1";
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged(ask_go_body(&words), WORK_YES_WHY_UNUSABLE, 0u));
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged(ask_body("{\"status\":\"ok\",\"lease_end_utc\":1704067500}", false), WORK_YES_WHY_UNUSABLE, 0u));
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged("{\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32603,\"message\":\"internal\"}}", WORK_YES_WHY_UNUSABLE, 0u));
}

static void t_a_go_inside_an_error_is_a_no(ctest_t *test) {
    ask_words words = ask_words_of(4u, "change");
    static char error[ASK_BODY_ROOM];
    const char *body = ask_go_body(&words);
    const size_t len = strlen(body);
    CHECK(test, len > 7u);
    memcpy(error, body, len + 1u);
    memcpy(error + len - 7u, "true}}", 7u);
    CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
    CHECK(test, answer_judged(error, WORK_YES_WHY_UNUSABLE, 0u));
}

static void t_a_failed_call_is_a_no(ctest_t *test) {
    ask_words words = ask_words_of(4u, "change");
    const char *body = ask_go_body(&words);
    const struct { ask_mail mail; uint8_t why; } rows[] = {
        {{.body = body, .status = 500u, .at_s = 2}, WORK_YES_WHY_UNUSABLE}, {{.body = body, .status = 204u, .at_s = 2}, WORK_YES_WHY_UNUSABLE},
        {{.body = body, .status = 200u, .blob_fault = 1u, .at_s = 2}, WORK_YES_WHY_UNUSABLE},
        {{.body = body, .status = 200u, .blob_fault = 2u, .at_s = 2}, WORK_YES_WHY_UNUSABLE},
        {{.body = NULL, .status = 200u, .at_s = 2}, WORK_YES_WHY_UNUSABLE},
        {{.body = body, .status = 200u, .outcome = OUTCALL_OUTCOME_TIMEOUT, .at_s = 2}, WORK_YES_WHY_NO_ANSWER}};
    for (uint32_t index = 0u; index < sizeof rows / sizeof rows[0]; index++) {
        work_yes_answered answer;
        CHECK(test, ask_asked(4u, WORK_YES_BEFORE_CHANGE));
        CHECK(test, ask_mailed(&rows[index].mail));
        CHECK_EQ_U64(test, ask_answers(&answer), 1u);
        CHECK_EQ_U64(test, answer.yes, 0u);
        CHECK_EQ_U64(test, answer.why, rows[index].why);
    }
}

CTEST_SUITE("club_ask_answer", {"a_go_that_is_equal_in_every_field_is_a_yes", t_a_go_that_is_equal_in_every_field_is_a_yes},
            {"a_yes_ends_with_the_lease", t_a_yes_ends_with_the_lease},
            {"a_go_that_differs_in_one_field_is_a_no", t_a_go_that_differs_in_one_field_is_a_no},
            {"another_account_is_a_no", t_another_account_is_a_no}, {"a_stop_is_a_no_with_its_code", t_a_stop_is_a_no_with_its_code},
            {"a_refusal_is_a_no_that_says_which", t_a_refusal_is_a_no_that_says_which},
            {"an_unreadable_answer_is_a_no", t_an_unreadable_answer_is_a_no}, {"a_go_inside_an_error_is_a_no", t_a_go_inside_an_error_is_a_no},
            {"a_failed_call_is_a_no", t_a_failed_call_is_a_no})
