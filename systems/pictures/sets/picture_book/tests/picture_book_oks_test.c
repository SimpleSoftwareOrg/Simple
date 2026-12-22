#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

static sets_ok_record oks_records[64];

static void t_an_ok_names_only_the_pictures_that_are_current(ctest_t *test) {
    sets_ok_record record = picture_book_bench_record(1, 9);
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_bring(1, 4, 12);
    picture_book_bench_name(&record, 3, 11);
    picture_book_bench_name(&record, 4, 99);
    picture_book_bench_name(&record, 5, 13);
    picture_book_bench_ok(1, &record, 1);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.number, 1);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.person, 7);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 4)->given.number, 0);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.stale_sizes, 2);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.malformed, 0);
    CHECK_EQ_U64(test, picture_book_next_number(picture_book_bench_book()), 2);
}

static void t_a_zero_hash_never_matches_an_empty_place(ctest_t *test) {
    sets_ok_record record = picture_book_bench_record(1, 9);
    picture_book_bench_open();
    picture_book_bench_waive(1, 5, 1);
    record.size_count = 1;
    record.sizes[0] = 5;
    picture_book_bench_ok(1, &record, 1);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 5)->given.number, 0);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.stale_sizes, 1);
}

static void t_taking_back_an_ok_brings_the_one_before(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    picture_book_bench_bring(1, 3, 12);
    picture_book_bench_ok_one(2, 1, 3, 12);
    const picture_book_place *place = picture_book_bench_place(1, 3);
    CHECK_EQ_U64(test, place->given.number, 2);
    CHECK_EQ_U64(test, place->given_before.number, 1);
    picture_book_bench_undo(2);
    CHECK_EQ_U64(test, place->given.number, 1);
    CHECK_EQ_U64(test, place->given_before.number, 0);
    picture_book_bench_undo(1);
    CHECK_EQ_U64(test, place->given.number, 0);
}

static void t_an_ok_taken_back_under_a_newer_one_never_returns(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    picture_book_bench_ok_one(2, 1, 3, 11);
    picture_book_bench_undo(1);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.number, 2);
    picture_book_bench_undo(2);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.number, 0);
}

static void t_an_unknown_or_repeated_undo_is_counted(ctest_t *test) {
    sets_ok_taken_back nobody = {.number = 1};
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    picture_book_bench_undo(0);
    picture_book_bench_undo(2);
    CHECK(test, picture_book_bench_fold(SETS_OK_TAKEN_BACK, &nobody, sizeof nobody));
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.undo_refused, 3);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.number, 1);
    CHECK_EQ_I64(test, picture_book_undo_state(picture_book_bench_book(), 1), PICTURE_BOOK_UNDO_OPEN);
    picture_book_bench_undo(1);
    picture_book_bench_undo(1);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.undo_refused, 4);
    CHECK_EQ_I64(test, picture_book_undo_state(picture_book_bench_book(), 1), PICTURE_BOOK_UNDO_DONE);
    CHECK_EQ_I64(test, picture_book_undo_state(picture_book_bench_book(), 0), PICTURE_BOOK_UNDO_UNKNOWN);
}

static void oks_fill_64_sets(void) {
    for (uint32_t set = 0; set < 64; set++) {
        oks_records[set] = picture_book_bench_record(set + 1, 9);
        for (uint8_t size = 1; size <= 8; size++) {
            picture_book_bench_bring(set + 1, size, set * 8 + size);
            picture_book_bench_name(&oks_records[set], size, set * 8 + size);
        }
    }
}

static uint32_t oks_places_with(uint32_t number) {
    uint32_t found = 0;
    for (uint32_t set = 0; set < 64; set++) {
        for (uint8_t size = 1; size <= 8; size++) found += picture_book_bench_place(set + 1, size)->given.number == number ? 1u : 0u;
    }
    return found;
}

static void t_one_ok_over_64_sets_is_taken_back_as_one(ctest_t *test) {
    picture_book_bench_open();
    oks_fill_64_sets();
    picture_book_bench_ok(1, oks_records, 64);
    CHECK_EQ_U64(test, oks_places_with(1), 512);
    CHECK_EQ_U64(test, picture_book_bench_book()->actions[1].set_count, 64);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.stale_sizes, 0);
    picture_book_bench_undo(1);
    CHECK_EQ_U64(test, oks_places_with(0), 512);
}

static void t_the_book_names_every_set_an_undo_would_change(ctest_t *test) {
    const picture_book_set *set = NULL;
    uint32_t seen = 0;
    picture_book_bench_open();
    oks_fill_64_sets();
    picture_book_bench_ok(1, oks_records, 9);
    picture_book_bench_ok(2, oks_records + 4, 1);
    const picture_book_book *book = picture_book_bench_book();
    while ((set = picture_book_undo_next(book, 1, set)) != NULL) {
        CHECK(test, set != picture_book_bench_set(5));
        seen++;
    }
    CHECK_EQ_U64(test, seen, 8);
    CHECK(test, picture_book_undo_next(book, 2, NULL) == picture_book_bench_set(5));
    CHECK(test, picture_book_undo_next(book, 2, picture_book_bench_set(5)) == NULL);
    CHECK(test, picture_book_undo_next(book, 3, NULL) == NULL);
    CHECK(test, picture_book_undo_next(book, 0, NULL) == NULL);
    picture_book_bench_undo(1);
    CHECK(test, picture_book_undo_next(book, 1, NULL) == NULL);
}

static void t_the_33rd_ok_pushes_out_the_oldest_action(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_bring(2, 3, 12);
    picture_book_bench_ok_one(1, 2, 3, 12);
    for (uint32_t number = 2; number <= 32; number++) picture_book_bench_ok_one(number, 1, 3, 11);
    CHECK_EQ_I64(test, picture_book_undo_state(picture_book_bench_book(), 1), PICTURE_BOOK_UNDO_OPEN);
    picture_book_bench_ok_one(33, 1, 3, 11);
    CHECK_EQ_I64(test, picture_book_undo_state(picture_book_bench_book(), 1), PICTURE_BOOK_UNDO_UNKNOWN);
    CHECK_EQ_I64(test, picture_book_undo_state(picture_book_bench_book(), 2), PICTURE_BOOK_UNDO_OPEN);
    picture_book_bench_undo(1);
    CHECK_EQ_U64(test, picture_book_bench_place(2, 3)->given.number, 1);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.undo_refused, 1);
}

static void t_the_last_number_has_no_next(ctest_t *test) {
    static picture_book_state full;
    memset(&full, 0, sizeof full);
    full.book.last_number = UINT32_MAX;
    picture_book_bench_open();
    picture_book_bench_load(&full);
    CHECK_EQ_U64(test, picture_book_next_number(picture_book_bench_book()), 0);
    picture_book_bench_ok_one(0, 1, 3, 11);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.malformed, 1);
}

static void t_may_ok_answers_yes_or_the_first_other_picture_or_the_facts(ctest_t *test) {
    uint8_t facts[32];
    uint8_t other[32];
    sets_ok_record record = picture_book_bench_record(1, 9);
    picture_book_bench_hash(9, facts);
    picture_book_bench_hash(8, other);
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_bring(1, 4, 12);
    const picture_book_set *set = picture_book_bench_set(1);
    CHECK_EQ_I64(test, picture_book_may_ok(set, &record, facts).verdict, PICTURE_BOOK_BAD_RECORD);
    picture_book_bench_name(&record, 3, 11);
    CHECK_EQ_I64(test, picture_book_may_ok(set, &record, facts).verdict, PICTURE_BOOK_MAY_OK);
    CHECK_EQ_I64(test, picture_book_may_ok(set, &record, other).verdict, PICTURE_BOOK_FACTS_CHANGED);
    picture_book_bench_name(&record, 4, 99);
    picture_book_bench_name(&record, 5, 99);
    CHECK_EQ_I64(test, picture_book_may_ok(set, &record, other).verdict, PICTURE_BOOK_OTHER_PICTURE);
    CHECK_EQ_U64(test, picture_book_may_ok(set, &record, facts).size, 4);
    CHECK_EQ_U64(test, picture_book_may_ok(NULL, &record, facts).size, 3);
}

CTEST_SUITE("picture_book_oks",
            {"an_ok_names_only_the_pictures_that_are_current", t_an_ok_names_only_the_pictures_that_are_current},
            {"a_zero_hash_never_matches_an_empty_place", t_a_zero_hash_never_matches_an_empty_place},
            {"taking_back_an_ok_brings_the_one_before", t_taking_back_an_ok_brings_the_one_before},
            {"an_ok_taken_back_under_a_newer_one_never_returns", t_an_ok_taken_back_under_a_newer_one_never_returns},
            {"an_unknown_or_repeated_undo_is_counted", t_an_unknown_or_repeated_undo_is_counted},
            {"one_ok_over_64_sets_is_taken_back_as_one", t_one_ok_over_64_sets_is_taken_back_as_one},
            {"the_book_names_every_set_an_undo_would_change", t_the_book_names_every_set_an_undo_would_change},
            {"the_33rd_ok_pushes_out_the_oldest_action", t_the_33rd_ok_pushes_out_the_oldest_action},
            {"the_last_number_has_no_next", t_the_last_number_has_no_next},
            {"may_ok_answers_yes_or_the_first_other_picture_or_the_facts", t_may_ok_answers_yes_or_the_first_other_picture_or_the_facts})
