#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/looks/tests/looks_bench.h"

enum { ANNA = LOOKS_BENCH_ANNA, BEN = LOOKS_BENCH_BEN, WAITS = 3, FIELDS = 6 };

static looks_noted note_of(const looks_asked *asked) {
    looks_noted noted = {.answer = 0};
    if (looks_bench_answer(asked, looks_bench_t0) != 0u) (void)looks_bench_noted(0, &noted);
    return noted;
}

static void t_one_note_opens_once(ctest_t *test) {
    looks_asked asked = looks_bench_question(ANNA, 5);
    looks_wait waits[WAITS] = {{.waits = 0}};
    looks_noted noted;
    uint32_t place = 0;
    CHECK(test, looks_bench_open_with_people());
    noted = note_of(&asked);
    CHECK_EQ_U64(test, noted.answer, LOOKS_OPENED);
    CHECK(test, !looks_may_open(waits, WAITS, &noted, &place));
    CHECK_EQ_U64(test, place, WAITS);
    looks_begin(&waits[1], &asked);
    looks_begin(&waits[2], &asked);
    CHECK(test, looks_may_open(waits, WAITS, &noted, &place));
    CHECK_EQ_U64(test, place, 1);
    CHECK(test, waits[1].waits == 0u && waits[2].waits == 1u);
    CHECK(test, !looks_may_open(waits, 2, &noted, &place));
    CHECK_EQ_U64(test, place, 2);
}

static looks_noted with_another(const looks_noted *noted, uint32_t field) {
    looks_noted other = *noted;
    if (field == 0u) other.tap++;
    if (field == 1u) other.event++;
    if (field == 2u) other.system++;
    if (field == 3u) other.person++;
    if (field == 4u) other.kind++;
    if (field == 5u) other.why++;
    return other;
}

static void t_a_note_about_something_else_opens_nothing(ctest_t *test) {
    looks_asked asked = looks_bench_question(ANNA, 5);
    looks_wait wait;
    looks_noted noted;
    uint32_t place = 0;
    CHECK(test, looks_bench_open_with_people());
    noted = note_of(&asked);
    looks_begin(&wait, &asked);
    for (uint32_t field = 0; field < FIELDS; field++) {
        looks_noted other = with_another(&noted, field);
        CHECK(test, !looks_may_open(&wait, 1, &other, &place));
        CHECK_EQ_U64(test, place, 1);
    }
    CHECK(test, looks_may_open(&wait, 1, &noted, &place));
}

static void t_no_other_answer_opens_and_the_wait_is_over(ctest_t *test) {
    looks_asked asked = looks_bench_question(BEN, 5);
    looks_wait wait;
    looks_noted noted;
    uint32_t place = 0;
    CHECK(test, looks_bench_open_with_people());
    for (uint8_t class_of = LOOKS_ASKER_PERSON; class_of <= LOOKS_ASKER_MACHINE; class_of++) {
        asked.asker_class = class_of;
        looks_begin(&wait, &asked);
        noted = note_of(&asked);
        CHECK(test, noted.answer == LOOKS_REFUSED || noted.answer == LOOKS_SHAPE_ONLY);
        CHECK(test, !looks_may_open(&wait, 1, &noted, &place));
        CHECK(test, place == 0u && wait.waits == 0u);
    }
}

static void t_the_note_of_a_person_opens_nothing_for_the_agent(ctest_t *test) {
    looks_asked asked = looks_bench_question(ANNA, 5);
    looks_wait waits[2];
    looks_noted noted;
    uint32_t place = 0;
    CHECK(test, looks_bench_open_with_people());
    noted = note_of(&asked);
    looks_begin(&waits[1], &asked);
    asked.asker_class = LOOKS_ASKER_AGENT;
    looks_begin(&waits[0], &asked);
    CHECK(test, !looks_may_open(waits, 1, &noted, &place));
    CHECK(test, looks_may_open(waits, 2, &noted, &place));
    CHECK_EQ_U64(test, place, 1);
}

CTEST_SUITE("looks_wait", {"one_note_opens_once", t_one_note_opens_once},
            {"a_note_about_something_else_opens_nothing", t_a_note_about_something_else_opens_nothing},
            {"no_other_answer_opens_and_the_wait_is_over", t_no_other_answer_opens_and_the_wait_is_over},
            {"the_note_of_a_person_opens_nothing_for_the_agent", t_the_note_of_a_person_opens_nothing_for_the_agent})
