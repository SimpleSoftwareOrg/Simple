#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/slotindex/tests/slotindex_kit.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { FIRST = CONSENTBOOK_BENCH_FIRST_TEXT, BOTH = CONSENTBOOK_USE_AND_TAPS, PEOPLE = 5 };

static const consentbook_person *const waiter = &consentbook_bench_waiter;
static const consentbook_person *const visitor = &consentbook_bench_visitor;
static const consentbook_person people[PEOPLE] = {{.number = 7, .person_class = CONSENTBOOK_STAFF},
                                                  {.number = 7, .person_class = CONSENTBOOK_GUEST},
                                                  {.number = 8, .person_class = CONSENTBOOK_GUEST},
                                                  {.number = UINT32_MAX, .person_class = CONSENTBOOK_STAFF},
                                                  {.number = 8, .person_class = CONSENTBOOK_STAFF}};
static const ev_head fold_head = {.time_us = 1};
static consentbook_book whole;
static consentbook_book other;

static bool open_with(uint32_t persons_most) {
    consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    settings.persons_most = persons_most;
    return consentbook_bench_open(&settings);
}

static void expect_unknown(ctest_t *test, const consentbook_person *person) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    static const consentbook_answer none[CONSENTBOOK_SORTS];
    const consentbook_reading from = {.settings = &settings, .book = consentbook_bench_book()};
    consentbook_view view;
    consentbook_look(&from, person, &view);
    CHECK_EQ_MEM(test, view.answers, sizeof view.answers, none, sizeof none);
    CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_USE), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_word(person, CONSENTBOOK_TAPS), CONSENTBOOK_ASK);
}

static void t_a_forgotten_person_is_unknown(ctest_t *test) {
    CHECK(test, open_with(PEOPLE));
    whole = *consentbook_bench_book();
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK(test, consentbook_bench_forget(waiter));
    expect_unknown(test, waiter);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_book()->count, 1);
    CHECK(test, consentbook_bench_forget(visitor));
    expect_unknown(test, visitor);
    CHECK_EQ_I64(test, memcmp(&whole, consentbook_bench_book(), sizeof whole), 0);
}

static void t_a_forgotten_person_is_unknown_after_a_restart_from_the_log(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK(test, consentbook_bench_forget(waiter));
    whole = *consentbook_bench_book();
    CHECK(test, consentbook_bench_restart(&settings));
    expect_unknown(test, waiter);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_I64(test, memcmp(&whole, consentbook_bench_book(), sizeof whole), 0);
}

static void t_a_forgotten_person_is_unknown_after_a_start_from_a_saved_state(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    other = *consentbook_bench_book();
    CHECK(test, consentbook_bench_forget(waiter));
    whole = *consentbook_bench_book();
    CHECK(test, consentbook_bench_resume(&settings, &whole));
    expect_unknown(test, waiter);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK(test, consentbook_bench_resume(&settings, &other));
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK(test, consentbook_bench_forget(waiter));
    expect_unknown(test, waiter);
    CHECK_EQ_I64(test, memcmp(&whole, consentbook_bench_book(), sizeof whole), 0);
}

static void fold_answer(const consentbook_person *person, uint8_t answer) {
    const consentbook_answered event = {.person = person->number, .person_class = person->person_class, .sorts = BOTH, .answer = answer,
                                        .text = {FIRST}, .language = {'b', 'g'}};
    consentbook_book_on_answered(&whole, &fold_head, &event);
}

static void fold_forgotten(const consentbook_person *person) {
    const consentbook_forgotten event = {.person = person->number, .person_class = person->person_class};
    consentbook_book_on_forgotten(&whole, &fold_head, &event);
}

static uint32_t bucket_of(const void *rows, uint32_t slot) {
    const consentbook_entry *entry = (const consentbook_entry *)rows + slot;
    return entry->person.number == 0 ? SLOTINDEX_NONE : slotindex_of_number(entry->person.number);
}

static uint8_t answer_in(const consentbook_person *person) {
    static const consentbook_settings settings;
    const consentbook_reading from = {.settings = &settings, .book = &whole};
    consentbook_view view;
    consentbook_look(&from, person, &view);
    return view.answers[1].answer;
}

static uint32_t entries_in_use(void) {
    static const consentbook_entry none;
    uint32_t used = 0;
    for (uint32_t place = 0; place < CONSENTBOOK_PERSONS_MOST; place++) {
        if (memcmp(&whole.entries[place], &none, sizeof none) != 0) used++;
    }
    return used;
}

static void t_from_each_place_one_goes_and_the_others_stay(ctest_t *test) {
    for (uint32_t gone = 0; gone < PEOPLE; gone++) {
        memset(&whole, 0, sizeof whole);
        for (uint32_t index = 0; index < PEOPLE; index++) fold_answer(&people[index], index % 2 == 0 ? CONSENTBOOK_YES : CONSENTBOOK_NO);
        fold_forgotten(&people[gone]);
        for (uint32_t index = 0; index < PEOPLE; index++) {
            const uint8_t kept = index % 2 == 0 ? CONSENTBOOK_YES : CONSENTBOOK_NO;
            CHECK_EQ_U64(test, answer_in(&people[index]), index == gone ? 0 : kept);
        }
        CHECK_EQ_U64(test, whole.count, PEOPLE - 1);
        CHECK_EQ_U64(test, entries_in_use(), PEOPLE - 1);
        CHECK(test, slotindex_kit_sound(&whole.index, whole.entries, bucket_of));
    }
}

static void t_somebody_without_an_answer_is_forgotten_without_a_trace(ctest_t *test) {
    memset(&whole, 0, sizeof whole);
    fold_forgotten(&people[0]);
    CHECK_EQ_U64(test, whole.count, 0);
    fold_answer(&people[0], CONSENTBOOK_YES);
    other = whole;
    fold_forgotten(&people[1]);
    fold_forgotten(&people[2]);
    CHECK_EQ_I64(test, memcmp(&whole, &other, sizeof whole), 0);
}

static void t_a_person_out_of_range_is_ignored(ctest_t *test) {
    static const consentbook_person wrong[] = {{.person_class = CONSENTBOOK_STAFF}, {.number = 7}, {.number = 7, .person_class = 3}};
    memset(&whole, 0, sizeof whole);
    fold_answer(&people[0], CONSENTBOOK_YES);
    other = whole;
    for (uint32_t index = 0; index < 3; index++) fold_forgotten(&wrong[index]);
    CHECK_EQ_U64(test, whole.ignored, 3);
    whole.ignored = 0;
    CHECK_EQ_I64(test, memcmp(&whole, &other, sizeof whole), 0);
}

static void t_an_answer_after_it_starts_from_nothing(ctest_t *test) {
    CHECK(test, open_with(PEOPLE));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_NO, FIRST), CONSENTBOOK_TAKEN);
    CHECK(test, consentbook_bench_forget(waiter));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, CONSENTBOOK_USE, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), CONSENTBOOK_ON);
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_TAPS), CONSENTBOOK_ASK);
}

static void t_the_place_is_free_for_somebody_else(ctest_t *test) {
    CHECK(test, open_with(1));
    CHECK_EQ_U64(test, consentbook_bench_say(waiter, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_FULL);
    CHECK(test, consentbook_bench_forget(waiter));
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
}

static consentbook_person guest(uint32_t number) {
    return (consentbook_person){.number = number, .person_class = CONSENTBOOK_GUEST};
}

static void t_a_full_book_of_65536_forgets_half_and_takes_as_many(ctest_t *test) {
    const uint32_t most = CONSENTBOOK_PERSONS_MOST;
    memset(&whole, 0, sizeof whole);
    for (uint32_t number = 1; number <= most; number++) {
        const consentbook_person person = guest(number);
        fold_answer(&person, CONSENTBOOK_YES);
    }
    for (uint32_t number = 1; number <= most; number += 2) {
        const consentbook_person person = guest(number);
        fold_forgotten(&person);
    }
    CHECK_EQ_U64(test, whole.count, most / 2);
    CHECK_EQ_U64(test, entries_in_use(), most / 2);
    CHECK(test, slotindex_kit_sound(&whole.index, whole.entries, bucket_of));
    for (uint32_t number = most + 1; number <= most + most / 2; number++) {
        const consentbook_person person = guest(number);
        fold_answer(&person, CONSENTBOOK_NO);
    }
    CHECK_EQ_U64(test, whole.count, most);
    CHECK_EQ_U64(test, whole.ignored, 0);
    CHECK(test, slotindex_kit_sound(&whole.index, whole.entries, bucket_of));
}

CTEST_SUITE("consentbook_forget",
            {"a_forgotten_person_is_unknown", t_a_forgotten_person_is_unknown},
            {"a_forgotten_person_is_unknown_after_a_restart_from_the_log", t_a_forgotten_person_is_unknown_after_a_restart_from_the_log},
            {"a_forgotten_person_is_unknown_after_a_start_from_a_saved_state",
             t_a_forgotten_person_is_unknown_after_a_start_from_a_saved_state},
            {"from_each_place_one_goes_and_the_others_stay", t_from_each_place_one_goes_and_the_others_stay},
            {"somebody_without_an_answer_is_forgotten_without_a_trace", t_somebody_without_an_answer_is_forgotten_without_a_trace},
            {"a_person_out_of_range_is_ignored", t_a_person_out_of_range_is_ignored},
            {"an_answer_after_it_starts_from_nothing", t_an_answer_after_it_starts_from_nothing},
            {"the_place_is_free_for_somebody_else", t_the_place_is_free_for_somebody_else},
            {"a_full_book_of_65536_forgets_half_and_takes_as_many", t_a_full_book_of_65536_forgets_half_and_takes_as_many})
