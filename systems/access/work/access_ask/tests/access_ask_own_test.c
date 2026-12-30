#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static uint8_t call_refused(ctest_t *test, uint32_t actor, uint16_t tool, const char *json) {
    access_answered answer;
    CHECK_EQ_I64(test, access_ask_bench_call(actor, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
    return answer.refusal;
}

static void t_every_list_answers_with_a_list(ctest_t *test) {
    static const uint16_t lists[] = {0, 1, 2, 9, 11, 13, 15, 16};
    access_answered answer;
    for (uint32_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(2, CALL_CALLER_PERSON, lists[index], "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_LIST);
    }
}

static void t_after_is_kept(ctest_t *test) {
    static const uint16_t lists[] = {0, 1, 13, 15};
    access_answered answer;
    for (uint32_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        call_request call = access_ask_bench_make(1, CALL_CALLER_PERSON, lists[index], 11);
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_send(&call, "{\"after\":5}", 11, false), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_LIST);
        CHECK_EQ_U64(test, answer.number, 5);
        CHECK(test, memcmp(&answer.call, &call, sizeof call) == 0);
    }
}

static void t_invite_gives_an_address_and_no_code(ctest_t *test) {
    access_answered answer;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 3, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_PAGE);
    CHECK_EQ_U64(test, answer.refusal, ACCESS_NOT_REFUSED);
    CHECK_EQ_U64(test, answer.number, 0);
    CHECK_EQ_U64(test, answer.first, 0);
    CHECK_EQ_U64(test, answer.second, 0);
    CHECK_EQ_U64(test, answer.text_bytes, 0);
    CHECK_EQ_U64(test, call_refused(test, 2, 3, "{}"), ACCESS_OWNERS_ONLY);
}

static void t_only_an_own_passkey_goes(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    passkeys_removed removed;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(5, CALL_CALLER_PERSON, 10, "{\"passkey\":50}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_PASSKEYS_REMOVED);
    memcpy(&removed, payload, sizeof removed);
    CHECK_EQ_U64(test, removed.key, 50);
    CHECK_EQ_U64(test, removed.person, 5);
    CHECK_EQ_U64(test, removed.by_person, 5);
    CHECK_EQ_U64(test, removed.why, PASSKEYS_REMOVED_BY_HAND);
    CHECK_EQ_U64(test, call_refused(test, 5, 10, "{\"passkey\":20}"), ACCESS_NOT_THERE);
    CHECK_EQ_U64(test, call_refused(test, 5, 10, "{\"passkey\":999}"), ACCESS_NOT_THERE);
    CHECK_EQ_U64(test, call_refused(test, 2, 10, "{\"passkey\":20}"), ACCESS_LAST_PASSKEY);
    CHECK_EQ_U64(test, call_refused(test, 1, 10, "{\"passkey\":10}"), ACCESS_NEEDS_SECOND);
}

static void t_only_an_own_session_ends(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    passkeys_session_ended ended;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(5, CALL_CALLER_PERSON, 12, "{\"session\":8}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_PASSKEYS_SESSION_ENDED);
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.session, 8);
    CHECK_EQ_U64(test, ended.how, PASSKEYS_ENDED_FROM_OTHER);
    CHECK_EQ_U64(test, call_refused(test, 5, 12, "{\"session\":9}"), ACCESS_NOT_THERE);
    CHECK_EQ_U64(test, call_refused(test, 5, 12, "{\"session\":99}"), ACCESS_NOT_THERE);
}

static void t_an_act_is_refused_by_whom_it_concerns(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    acts_ended ended;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(2, CALL_CALLER_PERSON, 14, "{\"act\":500}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_ACTS_ENDED);
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.act, 500);
    CHECK_EQ_U64(test, ended.reference, 77);
    CHECK_EQ_U64(test, ended.by_person, 2);
    CHECK_EQ_U64(test, ended.how, ACTS_REFUSED);
    CHECK_EQ_U64(test, ended.asking_part, ACTS_PART_MONEY);
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 14, "{\"act\":500}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.by_person, 1);
    CHECK_EQ_U64(test, call_refused(test, 5, 14, "{\"act\":500}"), ACCESS_NOT_THERE);
}

static void t_a_project_is_not_a_person(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    acts_ended ended;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(5, CALL_CALLER_PERSON, 14, "{\"act\":502}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.act, 502);
    CHECK_EQ_U64(test, ended.reference, 78);
    CHECK_EQ_U64(test, ended.asking_part, ACTS_PART_APPLICATION);
    CHECK_EQ_I64(test, access_ask_bench_call(2, CALL_CALLER_PERSON, 14, "{\"act\":502}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK_EQ_U64(test, call_refused(test, 70, 14, "{\"act\":502}"), ACCESS_NOT_THERE);
    CHECK_EQ_U64(test, call_refused(test, 3, 14, "{\"act\":502}"), ACCESS_NOT_THERE);
}

static void t_an_act_that_is_over_or_agreed_stays(ctest_t *test) {
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_U64(test, call_refused(test, 1, 14, "{\"act\":504}"), ACCESS_NOT_THERE);
    CHECK_EQ_U64(test, call_refused(test, 1, 14, "{\"act\":503}"), ACCESS_AGREED_ALREADY);
    CHECK_EQ_U64(test, call_refused(test, 1, 14, "{\"act\":999}"), ACCESS_NOT_THERE);
}

static void t_content_is_only_asked_for(ctest_t *test) {
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    looks_asked asked;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(2, CALL_CALLER_PERSON, 20,
                                             "{\"event\":7,\"system\":3,\"why\":\"complaint\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_LOOKS_ASKED);
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.tap, 0);
    CHECK_EQ_U64(test, asked.event, 7);
    CHECK_EQ_U64(test, asked.person, 2);
    CHECK_EQ_U64(test, asked.system, 3);
    CHECK_EQ_U64(test, asked.kind, 0);
    CHECK_EQ_U64(test, asked.why, LOOKS_COMPLAINT);
    CHECK_EQ_U64(test, asked.asker_class, LOOKS_ASKER_PERSON);
    CHECK_EQ_I64(test, access_ask_bench_call(2, CALL_CALLER_PERSON, 20,
                                             "{\"event\":7,\"system\":3,\"kind\":4096,\"why\":\"find\"}"), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.kind, 4096);
    CHECK_EQ_U64(test, asked.why, LOOKS_FIND);
}

CTEST_SUITE("access_ask_own",
            {"every_list_answers_with_a_list", t_every_list_answers_with_a_list},
            {"after_is_kept", t_after_is_kept},
            {"invite_gives_an_address_and_no_code", t_invite_gives_an_address_and_no_code},
            {"only_an_own_passkey_goes", t_only_an_own_passkey_goes},
            {"only_an_own_session_ends", t_only_an_own_session_ends},
            {"an_act_is_refused_by_whom_it_concerns", t_an_act_is_refused_by_whom_it_concerns},
            {"a_project_is_not_a_person", t_a_project_is_not_a_person},
            {"an_act_that_is_over_or_agreed_stays", t_an_act_that_is_over_or_agreed_stays},
            {"content_is_only_asked_for", t_content_is_only_asked_for})
