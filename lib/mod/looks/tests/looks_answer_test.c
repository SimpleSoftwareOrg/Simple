#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/looks/tests/looks_bench.h"

enum { ANNA = LOOKS_BENCH_ANNA, BEN = LOOKS_BENCH_BEN, NOBODY = LOOKS_BENCH_NOBODY };

static void t_the_note_repeats_the_question_and_has_its_number(ctest_t *test) {
    looks_asked asked = {.tap = UINT64_MAX, .event = INT64_MAX, .person = ANNA, .system = EV_MAX_SYSTEMS, .kind = LOOKS_KIND_MOST,
                         .why = LOOKS_CHECK, .asker_class = LOOKS_ASKER_PERSON};
    looks_noted wanted = {.tap = UINT64_MAX, .event = INT64_MAX, .person = ANNA, .system = EV_MAX_SYSTEMS, .kind = LOOKS_KIND_MOST,
                          .why = LOOKS_CHECK, .answer = LOOKS_OPENED};
    looks_noted noted;
    CHECK(test, looks_bench_open_with_people());
    wanted.asked = evtest_next_seq(&looks_bench_kit()->bench);
    CHECK_EQ_U64(test, looks_bench_answer(&asked, looks_bench_t0), LOOKS_OPENED);
    CHECK(test, looks_bench_noted(0, &noted) && memcmp(&noted, &wanted, sizeof noted) == 0);
    CHECK(test, evtest_outputs_caused_by(&looks_bench_kit()->bench, wanted.asked, looks_bench_t0));
}

static void t_an_agent_gets_the_shape_only(ctest_t *test) {
    static const uint32_t behind[] = {0, ANNA, BEN, NOBODY};
    CHECK(test, looks_bench_open_with_people());
    for (uint32_t index = 0; index < sizeof behind / sizeof behind[0]; index++) {
        looks_asked asked = looks_bench_question(behind[index], 5);
        asked.asker_class = LOOKS_ASKER_AGENT;
        CHECK_EQ_U64(test, looks_bench_answer(&asked, looks_bench_t0), LOOKS_SHAPE_ONLY);
        CHECK_EQ_U64(test, looks_bench_opened(behind[index]), 0);
    }
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, LOOKS_DAY_MOST, looks_bench_t0), LOOKS_DAY_MOST);
}

static void t_a_machine_gets_nothing_whoever_stands_behind_it(ctest_t *test) {
    looks_asked asked = looks_bench_question(ANNA, 5);
    asked.asker_class = LOOKS_ASKER_MACHINE;
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_answer(&asked, looks_bench_t0), LOOKS_REFUSED);
    asked.person = 0;
    CHECK_EQ_U64(test, looks_bench_answer(&asked, looks_bench_t0), LOOKS_REFUSED);
}

static void t_only_an_owner_opens(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 1);
    CHECK_EQ_U64(test, looks_bench_open_many(BEN, 1, looks_bench_t0), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(NOBODY, 1, looks_bench_t0), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(0, 1, looks_bench_t0), 0);
    CHECK(test, looks_bench_remove(ANNA));
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, looks_bench_t0), 0);
}

static void t_each_reason_opens_and_each_question_gets_a_note(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    for (uint8_t why = LOOKS_FIND; why <= LOOKS_CHECK; why++) {
        looks_asked asked = looks_bench_question(ANNA, 5);
        asked.why = why;
        CHECK_EQ_U64(test, looks_bench_answer(&asked, looks_bench_t0), LOOKS_OPENED);
        CHECK_EQ_U64(test, looks_bench_opened(ANNA), why);
    }
}

static void t_without_a_time_nothing_opens(ctest_t *test) {
    CHECK(test, looks_bench_open_with_people());
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, INT64_MIN), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, -1), 0);
    CHECK_EQ_U64(test, looks_bench_open_many(ANNA, 1, 0), 1);
}

CTEST_SUITE("looks_answer",
            {"the_note_repeats_the_question_and_has_its_number", t_the_note_repeats_the_question_and_has_its_number},
            {"an_agent_gets_the_shape_only", t_an_agent_gets_the_shape_only},
            {"a_machine_gets_nothing_whoever_stands_behind_it", t_a_machine_gets_nothing_whoever_stands_behind_it},
            {"only_an_owner_opens", t_only_an_owner_opens},
            {"each_reason_opens_and_each_question_gets_a_note", t_each_reason_opens_and_each_question_gets_a_note},
            {"without_a_time_nothing_opens", t_without_a_time_nothing_opens})
