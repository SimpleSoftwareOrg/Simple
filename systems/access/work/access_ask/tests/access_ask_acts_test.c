#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static const uint8_t team_5_90_digest[32] = {
    0x06, 0xa4, 0x12, 0x55, 0xee, 0x59, 0x21, 0xd8, 0x37, 0x72, 0xe8, 0xb6, 0x14, 0x73, 0xe9, 0x15,
    0x8b, 0xf3, 0x57, 0x95, 0x68, 0x75, 0x60, 0xfa, 0x01, 0xa8, 0xe0, 0x8e, 0x82, 0x81, 0x72, 0x08,
};

static const char *const good_args[ACCESS_TOOL_COUNT] = {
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

static void fill_waiting_n(uint32_t count) {
    access_ask_world *world = access_ask_bench_world();
    int64_t until = ACCESS_ASK_BENCH_T0 + ACCESS_ASK_BENCH_DAY;
    memset(&world->waiting, 0, sizeof world->waiting);
    world->waiting.count = count;
    for (uint32_t index = 0; index < count; index++) {
        world->waiting.rows[index] = (acts_open){
            .act = 801u + index,
            .until_us = until,
            .reference = 801u + index,
            .asker = 1,
            .kind = ACTS_MONEY_LIMIT,
            .asker_class = ACTS_ASKER_PERSON,
            .asking_part = ACTS_PART_MONEY,
        };
    }
}

static void check_wait(ctest_t *test, uint16_t tool, const char *json) {
    access_answered answer;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK_EQ_U64(test, answer.refusal, ACCESS_NOT_REFUSED);
}

static void check_refused_full(ctest_t *test, uint16_t tool, const char *json, uint8_t refusal) {
    access_answered answer;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
    CHECK_EQ_U64(test, answer.refusal, refusal);
}

static void t_the_same_question_is_open_already_owner(ctest_t *test) {
    access_ask_world *world = access_ask_bench_world();
    acts_open row = {.act = 600, .until_us = ACCESS_ASK_BENCH_T0 + ACCESS_ASK_BENCH_DAY, .reference = 4711,
                     .kind = ACTS_NEW_OWNER, .asking_part = ACTS_PART_PEOPLE};
    access_answered answer;
    memset(row.subject_digest, 3, ACTS_DIGEST_BYTES);
    CHECK(test, access_ask_bench_open());
    world->waiting.rows[world->waiting.count++] = row;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 6, "{\"person\":3}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_OPEN_ALREADY);
    CHECK_EQ_U64(test, answer.number, 600);
    world->waiting.rows[world->waiting.count - 1].until_us = ACCESS_ASK_BENCH_T0;
    check_wait(test, 6, "{\"person\":3}");
    world->waiting.rows[world->waiting.count - 1].until_us = ACCESS_ASK_BENCH_T0 + ACCESS_ASK_BENCH_DAY;
    world->waiting.rows[world->waiting.count - 1].person = 1;
    check_wait(test, 6, "{\"person\":3}");
    world->waiting.rows[world->waiting.count - 1].person = 0;
    world->waiting.rows[world->waiting.count - 1].kind = ACTS_INTO_TEAM;
    check_wait(test, 6, "{\"person\":3}");
}

static void t_the_same_question_is_open_already_team(ctest_t *test) {
    access_ask_world *world = access_ask_bench_world();
    acts_open row = {.act = 700, .until_us = ACCESS_ASK_BENCH_T0 + ACCESS_ASK_BENCH_DAY,
                     .reference = UINT64_C(386547056645), .kind = ACTS_INTO_TEAM, .asking_part = ACTS_PART_PEOPLE};
    access_answered answer;
    memcpy(row.subject_digest, team_5_90_digest, ACTS_DIGEST_BYTES);
    CHECK(test, access_ask_bench_open());
    world->waiting.rows[world->waiting.count++] = row;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 7, "{\"person\":5,\"project\":90}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_OPEN_ALREADY);
    CHECK_EQ_U64(test, answer.number, 700);
    world->waiting.rows[world->waiting.count - 1].person = 1;
    CHECK(test, access_ask_bench_sync());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 7, "{\"person\":5,\"project\":90}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
    CHECK_EQ_U64(test, answer.refusal, ACCESS_AGREED_ALREADY);
    world->waiting.rows[world->waiting.count - 1].until_us = ACCESS_ASK_BENCH_T0;
    check_wait(test, 7, "{\"person\":5,\"project\":90}");
}

static void t_the_seventeenth_question_is_refused(ctest_t *test) {
    access_answered answer;
    CHECK(test, access_ask_bench_open());
    fill_waiting_n(16);
    check_refused_full(test, 6, "{\"person\":3}", ACCESS_TOO_MANY);
    check_refused_full(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1abc\"}", ACCESS_TOO_MANY);
    check_refused_full(test, 19, "{\"opener\":2,\"public_part\":\"age1pq1abc\"}", ACCESS_TOO_MANY);
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_READER, 17,
                                             "{\"machine\":15,\"public_part\":\"age1pq1abc\"}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    fill_waiting_n(15);
    check_wait(test, 6, "{\"person\":3}");
    check_wait(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1abc\"}");
    check_wait(test, 19, "{\"opener\":2,\"public_part\":\"age1pq1abc\"}");
}

static void t_without_a_time_nothing_is_asked(ctest_t *test) {
    static const uint16_t tools[] = {6, 17, 19};
    access_answered answer;
    for (uint32_t index = 0; index < 3u; index++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call_at(1, tools[index], good_args[tools[index]], INT64_MIN), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
        CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
        CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
        CHECK_EQ_U64(test, answer.refusal, ACCESS_NO_TIME);
    }
}

static void t_no_tool_can_agree(ctest_t *test) {
    const ev_handler *handler = &access_ask_module.handlers[0];
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < handler->emit_count; index++) {
        CHECK(test, handler->emits[index].kind != ACCESS_KIND_ACTS_AGREED);
        CHECK(test, handler->emits[index].kind != ACCESS_KIND_ACTS_ACCEPTED);
    }
    for (uint16_t tool = 0; tool < ACCESS_TOOL_COUNT; tool++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, good_args[tool]), EVTEST_OK);
        for (uint32_t out = 0; out < evtest_output_count(access_ask_bench_get()); out++) {
            CHECK(test, access_ask_bench_output_at(out, &head, &payload));
            CHECK(test, head.kind != ACCESS_KIND_ACTS_AGREED);
            CHECK(test, head.kind != ACCESS_KIND_ACTS_ACCEPTED);
        }
    }
}

static void record_asked_output(const ev_head *head, const unsigned char *payload,
                                bool seen_acts[13], bool seen_openers[3]) {
    if (head->kind == ACCESS_KIND_ACTS_ASKED) {
        acts_asked asked;
        memcpy(&asked, payload, sizeof asked);
        if (asked.kind < 13u) seen_acts[asked.kind] = true;
    } else if (head->kind == ACCESS_KIND_KEYRING_OPENER_ASKED) {
        keyring_opener_asked asked;
        memcpy(&asked, payload, sizeof asked);
        if (asked.kind < 3u) seen_openers[asked.kind] = true;
    }
}

static void t_every_kind_of_act_of_this_system_has_an_action_that_asks_for_it(ctest_t *test) {
    bool seen_acts[13] = {0};
    bool seen_openers[3] = {0};
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint16_t tool = 0; tool < ACCESS_TOOL_COUNT; tool++) {
        CHECK(test, access_ask_bench_open());
        CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, good_args[tool]), EVTEST_OK);
        for (uint32_t out = 0; out < evtest_output_count(access_ask_bench_get()); out++) {
            CHECK(test, access_ask_bench_output_at(out, &head, &payload));
            record_asked_output(&head, payload, seen_acts, seen_openers);
        }
    }
    CHECK(test, seen_acts[ACTS_MACHINE_OUT]);
    CHECK(test, seen_acts[ACTS_NEW_OWNER]);
    CHECK(test, seen_acts[ACTS_INTO_TEAM]);
    CHECK(test, seen_openers[KEYRING_MACHINE]);
    CHECK(test, seen_openers[KEYRING_PAPER]);
}

CTEST_SUITE("access_ask_acts",
            {"the_same_question_is_open_already_owner", t_the_same_question_is_open_already_owner},
            {"the_same_question_is_open_already_team", t_the_same_question_is_open_already_team},
            {"the_seventeenth_question_is_refused", t_the_seventeenth_question_is_refused},
            {"without_a_time_nothing_is_asked", t_without_a_time_nothing_is_asked},
            {"no_tool_can_agree", t_no_tool_can_agree},
            {"every_kind_of_act_of_this_system_has_an_action_that_asks_for_it",
             t_every_kind_of_act_of_this_system_has_an_action_that_asks_for_it})
