#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { WORDS = 3, ANSWERS = 3, FIRST = CONSENTBOOK_BENCH_FIRST_TEXT };

static const uint8_t table[WORDS][ANSWERS] = {{0, 0, 0}, {1, 2, 0}, {2, 2, 0}};
static const uint8_t sorts[] = {CONSENTBOOK_USE, CONSENTBOOK_TAPS};

static const consentbook_person *person_of(uint32_t index) {
    return index == 0 ? &consentbook_bench_waiter : &consentbook_bench_visitor;
}

static void expect_row(ctest_t *test, const consentbook_person *person, uint8_t answer, uint8_t sort) {
    const uint8_t other = sort == CONSENTBOOK_USE ? CONSENTBOOK_TAPS : CONSENTBOOK_USE;
    const consentbook_settings asking = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&asking));
    if (answer != 0) CHECK_EQ_U64(test, consentbook_bench_say(person, sort, answer, FIRST), CONSENTBOOK_TAKEN);
    for (uint8_t word = 0; word < WORDS; word++) {
        const consentbook_settings settings = consentbook_bench_settings(word, FIRST);
        CHECK(test, consentbook_bench_restart(&settings));
        CHECK_EQ_U64(test, consentbook_bench_word(person, sort), table[word][answer]);
        CHECK_EQ_U64(test, consentbook_bench_word(person, other), table[word][0]);
    }
}

static void t_the_word_follows_the_table(ctest_t *test) {
    for (uint32_t person = 0; person < 2; person++) {
        for (uint32_t sort = 0; sort < 2; sort++) {
            for (uint8_t answer = 0; answer < ANSWERS; answer++) expect_row(test, person_of(person), answer, sorts[sort]);
        }
    }
}

static void t_r23_a_no_counts_at_once(ctest_t *test) {
    for (uint8_t word = CONSENTBOOK_ASK; word <= CONSENTBOOK_ON; word++) {
        const consentbook_settings settings = consentbook_bench_settings(word, FIRST);
        CHECK(test, consentbook_bench_open(&settings));
        for (uint32_t index = 0; index < 2; index++) {
            const consentbook_person *person = person_of(index);
            CHECK_EQ_U64(test, consentbook_bench_say(person, CONSENTBOOK_USE_AND_TAPS, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
            CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_USE), CONSENTBOOK_ON);
            CHECK_EQ_U64(test, consentbook_bench_say(person, CONSENTBOOK_USE_AND_TAPS, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
            CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_USE), CONSENTBOOK_OFF);
            CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_TAPS), CONSENTBOOK_OFF);
            CHECK_EQ_U64(test, consentbook_bench_say(person, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
            CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_USE), CONSENTBOOK_ON);
            CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_TAPS), CONSENTBOOK_OFF);
        }
    }
}

static void t_a_no_counts_while_the_switch_is_off(ctest_t *test) {
    const consentbook_settings asking = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    const consentbook_settings closed = consentbook_bench_settings(CONSENTBOOK_OFF, FIRST);
    const consentbook_person *person = &consentbook_bench_visitor;
    CHECK(test, consentbook_bench_open(&asking));
    CHECK_EQ_U64(test, consentbook_bench_say(person, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK(test, consentbook_bench_restart(&closed));
    CHECK_EQ_U64(test, consentbook_bench_say(person, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST), CONSENTBOOK_SWITCH_OFF);
    CHECK_EQ_U64(test, consentbook_bench_say(person, CONSENTBOOK_USE, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK(test, consentbook_bench_restart(&asking));
    CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_USE), CONSENTBOOK_OFF);
}

static void t_without_a_number_a_class_or_a_sort_the_word_is_off(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ON, FIRST);
    const consentbook_person nobody = {.person_class = CONSENTBOOK_STAFF};
    const consentbook_person no_class = {.number = 7};
    const consentbook_person third_class = {.number = 7, .person_class = 3};
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_word(&consentbook_bench_waiter, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_word(&nobody, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(&no_class, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(&third_class, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(&consentbook_bench_waiter, 0), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(&consentbook_bench_waiter, CONSENTBOOK_USE_AND_TAPS), CONSENTBOOK_OFF);
}

CTEST_SUITE("consentbook_word",
            {"the_word_follows_the_table", t_the_word_follows_the_table},
            {"r23_a_no_counts_at_once", t_r23_a_no_counts_at_once},
            {"a_no_counts_while_the_switch_is_off", t_a_no_counts_while_the_switch_is_off},
            {"without_a_number_a_class_or_a_sort_the_word_is_off", t_without_a_number_a_class_or_a_sort_the_word_is_off})
