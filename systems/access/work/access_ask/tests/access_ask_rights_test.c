#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static const char *const all_args[ACCESS_TOOL_COUNT] = {
    "{}",
    "{}",
    "{}",
    "{}",
    "{\"invitation\":4}",
    "{\"person\":2}",
    "{\"person\":3}",
    "{\"person\":5,\"project\":90}",
    "{\"person\":5,\"project\":80}",
    "{}",
    "{\"passkey\":10}",
    "{}",
    "{\"session\":9}",
    "{}",
    "{\"act\":500}",
    "{}",
    "{}",
    "{\"machine\":15,\"public_part\":\"age1pq1abc\"}",
    "{\"opener\":4,\"why\":\"gone\"}",
    "{\"opener\":2,\"public_part\":\"age1pq1abc\"}",
    "{\"event\":7,\"system\":3,\"why\":\"complaint\"}",
};

static void check_agent_wait(ctest_t *test, uint16_t tool, uint16_t kind) {
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_READER, tool, all_args[tool]), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, kind);
    if (kind == ACCESS_KIND_ACTS_ASKED) {
        acts_asked asked;
        memcpy(&asked, payload, sizeof asked);
        CHECK_EQ_U64(test, asked.asker_class, ACTS_ASKER_AGENT);
    } else if (kind == ACCESS_KIND_KEYRING_OPENER_ASKED) {
        keyring_opener_asked asked;
        memcpy(&asked, payload, sizeof asked);
        CHECK_EQ_U64(test, asked.asker_class, KEYRING_ASKER_AGENT);
    } else {
        looks_asked asked;
        memcpy(&asked, payload, sizeof asked);
        CHECK_EQ_U64(test, asked.asker_class, LOOKS_ASKER_AGENT);
    }
}

static void t_an_agent_can_list_and_ask_and_nothing_more(ctest_t *test) {
    static const uint16_t lists[] = {0, 1, 2, 9, 11, 13, 15, 16};
    static const uint16_t blocked[] = {3, 4, 5, 8, 10, 12, 14};
    access_answered answer;
    for (uint32_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_READER, lists[index], all_args[lists[index]]), EVTEST_OK);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_LIST);
    }
    check_agent_wait(test, 6, ACCESS_KIND_ACTS_ASKED);
    check_agent_wait(test, 7, ACCESS_KIND_ACTS_ASKED);
    check_agent_wait(test, 17, ACCESS_KIND_KEYRING_OPENER_ASKED);
    check_agent_wait(test, 18, ACCESS_KIND_ACTS_ASKED);
    check_agent_wait(test, 19, ACCESS_KIND_KEYRING_OPENER_ASKED);
    check_agent_wait(test, 20, ACCESS_KIND_LOOKS_ASKED);
    for (uint32_t index = 0; index < sizeof blocked / sizeof blocked[0]; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_READER, blocked[index], all_args[blocked[index]]), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
        CHECK_EQ_U64(test, answer.refusal, ACCESS_FOR_PEOPLE);
    }
}

static void t_an_agent_learns_nothing_from_a_rule(ctest_t *test) {
    static const char *const cases[] = {"{\"person\":99}", "{\"person\":1}", "{\"person\":2}"};
    access_answered answers[3];
    for (uint32_t index = 0; index < 3u; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_READER, 6, cases[index]), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answers[index], NULL));
        CHECK_EQ_U64(test, answers[index].outcome, ACCESS_REFUSED);
        CHECK_EQ_U64(test, answers[index].refusal, ACCESS_NOT_POSSIBLE);
    }
    CHECK_EQ_U64(test, answers[0].number, answers[1].number);
    CHECK_EQ_U64(test, answers[0].second, answers[1].second);
    CHECK_EQ_U64(test, answers[0].text_bytes, answers[1].text_bytes);
    CHECK_EQ_U64(test, answers[0].outcome, answers[2].outcome);
    CHECK_EQ_U64(test, answers[0].refusal, answers[2].refusal);
}

static void t_an_agent_hears_no_reason_from_any_tool(ctest_t *test) {
    static const struct {
        const char *json;
        uint16_t tool;
    } cases[] = {
        {"{\"person\":99,\"project\":90}", 7},
        {"{\"person\":5,\"project\":80}", 7},
        {"{\"machine\":12,\"public_part\":\"age1pq1abc\"}", 17},
        {"{\"opener\":9,\"why\":\"gone\"}", 18},
        {"{\"opener\":2,\"why\":\"gone\"}", 18},
        {"{\"opener\":9,\"public_part\":\"age1pq1abc\"}", 19},
        {"{\"opener\":1,\"public_part\":\"age1pq1abc\"}", 19},
    };
    access_answered answer;
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_READER, cases[index].tool, cases[index].json), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
        CHECK_EQ_U64(test, answer.refusal, ACCESS_NOT_POSSIBLE);
    }
}

static void t_what_is_for_owners_is_refused_to_a_member(ctest_t *test) {
    static const uint16_t tools[] = {3, 4, 5, 6, 7, 8, 17, 18, 19};
    access_answered answer;
    for (uint32_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(3, CALL_CALLER_PERSON, tools[index], all_args[tools[index]]), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
        CHECK_EQ_U64(test, answer.refusal, ACCESS_OWNERS_ONLY);
    }
}

static void t_every_caller_but_one_is_a_program(ctest_t *test) {
    access_answered answer;
    for (uint8_t caller = 1; caller <= CALL_CALLER_MAX; caller++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, caller, 3, "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, caller == CALL_CALLER_PERSON ? ACCESS_PAGE : ACCESS_REFUSED);
        CHECK_EQ_U64(test, answer.refusal, caller == CALL_CALLER_PERSON ? ACCESS_NOT_REFUSED : ACCESS_FOR_PEOPLE);
    }
}

static void t_a_stranger_is_not_known(ctest_t *test) {
    static const uint32_t strangers[] = {0, 99};
    access_answered answer;
    for (uint32_t index = 0; index < 2u; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(strangers[index], CALL_CALLER_PERSON, 0, "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
        CHECK_EQ_U64(test, answer.refusal, ACCESS_NOT_KNOWN);
    }
}

static void check_bad_arg_order(ctest_t *test, const call_request *call, const char *json, const char *expected) {
    access_answered answer;
    const unsigned char *tail = NULL;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_send(call, json, strlen(json) & UINT32_MAX, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, &tail));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_BAD_ARGUMENTS);
    CHECK_EQ_U64(test, answer.refusal, ACCESS_NOT_REFUSED);
    CHECK_EQ_U64(test, answer.text_bytes, strlen(expected));
    CHECK(test, memcmp(tail, expected, strlen(expected)) == 0);
}

static void t_arguments_checked_before_rights(ctest_t *test) {
    call_request non_owner = access_ask_bench_make(2, CALL_CALLER_PERSON, 4, 2);
    call_request agent = access_ask_bench_make(1, CALL_CALLER_READER, 4, 2);
    call_request stranger = access_ask_bench_make(99, CALL_CALLER_PERSON, 0, 12);
    call_request zero_person = access_ask_bench_make(0, CALL_CALLER_PERSON, 4, 2);
    check_bad_arg_order(test, &non_owner, "{}", "invitation is required");
    check_bad_arg_order(test, &agent, "{}", "invitation is required");
    check_bad_arg_order(test, &stranger, "{\"after\":-1}", "after must be an integer from 0 to 9223372036854775807");
    check_bad_arg_order(test, &zero_person, "{}", "invitation is required");
}

CTEST_SUITE("access_ask_rights",
            {"an_agent_can_list_and_ask_and_nothing_more", t_an_agent_can_list_and_ask_and_nothing_more},
            {"an_agent_learns_nothing_from_a_rule", t_an_agent_learns_nothing_from_a_rule},
            {"an_agent_hears_no_reason_from_any_tool", t_an_agent_hears_no_reason_from_any_tool},
            {"what_is_for_owners_is_refused_to_a_member", t_what_is_for_owners_is_refused_to_a_member},
            {"every_caller_but_one_is_a_program", t_every_caller_but_one_is_a_program},
            {"a_stranger_is_not_known", t_a_stranger_is_not_known},
            {"arguments_checked_before_rights", t_arguments_checked_before_rights})
