#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { OPEN = ADVICEBOOK_OPEN_MOST, KNOWN = ADVICEBOOK_KNOWN_MOST, LATER = 600 };

static uint64_t numbers[KNOWN];

static uint64_t ask(uint32_t index, int64_t time_us) {
    const advicebook_bench_advice advice = advicebook_bench_numbered(index);
    return advicebook_bench_ask(&advice, time_us);
}

static advicebook_asking may_ask(uint32_t index, int64_t time_us) {
    const advicebook_bench_advice advice = advicebook_bench_numbered(index);
    return advicebook_bench_may_ask(&advice, time_us);
}

static bool is_known(uint32_t index) {
    return advicebook_find(advicebook_bench_book(), numbers[index]) != NULL;
}

static void expect_known(ctest_t *test, bool first, bool second, bool third) {
    CHECK(test, is_known(0) == first);
    CHECK(test, is_known(1) == second);
    CHECK(test, is_known(2) == third);
}

static bool fill(uint32_t first, uint32_t end, uint8_t word) {
    bool all_taken = true;
    for (uint32_t index = first; index < end; index++) {
        numbers[index] = ask(index, advicebook_bench_t0);
        all_taken = all_taken && numbers[index] != 0 && numbers[index] != UINT64_MAX;
        if (word != ADVICEBOOK_FREE) all_taken = all_taken && advicebook_bench_answer(numbers[index], word, advicebook_bench_t0 + index);
    }
    return all_taken;
}

static void t_64_are_open_and_more_are_dropped_and_counted(ctest_t *test) {
    CHECK(test, advicebook_bench_open());
    CHECK(test, fill(0, OPEN, ADVICEBOOK_FREE));
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 64);
    CHECK_EQ_I64(test, may_ask(OPEN, advicebook_bench_t0), ADVICEBOOK_TOO_MANY_OPEN);
    CHECK_EQ_U64(test, ask(OPEN, advicebook_bench_t0), 0);
    CHECK_EQ_U64(test, ask(OPEN + 1, advicebook_bench_t0), 0);
    CHECK_EQ_U64(test, ask(0, advicebook_bench_t0), 0);
    CHECK_EQ_U64(test, advicebook_bench_book()->dropped, 2);
    CHECK_EQ_U64(test, advicebook_bench_book()->refused, 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 64);
    CHECK(test, advicebook_bench_answer(numbers[3], ADVICEBOOK_NOT_NOW, advicebook_bench_t0));
    CHECK(test, ask(OPEN, advicebook_bench_t0) != 0);
    CHECK(test, advicebook_bench_gone(numbers[4], ADVICEBOOK_USED_NOW));
    CHECK(test, ask(OPEN + 1, advicebook_bench_t0) != 0);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 64);
}

static void t_a_made_without_room_is_dropped_and_counted(ctest_t *test) {
    const advicebook_bench_advice more = advicebook_bench_numbered(OPEN);
    CHECK(test, advicebook_bench_open());
    CHECK(test, fill(0, OPEN, ADVICEBOOK_FREE));
    CHECK_EQ_I64(test, advicebook_bench_fold_made(&more, evtest_next_seq(&advicebook_bench_kit()->bench)), EVTEST_OK);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 64);
    CHECK_EQ_U64(test, advicebook_bench_book()->dropped, 1);
}

static void t_a_full_book_asks_nothing_new_and_forgets_no_answer(ctest_t *test) {
    const int64_t late_us = advicebook_bench_t0 + 4000 * advicebook_bench_day_us;
    CHECK(test, advicebook_bench_open());
    CHECK(test, fill(0, KNOWN / 2, ADVICEBOOK_RARE_BUT_NEEDED));
    CHECK(test, fill(KNOWN / 2, KNOWN, ADVICEBOOK_MAKE_A_REQUEST));
    CHECK_EQ_I64(test, may_ask(LATER, late_us), ADVICEBOOK_BOOK_FULL);
    CHECK_EQ_U64(test, ask(LATER, late_us), 0);
    CHECK_EQ_U64(test, advicebook_bench_book()->dropped, 1);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_RARE_BUT_NEEDED), 256);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_MAKE_A_REQUEST), 256);
    CHECK_EQ_I64(test, may_ask(0, late_us), ADVICEBOOK_IS_NEEDED);
    CHECK_EQ_I64(test, may_ask(KNOWN - 1, late_us), ADVICEBOOK_IS_REQUESTED);
    CHECK(test, advicebook_bench_gone(numbers[KNOWN - 1], ADVICEBOOK_ELEMENT_GONE));
    CHECK(test, ask(LATER, late_us) != 0);
}

static void t_a_full_book_gives_the_place_of_the_oldest_not_now_that_is_over(ctest_t *test) {
    const int64_t over_us = advicebook_bench_t0 + 90 * advicebook_bench_day_us;
    CHECK(test, advicebook_bench_open());
    CHECK(test, fill(3, KNOWN, ADVICEBOOK_RARE_BUT_NEEDED));
    CHECK(test, fill(1, 3, ADVICEBOOK_NOT_NOW));
    numbers[0] = ask(0, advicebook_bench_t0);
    CHECK(test, advicebook_bench_answer(numbers[0], ADVICEBOOK_NOT_NOW, advicebook_bench_t0 + 9));
    CHECK_EQ_I64(test, may_ask(LATER, over_us), ADVICEBOOK_BOOK_FULL);
    CHECK(test, ask(LATER, over_us + 9) != 0);
    expect_known(test, true, false, true);
    CHECK(test, ask(LATER + 1, over_us + 9) != 0);
    expect_known(test, true, false, false);
    CHECK_EQ_U64(test, advicebook_bench_book()->dropped, 0);
}

static void t_a_free_place_is_taken_before_an_old_answer(ctest_t *test) {
    const int64_t over_us = advicebook_bench_t0 + 91 * advicebook_bench_day_us;
    CHECK(test, advicebook_bench_open());
    CHECK(test, fill(0, 1, ADVICEBOOK_NOT_NOW));
    CHECK(test, ask(1, over_us) != 0);
    CHECK(test, is_known(0));
}

static void t_a_list_ends_at_its_room(ctest_t *test) {
    const advicebook_entry *list[3] = {NULL, NULL, NULL};
    CHECK(test, advicebook_bench_open());
    CHECK(test, fill(0, 5, ADVICEBOOK_FREE));
    CHECK_EQ_U64(test, advicebook_list(advicebook_bench_book(), ADVICEBOOK_OPEN, list, 2), 2);
    CHECK(test, list[0] != NULL && list[1] != NULL && list[2] == NULL);
    CHECK_EQ_U64(test, advicebook_list(advicebook_bench_book(), ADVICEBOOK_FREE, list, 3), 0);
    CHECK(test, advicebook_find(advicebook_bench_book(), 0) == NULL);
}

CTEST_SUITE("advicebook_room",
            {"64_are_open_and_more_are_dropped_and_counted", t_64_are_open_and_more_are_dropped_and_counted},
            {"a_made_without_room_is_dropped_and_counted", t_a_made_without_room_is_dropped_and_counted},
            {"a_full_book_asks_nothing_new_and_forgets_no_answer", t_a_full_book_asks_nothing_new_and_forgets_no_answer},
            {"a_full_book_gives_the_place_of_the_oldest_not_now_that_is_over",
             t_a_full_book_gives_the_place_of_the_oldest_not_now_that_is_over},
            {"a_free_place_is_taken_before_an_old_answer", t_a_free_place_is_taken_before_an_old_answer},
            {"a_list_ends_at_its_room", t_a_list_ends_at_its_room})
