#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/publications/tests/publications_bench.h"

enum { NUMBER_BYTES = 32, NUMBER_STEPS = 6, NUMBER_ANSWER = 1, NUMBER_LOOK = 2, NUMBER_PERSON = 3 };

typedef struct number_step {
    const char *number;
    uint8_t revision;
    uint8_t is_change;
    uint8_t who;
    uint8_t is_typed;
    uint8_t post;
    uint8_t channel;
    uint8_t is_found;
    uint8_t reserved;
} number_step;

typedef struct number_end {
    channels_ended fact;
    char number[NUMBER_BYTES];
} number_end;

typedef struct number_story {
    number_step steps[NUMBER_STEPS];
} number_story;

static const number_story number_own[] = {
    {{{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live7", 2, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live7", 3, 1, NUMBER_LOOK, 0, 1, 1, 0, 0},
     {"live7", 4, 1, NUMBER_PERSON, 0, 1, 1, 0, 0}, {"live7", 5, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0}}},
    {{{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live4", 2, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live4", 3, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0}}},
    {{{"live4", 1, 0, NUMBER_PERSON, 1, 2, 1, 0, 0}, {"live4", 1, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live4", 2, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0}}},
};

static const number_story number_typed[] = {
    {{{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live4", 2, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}, {"live4", 3, 1, NUMBER_LOOK, 1, 1, 1, 0, 0},
     {"live4", 4, 1, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"place/live4", 5, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0},
     {"live6", 6, 1, NUMBER_ANSWER, 1, 1, 1, 1, 0}}},
    {{{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live9", 2, 1, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live9", 3, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0},
     {"live8", 4, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live9", 5, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}, {"live8", 6, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0}}},
    {{{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live4", 2, 0, NUMBER_LOOK, 1, 1, 1, 0, 0}, {"live4", 3, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}}},
    {{{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live7", 2, 0, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}}},
    {{{"live7", 1, 0, NUMBER_ANSWER, 0, 2, 1, 0, 0}, {"live7", 2, 1, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}}},
    {{{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 2, 0, 0}, {"live7", 2, 1, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}}},
    {{{"live7", 5, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live7", 3, 1, NUMBER_PERSON, 1, 1, 1, 0, 0}}},
};

static const number_story number_found[] = {
    {{{"live7", 1, 0, NUMBER_LOOK, 1, 1, 1, 1, 0}, {"live7", 2, 1, NUMBER_ANSWER, 1, 1, 1, 1, 0}, {"live7", 3, 1, NUMBER_LOOK, 1, 1, 1, 1, 0}}},
    {{{"live4", 1, 0, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live7", 2, 0, NUMBER_LOOK, 1, 1, 1, 1, 0}, {"place/live7", 3, 1, NUMBER_ANSWER, 1, 1, 1, 1, 0},
     {"live7", 4, 1, NUMBER_PERSON, 1, 1, 1, 0, 0}, {"live7", 5, 1, NUMBER_ANSWER, 1, 1, 1, 0, 0}}},
    {{{"live7", 1, 0, NUMBER_LOOK, 1, 1, 1, 1, 0}, {"live8", 2, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live8", 3, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0},
     {"live7", 4, 1, NUMBER_ANSWER, 1, 1, 1, 1, 0}}},
    {{{"live7", 1, 1, NUMBER_LOOK, 1, 1, 1, 1, 0}}},
    {{{"live7", 1, 0, NUMBER_ANSWER, 0, 1, 1, 0, 0}, {"live8", 2, 1, NUMBER_ANSWER, 1, 1, 1, 1, 0}, {"live7", 3, 1, NUMBER_ANSWER, 0, 1, 1, 0, 0}}},
};

static const publications_record *number_record(const number_step *step) {
    const editorial_pub_due due = bench_make_due(step->post, step->revision, step->channel, EDITORIAL_MODE_API);
    return publications_by_id(bench_book(), due.pub_id);
}

static bool number_ends(const number_step *step) {
    const size_t bytes = strlen(step->number);
    number_end end = {.fact = {.call = 7u, .operation = CHANNELS_OP_SEND, .attempt = 1u, .channel = step->channel, .result = CHANNELS_RESULT_LIVE}};
    if (step->who != NUMBER_ANSWER) return true;
    if (step->is_change != 0) end.fact.operation = CHANNELS_OP_EDIT;
    memcpy(end.fact.pub_id, number_record(step)->pub_id, sizeof end.fact.pub_id);
    memcpy(end.number, step->number, bytes);
    end.fact.remote_id_bytes = (uint16_t)bytes;
    return bench_fold_event(CHANNELS_ENDED, &end, (uint32_t)(sizeof end.fact + bytes));
}

static bool number_live(const number_step *step) {
    editorial_pub_live live = {.live_utc = 1797000500, .channel = step->channel, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 1u};
    if (step->who == NUMBER_PERSON) live.actor = EDITORIAL_PUB_ACTOR_PERSON;
    if (step->who == NUMBER_PERSON) live.confirmed = 0;
    live.remote_id_bytes = (uint16_t)strlen(step->number);
    memcpy(live.pub_id, number_record(step)->pub_id, sizeof live.pub_id);
    return bench_fold_live(&live, step->number, NULL);
}

static bool number_told(const number_step *step) {
    editorial_pub_due due = bench_make_due(step->post, step->revision, step->channel, EDITORIAL_MODE_API);
    const uint8_t state = step->who == NUMBER_ANSWER ? EDITORIAL_PUB_IN_FLIGHT_STATE : EDITORIAL_PUB_UNKNOWN_STATE;
    if (step->is_change != 0) due.due_utc = 0;
    return bench_seed_to_state(&due, state, 0u) && number_ends(step) && number_live(step);
}

static void number_story_holds(ctest_t *test, const number_story *story) {
    CHECK(test, bench_open());
    for (uint32_t index = 0; index < NUMBER_STEPS && story->steps[index].number != NULL; index++) {
        const number_step *step = &story->steps[index];
        CHECK(test, number_told(step));
        CHECK_EQ_U64(test, number_record(step)->is_number_typed, step->is_typed);
        CHECK_EQ_U64(test, number_record(step)->is_number_found, step->is_found);
        CHECK_EQ_U64(test, number_record(step)->state, EDITORIAL_PUB_LIVE_STATE);
    }
}

static void t_number_simple_got_stays_its_own(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof number_own / sizeof number_own[0]; index++) number_story_holds(test, &number_own[index]);
}

static void t_number_a_person_gave_stays_typed(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof number_typed / sizeof number_typed[0]; index++) number_story_holds(test, &number_typed[index]);
}

static void t_number_a_look_found_is_not_its_own(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof number_found / sizeof number_found[0]; index++) number_story_holds(test, &number_found[index]);
}

CTEST_SUITE("publications_number",
            {"simple_got_stays_its_own", t_number_simple_got_stays_its_own},
            {"a_person_gave_stays_typed", t_number_a_person_gave_stays_typed},
            {"a_look_found_is_not_its_own", t_number_a_look_found_is_not_its_own})
