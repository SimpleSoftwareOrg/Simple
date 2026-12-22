#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

static bool folds_hash_is(const uint8_t *hash, uint32_t seed) {
    uint8_t wanted[SETS_HASH_BYTES];
    picture_book_bench_hash(seed, wanted);
    return memcmp(hash, wanted, sizeof wanted) == 0;
}

static void t_a_picture_becomes_current_and_the_old_one_earlier(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    const picture_book_place *place = picture_book_bench_place(1, 3);
    CHECK(test, place != NULL && folds_hash_is(place->current.hash, 11) && place->earlier.bytes == 0);
    CHECK_EQ_U64(test, place->current.person, 7);
    CHECK_EQ_U64(test, place->current.source, 1);
    CHECK_EQ_I64(test, place->current.time_us, INT64_C(100) * 86400 * 1000000);
    picture_book_bench_day(101);
    picture_book_bench_bring(1, 3, 12);
    CHECK(test, folds_hash_is(place->current.hash, 12) && folds_hash_is(place->current.small, 100012));
    CHECK(test, folds_hash_is(place->earlier.hash, 11) && folds_hash_is(place->earlier.small, 100011));
    CHECK_EQ_U64(test, place->earlier.bytes, 1011);
    CHECK_EQ_I64(test, place->earlier.left_us, INT64_C(101) * 86400 * 1000000);
}

static void t_the_same_file_again_keeps_the_earlier_one_the_ok_and_the_note(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_bring(1, 3, 12);
    picture_book_bench_ok_one(1, 1, 3, 12);
    picture_book_bench_note(1, "brighter");
    picture_book_bench_day(105);
    sets_attached again = picture_book_bench_own(1, 3, 12);
    again.person = 9;
    picture_book_bench_hash(777, again.small);
    picture_book_bench_attached(&again);
    const picture_book_place *place = picture_book_bench_place(1, 3);
    CHECK_EQ_U64(test, place->current.person, 9);
    CHECK_EQ_I64(test, place->current.time_us, INT64_C(105) * 86400 * 1000000);
    CHECK(test, folds_hash_is(place->current.small, 777));
    CHECK(test, folds_hash_is(place->earlier.hash, 11));
    CHECK_EQ_U64(test, place->given.number, 1);
    CHECK_EQ_U64(test, picture_book_bench_set(1)->note, 1);
}

static void t_a_new_file_clears_the_note_of_the_set(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_note(1, "brighter");
    const picture_book_note *note = picture_book_note_of(picture_book_bench_book(), picture_book_bench_set(1));
    CHECK(test, note != NULL && note->text_bytes == 8 && memcmp(note->text, "brighter", 8) == 0);
    CHECK_EQ_U64(test, note->person, 7);
    picture_book_bench_bring(1, 4, 12);
    CHECK(test, picture_book_note_of(picture_book_bench_book(), picture_book_bench_set(1)) == NULL);
    CHECK_EQ_U64(test, picture_book_bench_book()->notes[0].held, 0);
}

static void t_a_note_is_replaced_and_taken_back(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_note(1, "first");
    picture_book_bench_note(1, "other words");
    const picture_book_note *note = picture_book_note_of(picture_book_bench_book(), picture_book_bench_set(1));
    CHECK(test, note != NULL && note->text_bytes == 11 && memcmp(note->text, "other words", 11) == 0);
    CHECK_EQ_U64(test, picture_book_bench_book()->notes[1].held, 0);
    picture_book_bench_note(1, "");
    CHECK(test, picture_book_bench_set(1) == NULL);
    picture_book_bench_note(2, "");
    CHECK(test, picture_book_bench_set(2) == NULL);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.malformed, 0);
}

static void t_a_size_is_waived_and_wanted_again(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_waive(1, 5, 1);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 5)->waived, 1);
    picture_book_bench_waive(1, 5, 0);
    CHECK(test, picture_book_bench_set(1) == NULL);
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_waive(1, 3, 1);
    picture_book_bench_waive(1, 3, 0);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->waived, 0);
    CHECK(test, folds_hash_is(picture_book_bench_place(1, 3)->current.hash, 11));
}

static void t_a_ninth_size_of_a_set_is_counted(ctest_t *test) {
    picture_book_bench_open();
    for (uint8_t size = 1; size <= 8; size++) picture_book_bench_bring(1, size, size);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.places_refused, 0);
    picture_book_bench_bring(1, 9, 9);
    picture_book_bench_waive(1, 10, 1);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.places_refused, 2);
    CHECK(test, picture_book_bench_place(1, 9) == NULL && picture_book_bench_place(1, 10) == NULL);
    CHECK(test, folds_hash_is(picture_book_bench_place(1, 8)->current.hash, 8));
}

static void t_a_week_and_a_month_of_one_day_are_two_sets(ctest_t *test) {
    sets_span span = {.first_day = 20819, .brand = 2};
    sets_attached week = picture_book_bench_own(1, 3, 21);
    week.subject_kind = 2;
    CHECK(test, sets_subject_build(2, &span, week.subject));
    sets_attached month = week;
    month.subject_kind = 3;
    picture_book_bench_hash(22, month.hash);
    picture_book_bench_open();
    picture_book_bench_attached(&week);
    picture_book_bench_attached(&month);
    const picture_book_set *first = picture_book_find(picture_book_bench_book(), 2, week.subject);
    const picture_book_set *second = picture_book_find(picture_book_bench_book(), 3, month.subject);
    CHECK(test, first != NULL && second != NULL && first != second);
    CHECK(test, folds_hash_is(first->places[0].current.hash, 21) && folds_hash_is(second->places[0].current.hash, 22));
    CHECK(test, picture_book_find(picture_book_bench_book(), 1, week.subject) == NULL);
    CHECK(test, picture_book_find(picture_book_bench_book(), 0, week.subject) == NULL);
}

static void folds_day_of_work(uint32_t step) {
    uint32_t night = step % 37 + 1;
    uint8_t size = (step % 10 + 1) & UINT8_MAX;
    picture_book_bench_day(100 + (int64_t)step);
    picture_book_bench_event(night, 100 + step % 90);
    picture_book_bench_bring(night, size, step % 5 + 1);
    picture_book_bench_ok_one(picture_book_next_number(picture_book_bench_book()), night, size, step % 5 + 1);
    if (step % 3 == 0) picture_book_bench_undo(step);
    if (step % 7 == 0) picture_book_bench_note(night, "again");
    picture_book_bench_waive(night + 1, size, step % 2);
}

static void t_a_snapshot_and_the_start_give_the_same_bytes(ctest_t *test) {
    static picture_book_state whole;
    static picture_book_state half;
    picture_book_bench_open();
    for (uint32_t step = 0; step < 400; step++) {
        if (step == 200) memcpy(&half, picture_book_bench_state(), sizeof half);
        folds_day_of_work(step);
    }
    memcpy(&whole, picture_book_bench_state(), sizeof whole);
    picture_book_bench_open();
    picture_book_bench_load(&half);
    for (uint32_t step = 200; step < 400; step++) folds_day_of_work(step);
    CHECK(test, memcmp(&whole, picture_book_bench_state(), sizeof whole) == 0);
    picture_book_bench_open();
    for (uint32_t step = 0; step < 400; step++) folds_day_of_work(step);
    CHECK(test, memcmp(&whole, picture_book_bench_state(), sizeof whole) == 0);
    CHECK_EQ_U64(test, whole.book.last_number, 400);
}

CTEST_SUITE("picture_book_folds",
            {"a_picture_becomes_current_and_the_old_one_earlier", t_a_picture_becomes_current_and_the_old_one_earlier},
            {"the_same_file_again_keeps_the_earlier_one_the_ok_and_the_note", t_the_same_file_again_keeps_the_earlier_one_the_ok_and_the_note},
            {"a_new_file_clears_the_note_of_the_set", t_a_new_file_clears_the_note_of_the_set},
            {"a_note_is_replaced_and_taken_back", t_a_note_is_replaced_and_taken_back},
            {"a_size_is_waived_and_wanted_again", t_a_size_is_waived_and_wanted_again},
            {"a_ninth_size_of_a_set_is_counted", t_a_ninth_size_of_a_set_is_counted},
            {"a_week_and_a_month_of_one_day_are_two_sets", t_a_week_and_a_month_of_one_day_are_two_sets},
            {"a_snapshot_and_the_start_give_the_same_bytes", t_a_snapshot_and_the_start_give_the_same_bytes})
