#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

enum { ANSWERED_NUMBER = 5, ANSWERED_DUE = 1797000100 };

typedef struct answered_end {
    channels_ended fact;
    char number[ANSWERED_NUMBER];
} answered_end;

typedef struct answered_row {
    int64_t due_utc;
    uint16_t operation;
    uint8_t state;
    uint8_t result;
    uint8_t is_answered;
} answered_row;

static const answered_row answered_rows[] = {
    {ANSWERED_DUE, CHANNELS_OP_SEND, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_LIVE, 1u},
    {ANSWERED_DUE, CHANNELS_OP_CHECK, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_LIVE, 0u},
    {ANSWERED_DUE, CHANNELS_OP_CHECK, EDITORIAL_PUB_UNKNOWN_STATE, CHANNELS_RESULT_LIVE, 0u},
    {ANSWERED_DUE, CHANNELS_OP_SEND, EDITORIAL_PUB_UNKNOWN_STATE, CHANNELS_RESULT_LIVE, 0u},
    {ANSWERED_DUE, CHANNELS_OP_PUBLISH_STEP, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_LIVE, 1u},
    {ANSWERED_DUE, CHANNELS_OP_EDIT, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_LIVE, 0u},
    {0, CHANNELS_OP_SEND, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_LIVE, 0u},
    {ANSWERED_DUE, CHANNELS_OP_SEND, EDITORIAL_PUB_IN_FLIGHT_STATE, CHANNELS_RESULT_UNKNOWN, 0u},
};

static const publications_record *answered_record(void) {
    return publications_at(bench_book(), 0u);
}

static bool answered_open(const answered_row *row) {
    editorial_pub_due due = bench_make_due(1u, 1u, 1u, EDITORIAL_MODE_API);
    due.due_utc = row->due_utc;
    return bench_open() && bench_seed_to_state(&due, row->state, 0u);
}

static bool answered_ends(const answered_row *row, const char *number) {
    answered_end end = {.fact = {.call = 7u, .operation = row->operation, .attempt = 1u, .channel = 1u, .result = row->result}};
    const uint32_t bytes = number == NULL ? 0u : ANSWERED_NUMBER;
    memcpy(end.fact.pub_id, answered_record()->pub_id, sizeof end.fact.pub_id);
    end.fact.remote_id_bytes = (uint16_t)bytes;
    if (number != NULL) memcpy(end.number, number, ANSWERED_NUMBER);
    return bench_fold_event(CHANNELS_ENDED, &end, (uint32_t)sizeof end.fact + bytes);
}

static bool answered_live(uint8_t actor, const char *number) {
    editorial_pub_live live = {.live_utc = ANSWERED_DUE, .remote_id_bytes = ANSWERED_NUMBER, .channel = 1u, .actor = actor,
                               .confirmed = actor == EDITORIAL_PUB_ACTOR_SYSTEM ? 1u : 0u};
    memcpy(live.pub_id, answered_record()->pub_id, sizeof live.pub_id);
    return bench_fold_live(&live, number, NULL);
}

static void t_answered_only_by_the_answer_to_a_send(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof answered_rows / sizeof answered_rows[0]; index++) {
        const answered_row *row = &answered_rows[index];
        CHECK(test, answered_open(row) && answered_ends(row, row->result == CHANNELS_RESULT_LIVE ? "live1" : NULL));
        CHECK_EQ_U64(test, answered_record()->is_number_answered, row->is_answered);
        CHECK(test, row->is_answered == 0 || answered_live(EDITORIAL_PUB_ACTOR_SYSTEM, "live1"));
        CHECK_EQ_U64(test, answered_record()->is_number_answered, row->is_answered);
    }
}

static void t_answered_without_a_number_is_no_answer(ctest_t *test) {
    CHECK(test, answered_open(&answered_rows[0]) && answered_ends(&answered_rows[0], NULL));
    CHECK_EQ_U64(test, answered_record()->is_number_answered, 0u);
}

static void t_answered_never_by_a_look_or_a_person(ctest_t *test) {
    static const uint8_t actors[] = {EDITORIAL_PUB_ACTOR_SYSTEM, EDITORIAL_PUB_ACTOR_PERSON};
    for (uint32_t index = 0; index < 2u; index++) {
        CHECK(test, answered_open(&answered_rows[2]) && answered_live(actors[index], "live1"));
        CHECK_EQ_U64(test, answered_record()->is_number_answered, 0u);
        CHECK_EQ_U64(test, answered_record()->is_number_typed, 1u);
        CHECK_EQ_U64(test, answered_record()->is_number_found, 1u - index);
    }
}

static void t_answered_ends_when_a_person_types_another_number(ctest_t *test) {
    CHECK(test, answered_open(&answered_rows[0]) && answered_ends(&answered_rows[0], "live1"));
    CHECK(test, answered_live(EDITORIAL_PUB_ACTOR_SYSTEM, "live1") && answered_live(EDITORIAL_PUB_ACTOR_PERSON, "live1"));
    CHECK_EQ_U64(test, answered_record()->is_number_answered, 1u);
    CHECK(test, answered_live(EDITORIAL_PUB_ACTOR_PERSON, "live2"));
    CHECK_EQ_U64(test, answered_record()->is_number_answered, 0u);
    CHECK_EQ_U64(test, answered_record()->is_number_typed, 1u);
}

CTEST_SUITE("publications_answered",
            {"only_by_the_answer_to_a_send", t_answered_only_by_the_answer_to_a_send},
            {"without_a_number_is_no_answer", t_answered_without_a_number_is_no_answer},
            {"never_by_a_look_or_a_person", t_answered_never_by_a_look_or_a_person},
            {"ends_when_a_person_types_another_number", t_answered_ends_when_a_person_types_another_number})
