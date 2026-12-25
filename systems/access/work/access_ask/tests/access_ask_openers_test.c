#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static const uint8_t opener_4_gone_digest[32] = {
    0x30, 0xf9, 0xc6, 0x19, 0x71, 0x2e, 0x59, 0xc1, 0x95, 0x67, 0x83, 0x80, 0x15, 0x6a, 0x03, 0x92,
    0x9c, 0xba, 0x26, 0x01, 0x3e, 0xf0, 0xa8, 0x02, 0x79, 0xf7, 0xa7, 0xd0, 0x06, 0xb6, 0x3d, 0xa2,
};

static const uint8_t opener_4_stolen_digest[32] = {
    0xa1, 0xa0, 0x68, 0x2f, 0x25, 0xe9, 0x33, 0x88, 0xfb, 0x4f, 0x4a, 0x6f, 0x51, 0x7b, 0x83, 0xb1,
    0xd1, 0xd8, 0x41, 0x48, 0x98, 0x53, 0x27, 0x2e, 0x60, 0xd1, 0x96, 0x40, 0x38, 0xf1, 0xce, 0x7f,
};

static void check_refused(ctest_t *test, uint16_t tool, const char *json, uint8_t expected) {
    access_answered answer;
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, tool, json), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 1);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_REFUSED);
    CHECK_EQ_U64(test, answer.refusal, expected);
}

static void t_a_machine_is_asked_for(ctest_t *test) {
    const char *tail = "age1pq1abcmachine 15";
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    keyring_opener_asked asked;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 17,
                                             "{\"machine\":15,\"public_part\":\"age1pq1abc\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_KEYRING_OPENER_ASKED);
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.person, 1);
    CHECK_EQ_U64(test, asked.machine, 15);
    CHECK_EQ_U64(test, asked.replaces, 0);
    CHECK_EQ_U64(test, asked.public_bytes, 10);
    CHECK_EQ_U64(test, asked.name_bytes, 10);
    CHECK_EQ_U64(test, asked.kind, KEYRING_MACHINE);
    CHECK_EQ_U64(test, asked.asker_class, KEYRING_ASKER_PERSON);
    CHECK_EQ_U64(test, asked.name_held, KEYRING_PLAIN);
    CHECK_EQ_U64(test, asked.seal_version, 0);
    CHECK_EQ_U64(test, asked.seal_key, 0);
    CHECK(test, memcmp(payload + sizeof asked, tail, strlen(tail)) == 0);
}

static void t_a_machine_that_is_in_is_not_asked_again(ctest_t *test) {
    access_ask_world *world = access_ask_bench_world();
    access_answered answer;
    CHECK(test, access_ask_bench_open());
    check_refused(test, 17, "{\"machine\":12,\"public_part\":\"age1pq1abc\"}", ACCESS_MACHINE_ALREADY);
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 17,
                                             "{\"machine\":0,\"public_part\":\"age1pq1abc\"}"), EVTEST_OK);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    world->openers.count = KEYRING_OPENERS_MOST;
    CHECK(test, access_ask_bench_sync());
    check_refused(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1abc\"}", ACCESS_OPENERS_FULL);
    world->openers.count = 3;
    world->asked.count = KEYRING_WAITING_MOST;
    CHECK(test, access_ask_bench_sync());
    check_refused(test, 17, "{\"machine\":15,\"public_part\":\"age1pq1abc\"}", ACCESS_TOO_MANY);
}

static void check_taken_out(ctest_t *test, const char *json, const uint8_t digest[32], const char *text) {
    uint64_t next_seq = evtest_next_seq(access_ask_bench_get());
    ev_head head;
    const unsigned char *payload = NULL;
    acts_asked asked;
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 18, json), EVTEST_OK);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_ACTS_ASKED);
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.kind, ACTS_MACHINE_OUT);
    CHECK_EQ_U64(test, asked.asking_part, ACTS_PART_KEYS);
    CHECK_EQ_U64(test, asked.reference, next_seq);
    CHECK_EQ_U64(test, asked.asker, 1);
    CHECK_EQ_U64(test, asked.whose, 0);
    CHECK(test, memcmp(asked.subject_digest, digest, 32) == 0);
    CHECK_EQ_U64(test, asked.text_bytes, strlen(text));
    CHECK(test, memcmp(payload + sizeof asked, text, strlen(text)) == 0);
}

static void t_taking_out_names_this_opener(ctest_t *test) {
    const char *gone_text = "Opener 4, machine 14, is taken out because it is gone. "
                            "Every key it could open must be replaced at its source.";
    const char *stolen_text = "Opener 4, machine 14, is taken out because it was stolen. "
                              "Every key it could open must be replaced at its source.";
    uint64_t first_seq = 0;
    CHECK(test, access_ask_bench_open());
    first_seq = evtest_next_seq(access_ask_bench_get());
    check_taken_out(test, "{\"opener\":4,\"why\":\"gone\"}", opener_4_gone_digest, gone_text);
    CHECK(test, evtest_next_seq(access_ask_bench_get()) != first_seq);
    check_taken_out(test, "{\"opener\":4,\"why\":\"stolen\"}", opener_4_stolen_digest, stolen_text);
    check_refused(test, 18, "{\"opener\":2,\"why\":\"gone\"}", ACCESS_PAPER_STAYS);
    check_refused(test, 18, "{\"opener\":9,\"why\":\"gone\"}", ACCESS_NOT_THERE);
}

static void t_the_paper_is_replaced(ctest_t *test) {
    const char *tail = "age1pq1abcpaper";
    access_ask_world *world = access_ask_bench_world();
    access_answered answer;
    ev_head head;
    const unsigned char *payload = NULL;
    keyring_opener_asked asked;
    CHECK(test, access_ask_bench_open());
    CHECK_EQ_I64(test, access_ask_bench_call(1, CALL_CALLER_PERSON, 19,
                                             "{\"opener\":2,\"public_part\":\"age1pq1abc\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(access_ask_bench_get()), 2);
    CHECK(test, access_ask_bench_answer_at(0, &answer, NULL));
    CHECK_EQ_U64(test, answer.outcome, ACCESS_WAITS);
    CHECK(test, access_ask_bench_output_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, ACCESS_KIND_KEYRING_OPENER_ASKED);
    memcpy(&asked, payload, sizeof asked);
    CHECK_EQ_U64(test, asked.kind, KEYRING_PAPER);
    CHECK_EQ_U64(test, asked.machine, 0);
    CHECK_EQ_U64(test, asked.replaces, 2);
    CHECK_EQ_U64(test, asked.public_bytes, 10);
    CHECK_EQ_U64(test, asked.name_bytes, 5);
    CHECK(test, memcmp(payload + sizeof asked, tail, strlen(tail)) == 0);
    check_refused(test, 19, "{\"opener\":1,\"public_part\":\"age1pq1abc\"}", ACCESS_NOT_PAPER);
    world->asked.count = KEYRING_WAITING_MOST;
    CHECK(test, access_ask_bench_sync());
    check_refused(test, 19, "{\"opener\":2,\"public_part\":\"age1pq1abc\"}", ACCESS_TOO_MANY);
}

CTEST_SUITE("access_ask_openers",
            {"a_machine_is_asked_for", t_a_machine_is_asked_for},
            {"a_machine_that_is_in_is_not_asked_again", t_a_machine_that_is_in_is_not_asked_again},
            {"taking_out_names_this_opener", t_taking_out_names_this_opener},
            {"the_paper_is_replaced", t_the_paper_is_replaced})
