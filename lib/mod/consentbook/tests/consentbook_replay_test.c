#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { FIRST = CONSENTBOOK_BENCH_FIRST_TEXT, SECOND = CONSENTBOOK_BENCH_SECOND_TEXT, STEPS = 7, NUMBERS = 3 };

typedef struct said {
    consentbook_person person;
    uint8_t sorts;
    uint8_t answer;
    uint8_t text;
    uint8_t result;
} said;

static const said story[STEPS] = {
    {{.number = 1, .person_class = CONSENTBOOK_STAFF}, CONSENTBOOK_USE_AND_TAPS, CONSENTBOOK_YES, FIRST, CONSENTBOOK_TAKEN},
    {{.number = 1, .person_class = CONSENTBOOK_GUEST}, CONSENTBOOK_USE, CONSENTBOOK_NO, FIRST, CONSENTBOOK_TAKEN},
    {{.number = 2, .person_class = CONSENTBOOK_GUEST}, CONSENTBOOK_TAPS, CONSENTBOOK_YES, FIRST, CONSENTBOOK_TAKEN},
    {{.number = 2, .person_class = CONSENTBOOK_GUEST}, CONSENTBOOK_USE, CONSENTBOOK_YES, SECOND, CONSENTBOOK_TEXT_NOT_IN_FORCE},
    {{.number = 0, .person_class = CONSENTBOOK_GUEST}, CONSENTBOOK_USE, CONSENTBOOK_NO, FIRST, CONSENTBOOK_UNKNOWN_PERSON},
    {{.number = 1, .person_class = CONSENTBOOK_STAFF}, CONSENTBOOK_TAPS, CONSENTBOOK_NO, SECOND, CONSENTBOOK_TAKEN},
    {{.number = 3, .person_class = CONSENTBOOK_STAFF}, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST, CONSENTBOOK_TAKEN},
};
static consentbook_book before;

static void one_step(ctest_t *test, const said *step) {
    CHECK_EQ_U64(test, consentbook_bench_say(&step->person, step->sorts, step->answer, step->text), step->result);
}

static void expect_words(ctest_t *test, const uint8_t *use, const uint8_t *taps) {
    static const consentbook_person people[NUMBERS] = {{.number = 1, .person_class = CONSENTBOOK_STAFF},
                                                       {.number = 1, .person_class = CONSENTBOOK_GUEST},
                                                       {.number = 2, .person_class = CONSENTBOOK_GUEST}};
    for (uint32_t index = 0; index < NUMBERS; index++) {
        CHECK_EQ_U64(test, consentbook_bench_word(&people[index], CONSENTBOOK_USE), use[index]);
        CHECK_EQ_U64(test, consentbook_bench_word(&people[index], CONSENTBOOK_TAPS), taps[index]);
    }
}

static void t_the_answer_is_there_after_a_restart(ctest_t *test) {
    static const uint8_t use[NUMBERS] = {CONSENTBOOK_ON, CONSENTBOOK_OFF, CONSENTBOOK_ASK};
    static const uint8_t taps[NUMBERS] = {CONSENTBOOK_OFF, CONSENTBOOK_ASK, CONSENTBOOK_ON};
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    for (uint32_t index = 0; index < STEPS; index++) {
        one_step(test, &story[index]);
        before = *consentbook_bench_book();
        CHECK(test, consentbook_bench_restart(&settings));
        CHECK_EQ_I64(test, memcmp(&before, consentbook_bench_book(), sizeof before), 0);
    }
    expect_words(test, use, taps);
}

static void t_a_replay_gives_the_same_book_with_other_settings(ctest_t *test) {
    static const consentbook_settings others[] = {
        {.persons_most = 1},
        {.persons_most = UINT32_MAX, .text = {1}, .staff = {.word = CONSENTBOOK_ON}, .guest = {.word = CONSENTBOOK_ON}},
    };
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    for (uint32_t index = 0; index < STEPS; index++) one_step(test, &story[index]);
    before = *consentbook_bench_book();
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, consentbook_bench_restart(&others[index]));
        CHECK_EQ_U64(test, consentbook_bench_book()->count, 4);
        CHECK_EQ_I64(test, memcmp(before.entries, consentbook_bench_book()->entries, sizeof before.entries), 0);
        CHECK_EQ_I64(test, memcmp(before.refused, consentbook_bench_book()->refused, sizeof before.refused), 0);
        CHECK_EQ_I64(test, memcmp(&before.index, &consentbook_bench_book()->index, sizeof before.index), 0);
    }
}

CTEST_SUITE("consentbook_replay",
            {"the_answer_is_there_after_a_restart", t_the_answer_is_there_after_a_restart},
            {"a_replay_gives_the_same_book_with_other_settings", t_a_replay_gives_the_same_book_with_other_settings})
