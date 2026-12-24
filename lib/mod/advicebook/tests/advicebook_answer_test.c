#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { NEVER_GIVEN = 99999, UNKNOWN_WORD = 9 };

static uint64_t ask_one(ctest_t *test, const char *element) {
    const advicebook_bench_advice advice = advicebook_bench_usual("orders", element);
    uint64_t number = advicebook_bench_ask(&advice, advicebook_bench_t0);
    CHECK(test, number != 0 && number != UINT64_MAX);
    return number;
}

static bool is_request(const advicebook_answered *event) {
    return advicebook_request(advicebook_bench_book(), event, advicebook_bench_t0) != NULL;
}

static void expect_refused(ctest_t *test, const advicebook_answered *event, int64_t time_us, advicebook_answer why) {
    static advicebook_book before;
    before = *advicebook_bench_book();
    CHECK_EQ_I64(test, advicebook_may_answer(&before, event, time_us), why);
    CHECK(test, advicebook_request(&before, event, time_us) == NULL);
    advicebook_book_on_answered(&before, &(ev_head){.time_us = time_us}, event);
    CHECK_EQ_U64(test, before.refused, advicebook_bench_book()->refused + 1);
    before.refused--;
    CHECK_EQ_I64(test, memcmp(&before, advicebook_bench_book(), sizeof before), 0);
}

static void t_r17_no_request_without_an_answer(ctest_t *test) {
    advicebook_answered yes;
    uint64_t number;
    CHECK(test, advicebook_bench_open());
    number = ask_one(test, "print_all");
    CHECK_EQ_U64(test, evtest_output_count(&advicebook_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_MAKE_A_REQUEST), 0);
    CHECK(test, advicebook_bench_restart(advicebook_bench_t0));
    CHECK_EQ_U64(test, evtest_output_count(&advicebook_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_MAKE_A_REQUEST), 0);
    yes = advicebook_bench_word(number, ADVICEBOOK_MAKE_A_REQUEST);
    CHECK(test, is_request(&yes));
    if (!is_request(&yes)) return;
    CHECK_EQ_U64(test, advicebook_request(advicebook_bench_book(), &yes, advicebook_bench_t0)->made.number, number);
    CHECK_EQ_I64(test, advicebook_bench_send_answer(&yes, advicebook_bench_t0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&advicebook_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_MAKE_A_REQUEST), 1);
    CHECK(test, !is_request(&yes));
}

static void t_only_make_a_request_is_a_request(ctest_t *test) {
    advicebook_answered word;
    CHECK(test, advicebook_bench_open());
    word = advicebook_bench_word(ask_one(test, "print_all"), ADVICEBOOK_RARE_BUT_NEEDED);
    CHECK(test, !is_request(&word));
    word.answer = ADVICEBOOK_NOT_NOW;
    CHECK(test, !is_request(&word));
    word.answer = ADVICEBOOK_MAKE_A_REQUEST;
    CHECK(test, is_request(&word));
}

static void t_the_answer_names_the_person_and_the_time(ctest_t *test) {
    const advicebook_entry *entry;
    uint64_t number;
    CHECK(test, advicebook_bench_open());
    (void)ask_one(test, "print_all");
    number = ask_one(test, "print_one");
    CHECK(test, advicebook_bench_answer(number, ADVICEBOOK_MAKE_A_REQUEST, advicebook_bench_t0 + 5));
    entry = advicebook_find(advicebook_bench_book(), number);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_U64(test, entry->person, ADVICEBOOK_BENCH_PERSON);
    CHECK_EQ_I64(test, entry->answered_us, advicebook_bench_t0 + 5);
    CHECK_EQ_U64(test, entry->state, ADVICEBOOK_MAKE_A_REQUEST);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 1);
}

static void t_an_answer_to_an_unknown_or_closed_number_is_refused(ctest_t *test) {
    static const uint8_t words[] = {ADVICEBOOK_MAKE_A_REQUEST, ADVICEBOOK_RARE_BUT_NEEDED, ADVICEBOOK_NOT_NOW};
    static const char *const names[] = {"first", "second", "third"};
    const advicebook_answered unknown = advicebook_bench_word(NEVER_GIVEN, ADVICEBOOK_MAKE_A_REQUEST);
    advicebook_answered gone;
    CHECK(test, advicebook_bench_open());
    expect_refused(test, &unknown, advicebook_bench_t0, ADVICEBOOK_UNKNOWN_NUMBER);
    for (size_t index = 0; index < sizeof words; index++) {
        const uint64_t number = ask_one(test, names[index]);
        const advicebook_answered again = advicebook_bench_word(number, ADVICEBOOK_MAKE_A_REQUEST);
        CHECK(test, advicebook_bench_answer(number, words[index], advicebook_bench_t0));
        expect_refused(test, &again, advicebook_bench_t0, ADVICEBOOK_IS_CLOSED);
    }
    gone = advicebook_bench_word(ask_one(test, "fourth"), ADVICEBOOK_MAKE_A_REQUEST);
    CHECK(test, advicebook_bench_gone(gone.number, ADVICEBOOK_USED_NOW));
    expect_refused(test, &gone, advicebook_bench_t0, ADVICEBOOK_UNKNOWN_NUMBER);
}

static void t_an_answer_without_a_person_or_a_known_word_is_refused(ctest_t *test) {
    advicebook_answered event;
    CHECK(test, advicebook_bench_open());
    event = advicebook_bench_word(ask_one(test, "print_all"), ADVICEBOOK_MAKE_A_REQUEST);
    event.person = 0;
    CHECK_EQ_I64(test, advicebook_bench_send_answer(&event, advicebook_bench_t0), EVTEST_INVALID);
    expect_refused(test, &event, advicebook_bench_t0, ADVICEBOOK_WITHOUT_PERSON);
    event.person = 1;
    event.answer = 0;
    expect_refused(test, &event, advicebook_bench_t0, ADVICEBOOK_UNKNOWN_WORD);
    event.answer = UNKNOWN_WORD;
    expect_refused(test, &event, advicebook_bench_t0, ADVICEBOOK_UNKNOWN_WORD);
}

static void t_not_now_needs_a_known_time_and_the_others_do_not(ctest_t *test) {
    advicebook_answered event;
    CHECK(test, advicebook_bench_open());
    event = advicebook_bench_word(ask_one(test, "print_all"), ADVICEBOOK_NOT_NOW);
    expect_refused(test, &event, INT64_MIN, ADVICEBOOK_WITHOUT_TIME);
    CHECK(test, advicebook_bench_answer(event.number, ADVICEBOOK_RARE_BUT_NEEDED, INT64_MIN));
    CHECK(test, advicebook_bench_answer(ask_one(test, "print_one"), ADVICEBOOK_MAKE_A_REQUEST, INT64_MIN));
}

static void t_what_is_gone_leaves_the_list(ctest_t *test) {
    const advicebook_gone nothing = {.number = NEVER_GIVEN, .why = ADVICEBOOK_ELEMENT_GONE};
    advicebook_gone event = {.why = ADVICEBOOK_USED_NOW + 1};
    CHECK(test, advicebook_bench_open());
    event.number = ask_one(test, "print_all");
    CHECK_EQ_I64(test, advicebook_may_go(advicebook_bench_book(), &nothing), ADVICEBOOK_UNKNOWN_NUMBER);
    CHECK_EQ_I64(test, advicebook_may_go(advicebook_bench_book(), &event), ADVICEBOOK_UNKNOWN_WORD);
    CHECK(test, !advicebook_bench_gone(NEVER_GIVEN, ADVICEBOOK_ELEMENT_GONE));
    CHECK(test, advicebook_bench_gone(event.number, ADVICEBOOK_ELEMENT_GONE));
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 0);
    CHECK(test, advicebook_find(advicebook_bench_book(), event.number) == NULL);
    event.number = ask_one(test, "print_all");
    CHECK(test, advicebook_bench_answer(event.number, ADVICEBOOK_NOT_NOW, advicebook_bench_t0));
    event.why = ADVICEBOOK_USED_NOW;
    CHECK_EQ_I64(test, advicebook_may_go(advicebook_bench_book(), &event), ADVICEBOOK_IS_CLOSED);
    CHECK(test, !advicebook_bench_gone(event.number, ADVICEBOOK_USED_NOW));
}

CTEST_SUITE("advicebook_answer",
            {"r17_no_request_without_an_answer", t_r17_no_request_without_an_answer},
            {"only_make_a_request_is_a_request", t_only_make_a_request_is_a_request},
            {"the_answer_names_the_person_and_the_time", t_the_answer_names_the_person_and_the_time},
            {"an_answer_to_an_unknown_or_closed_number_is_refused", t_an_answer_to_an_unknown_or_closed_number_is_refused},
            {"an_answer_without_a_person_or_a_known_word_is_refused", t_an_answer_without_a_person_or_a_known_word_is_refused},
            {"not_now_needs_a_known_time_and_the_others_do_not", t_not_now_needs_a_known_time_and_the_others_do_not},
            {"what_is_gone_leaves_the_list", t_what_is_gone_leaves_the_list})
