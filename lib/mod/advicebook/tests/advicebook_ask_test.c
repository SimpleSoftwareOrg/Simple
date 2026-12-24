#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { YEAR_DAYS = 365, TEN_YEARS = 10 };

static bool same_text(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static void expect_figures(ctest_t *test, const advicebook_figures *figures) {
    CHECK_EQ_U64(test, figures->opens, 1000);
    CHECK_EQ_U64(test, figures->days_used, 4);
    CHECK_EQ_U64(test, figures->project, ADVICEBOOK_BENCH_PROJECT);
    CHECK_EQ_U64(test, figures->version, 41);
    CHECK_EQ_U64(test, figures->cases, 60);
    CHECK_EQ_U64(test, figures->cases_of, 900);
}

static void t_a_first_find_is_asked_with_its_numbers_and_words(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    const uint64_t digest = UINT64_C(10247049110413794102);
    const advicebook_entry *entry;
    ev_head head;
    const unsigned char *payload = NULL;
    advicebook_made made;
    uint64_t number;
    advice.figures.cases = 60;
    advice.figures.cases_of = 900;
    CHECK(test, advicebook_bench_open());
    number = evtest_next_seq(&advicebook_bench_kit()->bench);
    CHECK_EQ_U64(test, advicebook_bench_ask(&advice, advicebook_bench_t0), number);
    CHECK(test, evtest_output(&advicebook_bench_kit()->bench, 0, &head, &payload));
    if (payload == NULL) return;
    memcpy(&made, payload, sizeof made);
    CHECK_EQ_U64(test, made.digest, digest);
    expect_figures(test, &made.figures);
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
    advice.figures.version = 42;
    advice.figures.cases_of = 1;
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

static void t_rare_but_needed_in_one_project_silences_no_other(ctest_t *test) {
    const advicebook_bench_advice first = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    CHECK(test, advicebook_bench_answer(advicebook_bench_ask(&first, advicebook_bench_t0), ADVICEBOOK_RARE_BUT_NEEDED, advicebook_bench_t0));
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        advicebook_bench_advice other = first;
        other.figures.project += UINT32_C(1) << shift;
        CHECK_EQ_I64(test, advicebook_bench_may_ask(&other, advicebook_bench_t0), ADVICEBOOK_IS_NEW);
        CHECK(test, advicebook_bench_ask(&other, advicebook_bench_t0) != 0);
    }
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 4);
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&first, advicebook_bench_t0), ADVICEBOOK_IS_NEEDED);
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

static void t_a_made_without_a_digest_is_refused(ctest_t *test) {
    static const unsigned char text[] = "ordersprint_allWords.";
    static advicebook_book book;
    const ev_head head = {.time_us = advicebook_bench_t0};
    const ev_bytes tail = {.bytes = text, .len = sizeof text - 1};
    advicebook_made made = {.number = 1, .figures = advicebook_bench_usual("", "").figures};
    made.figures.screen_bytes = 6;
    made.figures.element_bytes = 9;
    made.figures.sentence_bytes = 6;
    memset(&book, 0, sizeof book);
    advicebook_book_on_made(&book, &head, &made, tail);
    CHECK_EQ_U64(test, book.refused, 1);
    CHECK(test, advicebook_find(&book, 1) == NULL);
    made.digest = 1;
    advicebook_book_on_made(&book, &head, &made, tail);
    CHECK_EQ_U64(test, book.refused, 1);
    CHECK(test, advicebook_find(&book, 1) != NULL);
}

CTEST_SUITE("advicebook_ask",
            {"a_first_find_is_asked_with_its_numbers_and_words", t_a_first_find_is_asked_with_its_numbers_and_words},
            {"the_same_advice_is_asked_once_while_it_is_open", t_the_same_advice_is_asked_once_while_it_is_open},
            {"another_kind_screen_or_element_is_another_advice", t_another_kind_screen_or_element_is_another_advice},
            {"not_now_is_asked_again_after_90_days", t_not_now_is_asked_again_after_90_days},
            {"rare_but_needed_is_never_asked_again", t_rare_but_needed_is_never_asked_again},
            {"rare_but_needed_in_one_project_silences_no_other", t_rare_but_needed_in_one_project_silences_no_other},
            {"a_request_is_not_asked_again_until_it_is_gone", t_a_request_is_not_asked_again_until_it_is_gone},
            {"two_finds_in_one_step_make_one_entry", t_two_finds_in_one_step_make_one_entry},
            {"a_number_is_given_once", t_a_number_is_given_once},
            {"a_made_without_a_digest_is_refused", t_a_made_without_a_digest_is_refused})
