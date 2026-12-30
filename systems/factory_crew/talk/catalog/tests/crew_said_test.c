#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/talk/catalog/crew_said.h"
#include "systems/factory_crew/talk/catalog/tests/crew_talk_kit.h"

enum { TRIED_MOST = 6 };

static bool taken(const crew_talk_said *said) {
    unsigned char payload[sizeof *said + 1];
    memcpy(payload, said, sizeof *said);
    payload[sizeof *said] = 'x';
    return crew_talk_verdict(&crew_talk_said_entry, payload, sizeof payload) == EVCAT_VALID && crew_talk_said_holds(said);
}

static crew_talk_said whole_question(void) {
    return (crew_talk_said){.from_run = 9, .until_us = 1, .text_bytes = 1, .kind = CREW_TALK_QUESTION, .choices = 2,
                            .default_choice = 1, .can_undo = CREW_TALK_UNDO_NO};
}

static void t_a_question_carries_its_default(ctest_t *test) {
    crew_talk_said said = whole_question();
    for (uint8_t choices = 0; choices <= TRIED_MOST; choices++) {
        for (uint8_t place = 0; place <= TRIED_MOST; place++) {
            said.choices = choices;
            said.default_choice = place;
            bool whole = choices >= 2 && choices <= 4 && place >= 1 && place <= choices;
            CHECK_EQ_I64(test, taken(&said), whole);
        }
    }
}

static void t_a_fifth_choice_is_refused_without_the_catalog(ctest_t *test) {
    crew_talk_said said = whole_question();
    said.choices = CREW_TALK_CHOICES_MOST;
    said.default_choice = CREW_TALK_CHOICES_MOST;
    CHECK(test, crew_talk_said_holds(&said));
    said.choices = 5;
    said.default_choice = 5;
    CHECK(test, !crew_talk_said_holds(&said));
}

static void t_a_question_has_an_end_and_says_whether_it_can_be_undone(ctest_t *test) {
    crew_talk_said said = whole_question();
    CHECK(test, taken(&said));
    said.can_undo = CREW_TALK_UNDO_YES;
    CHECK(test, taken(&said));
    said.can_undo = CREW_TALK_UNDO_NOT_ASKED;
    CHECK(test, !taken(&said));
    said = whole_question();
    said.until_us = 0;
    CHECK(test, !taken(&said));
}

static void expect_asks_nothing(ctest_t *test, const crew_talk_said *plain) {
    CHECK(test, taken(plain));
    crew_talk_said said = *plain;
    said.choices = 2;
    CHECK(test, !taken(&said));
    said = *plain;
    said.default_choice = 1;
    CHECK(test, !taken(&said));
    said = *plain;
    said.until_us = 1;
    CHECK(test, !taken(&said));
    said = *plain;
    said.can_undo = CREW_TALK_UNDO_YES;
    CHECK(test, !taken(&said));
}

static void t_only_a_question_has_choices(ctest_t *test) {
    static const uint8_t kinds[] = {CREW_TALK_INTERFACE, CREW_TALK_FINDING, CREW_TALK_ANSWER, CREW_TALK_HANDOVER};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        const crew_talk_said plain = {.from_run = 9, .about = 4, .text_bytes = 1, .kind = kinds[index]};
        expect_asks_nothing(test, &plain);
    }
}

static void t_an_answer_names_its_question(ctest_t *test) {
    crew_talk_said said = {.from_run = 9, .about = 4, .text_bytes = 1, .kind = CREW_TALK_ANSWER};
    CHECK(test, taken(&said));
    said.about = 0;
    CHECK(test, !taken(&said));
    said.kind = CREW_TALK_FINDING;
    CHECK(test, taken(&said));
}

CTEST_SUITE("crew_said",
            {"a_question_carries_its_default", t_a_question_carries_its_default},
            {"a_fifth_choice_is_refused_without_the_catalog", t_a_fifth_choice_is_refused_without_the_catalog},
            {"a_question_has_an_end_and_says_whether_it_can_be_undone", t_a_question_has_an_end_and_says_whether_it_can_be_undone},
            {"only_a_question_has_choices", t_only_a_question_has_choices},
            {"an_answer_names_its_question", t_an_answer_names_its_question})
