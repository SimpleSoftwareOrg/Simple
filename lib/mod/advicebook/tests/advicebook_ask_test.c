#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { YEAR_DAYS = 365, TEN_YEARS = 10 };

static bool same_text(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static void t_a_first_find_is_asked_with_its_numbers_and_words(ctest_t *test) {
    const advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    const uint64_t digest = UINT64_C(8811261045950731217);
    const advicebook_entry *entry;
    ev_head head;
    const unsigned char *payload = NULL;
    advicebook_made made;
    uint64_t number;
    CHECK(test, advicebook_bench_open());
    number = evtest_next_seq(&advicebook_bench_kit()->bench);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, advicebook_bench_t0), number);
    CHECK(test, evtest_output(&advicebook_bench_kit()->bench, 0, &head, &payload));
    if (payload == NULL) return;
    memcpy(&made, payload, sizeof made);
    CHECK_EQ_U64(test, made.digest, digest);
    CHECK_EQ_U64(test, made.figures.opens, 1000);
    CHECK_EQ_U64(test, made.figures.days_used, 4);
    entry = advicebook_find(advicebook_bench_book(), number);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_U64(test, entry->state, ADVICEBOOK_OPEN);
    CHECK_EQ_I64(test, memcmp(&entry->made, &made, sizeof made), 0);
    CHECK(test, same_text(advicebook_screen(entry), "orders") && same_text(advicebook_element(entry), "print_all"));
    CHECK(test, same_text(advicebook_sentence(entry), advice.sentence));
}

static void t_the_same_advice_is_asked_once_while_it_is_open(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    CHECK(test, advicebook_bench_ask(&advice, advicebook_bench_t0) != 0);
    advice.figures.opens = 2000;
    advice.sentence = "Other words.";
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_IS_OPEN);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, advicebook_bench_t0 + YEAR_DAYS * advicebook_bench_day_us), 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 1);
    CHECK_EQ_U64(test, advicebook_bench_book()->refused, 0);
    CHECK_EQ_U64(test, advicebook_bench_book()->dropped, 0);
}

static void t_another_kind_screen_or_element_is_another_advice(ctest_t *test) {
    const advicebook_bench_advice first = advicebook_bench_usual("ab", "cd");
    const advicebook_bench_advice shifted = advicebook_bench_usual("abc", "d");
    const advicebook_bench_advice whole_screen = advicebook_bench_usual("abcd", "");
    advicebook_bench_advice slow = first;
    slow.figures.kind = ADVICEBOOK_SLOW;
    CHECK(test, advicebook_bench_open());
    CHECK(test, advicebook_bench_ask(&first, advicebook_bench_t0) != 0);
    CHECK(test, advicebook_bench_ask(&shifted, advicebook_bench_t0) != 0);
    CHECK(test, advicebook_bench_ask(&whole_screen, advicebook_bench_t0) != 0);
    CHECK(test, advicebook_bench_ask(&slow, advicebook_bench_t0) != 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 4);
}

static void t_not_now_is_asked_again_after_90_days(ctest_t *test) {
    const advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    const int64_t again_us = advicebook_bench_t0 + 90 * advicebook_bench_day_us;
    uint64_t first;
    uint64_t second;
    CHECK(test, advicebook_bench_open());
    first = advicebook_bench_ask(&advice, advicebook_bench_t0 - 1);
    CHECK(test, advicebook_bench_answer(first, ADVICEBOOK_NOT_NOW, advicebook_bench_t0));
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, again_us - 1), ADVICEBOOK_IS_RESTING);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, again_us - 1), 0);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, advicebook_bench_t0 - 1), 0);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, INT64_MIN), 0);
    second = advicebook_bench_ask(&advice, again_us);
    CHECK(test, second > first && second != UINT64_MAX);
    CHECK(test, advicebook_find(advicebook_bench_book(), first) == NULL);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 1);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_NOT_NOW), 0);
    CHECK_EQ_U64(test, advicebook_find(advicebook_bench_book(), second)->person, 0);
}

static void t_rare_but_needed_is_never_asked_again(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    const int64_t late_us = advicebook_bench_t0 + (int64_t)TEN_YEARS * YEAR_DAYS * advicebook_bench_day_us;
    const advicebook_entry *kept = NULL;
    uint64_t number;
    CHECK(test, advicebook_bench_open());
    number = advicebook_bench_ask(&advice, advicebook_bench_t0);
    CHECK(test, advicebook_bench_answer(number, ADVICEBOOK_RARE_BUT_NEEDED, advicebook_bench_t0));
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, late_us), 0);
    CHECK(test, !advicebook_bench_gone(number, ADVICEBOOK_ELEMENT_GONE) && !advicebook_bench_gone(number, ADVICEBOOK_USED_NOW));
    CHECK(test, advicebook_bench_restart(late_us));
    advice.figures.opens = 90000;
    advice.figures.uses = 0;
    advice.sentence = "Nobody used it.";
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, late_us), ADVICEBOOK_IS_NEEDED);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, late_us), 0);
    CHECK_EQ_U64(test, advicebook_list(advicebook_bench_book(), ADVICEBOOK_RARE_BUT_NEEDED, &kept, 1), 1);
    CHECK(test, kept != NULL);
    if (kept == NULL) return;
    CHECK(test, same_text(advicebook_screen(kept), "orders") && same_text(advicebook_element(kept), "print_all"));
}

static void t_a_request_is_not_asked_again_until_it_is_gone(ctest_t *test) {
    const advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    const int64_t late_us = advicebook_bench_t0 + YEAR_DAYS * advicebook_bench_day_us;
    uint64_t number;
    CHECK(test, advicebook_bench_open());
    number = advicebook_bench_ask(&advice, advicebook_bench_t0);
    CHECK(test, advicebook_bench_answer(number, ADVICEBOOK_MAKE_A_REQUEST, advicebook_bench_t0));
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, late_us), ADVICEBOOK_IS_REQUESTED);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, late_us), 0);
    CHECK(test, advicebook_bench_gone(number, ADVICEBOOK_ELEMENT_GONE));
    CHECK(test, advicebook_bench_ask(&advice, late_us) > number);
}

static void t_two_finds_in_one_step_make_one_entry(ctest_t *test) {
    const advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    CHECK_EQ_I64(test, advicebook_bench_fold_made(&advice, 11), EVTEST_OK);
    CHECK_EQ_I64(test, advicebook_bench_fold_made(&advice, 12), EVTEST_OK);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 1);
    CHECK(test, advicebook_find(advicebook_bench_book(), 11) != NULL);
    CHECK(test, advicebook_find(advicebook_bench_book(), 12) == NULL);
}

static void t_a_number_is_given_once(ctest_t *test) {
    const advicebook_bench_advice first = advicebook_bench_usual("orders", "print_all");
    const advicebook_bench_advice second = advicebook_bench_usual("orders", "print_one");
    CHECK(test, advicebook_bench_open());
    CHECK_EQ_I64(test, advicebook_bench_fold_made(&first, 11), EVTEST_OK);
    CHECK_EQ_I64(test, advicebook_bench_fold_made(&second, 11), EVTEST_OK);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 1);
    CHECK_EQ_U64(test, advicebook_bench_book()->refused, 1);
}

CTEST_SUITE("advicebook_ask",
            {"a_first_find_is_asked_with_its_numbers_and_words", t_a_first_find_is_asked_with_its_numbers_and_words},
            {"the_same_advice_is_asked_once_while_it_is_open", t_the_same_advice_is_asked_once_while_it_is_open},
            {"another_kind_screen_or_element_is_another_advice", t_another_kind_screen_or_element_is_another_advice},
            {"not_now_is_asked_again_after_90_days", t_not_now_is_asked_again_after_90_days},
            {"rare_but_needed_is_never_asked_again", t_rare_but_needed_is_never_asked_again},
            {"a_request_is_not_asked_again_until_it_is_gone", t_a_request_is_not_asked_again_until_it_is_gone},
            {"two_finds_in_one_step_make_one_entry", t_two_finds_in_one_step_make_one_entry},
            {"a_number_is_given_once", t_a_number_is_given_once})
