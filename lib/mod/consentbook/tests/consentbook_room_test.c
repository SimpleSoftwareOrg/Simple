#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { FIRST = CONSENTBOOK_BENCH_FIRST_TEXT, BOTH = CONSENTBOOK_USE_AND_TAPS, ROOM = 3 };

static consentbook_book whole;

static consentbook_person staff(uint32_t number) {
    return (consentbook_person){.number = number, .person_class = CONSENTBOOK_STAFF};
}

static uint8_t say(uint32_t number, uint8_t sorts, uint8_t answer) {
    const consentbook_person person = staff(number);
    return consentbook_bench_say(&person, sorts, answer, FIRST);
}

static uint8_t word_of(uint32_t number, uint8_t sort) {
    const consentbook_person person = staff(number);
    return consentbook_bench_word(&person, sort);
}

static consentbook_settings with_room(uint8_t word, uint32_t persons_most) {
    consentbook_settings settings = consentbook_bench_settings(word, FIRST);
    settings.persons_most = persons_most;
    return settings;
}

static void expect_full(ctest_t *test, uint8_t word) {
    const consentbook_settings settings = with_room(word, ROOM);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, say(1, BOTH, CONSENTBOOK_YES), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, say(2, CONSENTBOOK_USE, CONSENTBOOK_NO), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, word_of(4, CONSENTBOOK_USE), word);
    CHECK_EQ_U64(test, say(3, BOTH, CONSENTBOOK_YES), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, say(4, BOTH, CONSENTBOOK_YES), CONSENTBOOK_FULL);
    CHECK_EQ_U64(test, say(4, BOTH, CONSENTBOOK_NO), CONSENTBOOK_FULL);
    CHECK_EQ_U64(test, consentbook_bench_book()->count, ROOM);
    CHECK_EQ_U64(test, word_of(4, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, word_of(4, CONSENTBOOK_TAPS), CONSENTBOOK_OFF);
}

static void t_a_full_book_refuses_new_people_and_measures_none_of_them(ctest_t *test) {
    for (uint8_t word = CONSENTBOOK_ASK; word <= CONSENTBOOK_ON; word++) {
        expect_full(test, word);
        CHECK_EQ_U64(test, word_of(2, CONSENTBOOK_TAPS), word);
        CHECK_EQ_U64(test, say(2, CONSENTBOOK_TAPS, CONSENTBOOK_YES), CONSENTBOOK_TAKEN);
        CHECK_EQ_U64(test, word_of(2, CONSENTBOOK_TAPS), CONSENTBOOK_ON);
        CHECK_EQ_U64(test, say(1, BOTH, CONSENTBOOK_NO), CONSENTBOOK_TAKEN);
        CHECK_EQ_U64(test, word_of(1, CONSENTBOOK_USE), CONSENTBOOK_OFF);
        CHECK_EQ_U64(test, consentbook_bench_book()->count, ROOM);
    }
}

static void t_a_smaller_number_forgets_nobody(ctest_t *test) {
    const consentbook_settings smaller = with_room(CONSENTBOOK_ASK, 1);
    const consentbook_settings larger = with_room(CONSENTBOOK_ASK, ROOM + 1);
    expect_full(test, CONSENTBOOK_ASK);
    CHECK(test, consentbook_bench_restart(&smaller));
    CHECK_EQ_U64(test, word_of(3, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, say(3, BOTH, CONSENTBOOK_NO), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, word_of(3, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, word_of(4, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK(test, consentbook_bench_restart(&larger));
    CHECK_EQ_U64(test, word_of(4, CONSENTBOOK_USE), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, say(4, BOTH, CONSENTBOOK_YES), CONSENTBOOK_TAKEN);
}

static void fold_one(uint32_t number, uint8_t answer) {
    const ev_head head = {.time_us = consentbook_bench_t0 + number};
    consentbook_answered event = {.person = number, .person_class = CONSENTBOOK_GUEST, .sorts = BOTH, .answer = answer};
    memset(event.text, FIRST, sizeof event.text);
    consentbook_book_on_answered(&whole, &head, &event);
}

static uint32_t count_words(const consentbook_settings *settings, uint32_t last, uint8_t word) {
    const consentbook_reading from = {.settings = settings, .book = &whole};
    uint32_t found = 0;
    for (uint32_t number = 1; number <= last; number++) {
        const consentbook_person person = {.number = number, .person_class = CONSENTBOOK_GUEST};
        if (consentbook_word(&from, &person, CONSENTBOOK_TAPS) == word) found++;
    }
    return found;
}

static void t_65536_people_fit_and_not_one_more(ctest_t *test) {
    const uint32_t most = CONSENTBOOK_PERSONS_MOST;
    const consentbook_settings settings = with_room(CONSENTBOOK_ON, UINT32_MAX);
    consentbook_wanted event = consentbook_bench_asked(&consentbook_bench_visitor, BOTH, CONSENTBOOK_NO, FIRST);
    memset(&whole, 0, sizeof whole);
    for (uint32_t number = 1; number <= most; number++) fold_one(number, number % 2 == 0 ? CONSENTBOOK_YES : CONSENTBOOK_NO);
    CHECK_EQ_U64(test, whole.count, 65536);
    CHECK_EQ_U64(test, count_words(&settings, most, CONSENTBOOK_ON), most / 2);
    CHECK_EQ_U64(test, count_words(&settings, most, CONSENTBOOK_OFF), most / 2);
    CHECK_EQ_U64(test, consentbook_judge(&settings, &whole, &event), CONSENTBOOK_TAKEN);
    event.person = most + 1;
    CHECK_EQ_U64(test, consentbook_judge(&settings, &whole, &event), CONSENTBOOK_FULL);
    CHECK_EQ_U64(test, whole.ignored, 0);
    fold_one(most + 1, CONSENTBOOK_YES);
    CHECK_EQ_U64(test, whole.ignored, 1);
    CHECK_EQ_U64(test, count_words(&settings, most + 1, CONSENTBOOK_ON), most / 2);
    fold_one(most, CONSENTBOOK_NO);
    CHECK_EQ_U64(test, count_words(&settings, most, CONSENTBOOK_ON), most / 2 - 1);
    CHECK_EQ_U64(test, whole.count, 65536);
}

static const ev_head wild_head = {.time_us = 1};

static void t_an_answer_out_of_range_is_ignored(ctest_t *test) {
    static const consentbook_answered wrong[] = {
        {.person_class = CONSENTBOOK_STAFF, .sorts = BOTH, .answer = CONSENTBOOK_YES},
        {.person = 1, .sorts = BOTH, .answer = CONSENTBOOK_YES},
        {.person = 1, .person_class = 3, .sorts = BOTH, .answer = CONSENTBOOK_YES},
        {.person = 1, .person_class = CONSENTBOOK_STAFF, .answer = CONSENTBOOK_YES},
        {.person = 1, .person_class = CONSENTBOOK_STAFF, .sorts = 4, .answer = CONSENTBOOK_YES},
        {.person = 1, .person_class = CONSENTBOOK_STAFF, .sorts = BOTH},
        {.person = 1, .person_class = CONSENTBOOK_STAFF, .sorts = BOTH, .answer = 3},
    };
    memset(&whole, 0, sizeof whole);
    for (uint32_t index = 0; index < 7; index++) consentbook_book_on_answered(&whole, &wild_head, &wrong[index]);
    CHECK_EQ_U64(test, whole.ignored, 7);
    CHECK_EQ_U64(test, whole.count, 0);
}

static void t_an_old_event_with_a_language_that_is_none_keeps_it_as_not_known(ctest_t *test) {
    static const char none[CONSENTBOOK_LANGUAGE_BYTES] = {0};
    const consentbook_answered event = {.person = 1, .person_class = CONSENTBOOK_STAFF, .sorts = BOTH, .answer = CONSENTBOOK_YES,
                                        .language = {'B', 'g'}};
    memset(&whole, 0, sizeof whole);
    consentbook_book_on_answered(&whole, &wild_head, &event);
    CHECK_EQ_U64(test, whole.count, 1);
    CHECK_EQ_U64(test, whole.entries[0].answers[0].answer, CONSENTBOOK_YES);
    CHECK_EQ_MEM(test, whole.entries[0].answers[0].language, sizeof none, none, sizeof none);
}

static void t_a_reason_or_class_out_of_range_is_ignored(ctest_t *test) {
    static const consentbook_refused reasons[] = {{.why = 0}, {.why = 5}};
    static const consentbook_switched classes[] = {{.person_class = 0}, {.person_class = 3}};
    memset(&whole, 0, sizeof whole);
    for (uint32_t index = 0; index < 2; index++) consentbook_book_on_refused(&whole, &wild_head, &reasons[index]);
    for (uint32_t index = 0; index < 2; index++) consentbook_book_on_switched(&whole, &wild_head, &classes[index]);
    CHECK_EQ_U64(test, whole.ignored, 4);
    whole.ignored = UINT32_MAX;
    consentbook_book_on_refused(&whole, &wild_head, &reasons[0]);
    CHECK_EQ_U64(test, whole.ignored, UINT32_MAX);
}

CTEST_SUITE("consentbook_room",
            {"a_full_book_refuses_new_people_and_measures_none_of_them", t_a_full_book_refuses_new_people_and_measures_none_of_them},
            {"a_smaller_number_forgets_nobody", t_a_smaller_number_forgets_nobody},
            {"65536_people_fit_and_not_one_more", t_65536_people_fit_and_not_one_more},
            {"an_answer_out_of_range_is_ignored", t_an_answer_out_of_range_is_ignored},
            {"an_old_event_with_a_language_that_is_none_keeps_it_as_not_known",
             t_an_old_event_with_a_language_that_is_none_keeps_it_as_not_known},
            {"a_reason_or_class_out_of_range_is_ignored", t_a_reason_or_class_out_of_range_is_ignored})
