#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

static picture_book_asked looks_asked(uint32_t facts, uint32_t inputs) {
    picture_book_asked asked = {.making = 0};
    picture_book_bench_hash(facts, asked.facts);
    if (inputs != 0) picture_book_bench_hash(inputs, asked.inputs);
    return asked;
}

static picture_book_look looks_now(uint32_t facts) {
    picture_book_asked asked = looks_asked(facts, 0);
    return picture_book_picture_state(picture_book_bench_place(1, 3), false, &asked);
}

static void t_the_story_of_one_picture(ctest_t *test) {
    picture_book_bench_open();
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_NONE);
    picture_book_bench_bring(1, 3, 11);
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_NEW);
    picture_book_bench_ok_one(1, 1, 3, 11);
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_OK);
    CHECK_EQ_I64(test, looks_now(2), PICTURE_BOOK_CHANGED);
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_OK);
    picture_book_bench_bring(1, 3, 12);
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_NEW);
    CHECK_EQ_I64(test, looks_now(2), PICTURE_BOOK_NEW);
    picture_book_bench_ok_one(2, 1, 3, 12);
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_OK);
    picture_book_bench_undo(2);
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.number, 1);
    CHECK_EQ_I64(test, looks_now(1), PICTURE_BOOK_NEW);
}

static sets_attached looks_made(uint32_t seed, uint32_t inputs) {
    sets_attached made = picture_book_bench_own(1, 3, seed);
    made.source = SETS_SOURCE_MADE;
    made.person = 0;
    picture_book_bench_hash(inputs, made.inputs);
    return made;
}

static void t_a_made_picture_changes_with_its_inputs(ctest_t *test) {
    sets_attached made = looks_made(11, 50);
    picture_book_asked same = looks_asked(1, 50);
    picture_book_asked other = looks_asked(1, 51);
    picture_book_asked none = looks_asked(1, 0);
    picture_book_bench_open();
    picture_book_bench_attached(&made);
    const picture_book_place *place = picture_book_bench_place(1, 3);
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &same), PICTURE_BOOK_NEW);
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &other), PICTURE_BOOK_CHANGED);
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &none), PICTURE_BOOK_NEW);
    picture_book_bench_ok_one(1, 1, 3, 11);
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &same), PICTURE_BOOK_OK);
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &other), PICTURE_BOOK_CHANGED);
}

static void t_an_own_file_is_not_changed_by_wanted_inputs(ctest_t *test) {
    picture_book_asked wanted = looks_asked(1, 51);
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    CHECK_EQ_I64(test, picture_book_picture_state(picture_book_bench_place(1, 3), false, &wanted), PICTURE_BOOK_NEW);
    picture_book_bench_ok_one(1, 1, 3, 11);
    CHECK_EQ_I64(test, picture_book_picture_state(picture_book_bench_place(1, 3), false, &wanted), PICTURE_BOOK_OK);
}

static void t_the_first_state_that_holds_wins(ctest_t *test) {
    picture_book_asked asked = looks_asked(2, 0);
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    const picture_book_place *place = picture_book_bench_place(1, 3);
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &asked), PICTURE_BOOK_CHANGED);
    CHECK_EQ_I64(test, picture_book_picture_state(place, true, &asked), PICTURE_BOOK_PROBLEM);
    CHECK_EQ_I64(test, picture_book_picture_state(NULL, true, &asked), PICTURE_BOOK_PROBLEM);
    CHECK_EQ_I64(test, picture_book_picture_state(NULL, false, &asked), PICTURE_BOOK_NONE);
    asked.problem = 3;
    CHECK_EQ_I64(test, picture_book_picture_state(place, false, &asked), PICTURE_BOOK_PROBLEM);
    CHECK_EQ_I64(test, picture_book_picture_state(NULL, false, &asked), PICTURE_BOOK_PROBLEM);
    asked.making = 1;
    CHECK_EQ_I64(test, picture_book_picture_state(place, true, &asked), PICTURE_BOOK_MAKING);
}

static void t_a_set_shows_its_worst_picture(ctest_t *test) {
    static const uint8_t sizes[] = {3, 4, 5};
    picture_book_asked asked[3] = {looks_asked(1, 0), looks_asked(1, 0), looks_asked(1, 0)};
    picture_book_wanted wanted = {.sizes = sizes, .asked = asked, .count = 2};
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_bring(1, 4, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    const picture_book_set *set = picture_book_bench_set(1);
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_NEW);
    asked[0].making = 1;
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_NEW);
    picture_book_bench_ok_one(2, 1, 4, 11);
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_MAKING);
    asked[0] = looks_asked(2, 0);
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_CHANGED);
    wanted.count = 3;
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_NONE);
    picture_book_bench_note(1, "again");
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_PROBLEM);
}

static void t_a_waived_size_counts_as_nothing(ctest_t *test) {
    static const uint8_t sizes[] = {3, 5};
    picture_book_asked asked[2] = {looks_asked(1, 0), looks_asked(1, 0)};
    picture_book_wanted wanted = {.sizes = sizes, .asked = asked, .count = 2};
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    const picture_book_set *set = picture_book_bench_set(1);
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_NONE);
    picture_book_bench_waive(1, 5, 1);
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_OK);
    picture_book_bench_waive(1, 3, 1);
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_NONE);
    wanted.count = 0;
    CHECK_EQ_I64(test, picture_book_set_state(set, &wanted), PICTURE_BOOK_NONE);
    wanted.count = 2;
    CHECK_EQ_I64(test, picture_book_set_state(NULL, &wanted), PICTURE_BOOK_NONE);
}

static bool looks_knows(uint32_t seed) {
    uint8_t hash[32];
    picture_book_bench_hash(seed, hash);
    return picture_book_knows(picture_book_bench_book(), hash);
}

static bool looks_wants(uint32_t seed, int64_t now_us) {
    uint8_t hash[32];
    picture_book_bench_hash(seed, hash);
    return picture_book_wants(picture_book_bench_book(), hash, now_us);
}

static void looks_check_file(ctest_t *test, uint32_t seed, bool known) {
    CHECK_EQ_U64(test, looks_knows(seed), known);
    CHECK_EQ_U64(test, looks_knows(seed + 100000), known);
}

static void looks_check_wanted(ctest_t *test, uint32_t seed, int64_t now_us, bool wanted) {
    CHECK_EQ_U64(test, looks_wants(seed, now_us), wanted);
    CHECK_EQ_U64(test, looks_wants(seed + 100000, now_us), wanted);
}

static void t_the_book_knows_its_files_and_wants_earlier_ones_for_90_days(ctest_t *test) {
    int64_t left_us = INT64_C(200) * 86400 * 1000000;
    int64_t last_us = left_us + INT64_C(90) * 86400 * 1000000;
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    looks_check_file(test, 11, true);
    looks_check_file(test, 12, false);
    picture_book_bench_time(left_us);
    picture_book_bench_bring(1, 3, 12);
    looks_check_file(test, 11, true);
    looks_check_file(test, 12, true);
    looks_check_wanted(test, 11, last_us - 1, true);
    looks_check_wanted(test, 11, last_us, false);
    looks_check_wanted(test, 12, INT64_MAX, true);
    picture_book_bench_bring(1, 3, 13);
    looks_check_file(test, 11, false);
}

static void t_a_zero_hash_is_never_known_or_wanted(ctest_t *test) {
    static const uint8_t zero[32] = {0};
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    CHECK(test, !picture_book_knows(picture_book_bench_book(), zero));
    CHECK(test, !picture_book_wants(picture_book_bench_book(), zero, 0));
}

static void t_a_picture_with_a_standing_ok_is_wanted_for_good(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    picture_book_bench_bring(1, 3, 12);
    picture_book_bench_bring(1, 3, 13);
    CHECK(test, looks_knows(11) && looks_wants(11, INT64_MAX));
    picture_book_bench_ok_one(2, 1, 3, 13);
    CHECK(test, looks_wants(11, INT64_MAX));
    picture_book_bench_undo(1);
    CHECK(test, !looks_knows(11));
}

CTEST_SUITE("picture_book_looks",
            {"the_story_of_one_picture", t_the_story_of_one_picture},
            {"a_made_picture_changes_with_its_inputs", t_a_made_picture_changes_with_its_inputs},
            {"an_own_file_is_not_changed_by_wanted_inputs", t_an_own_file_is_not_changed_by_wanted_inputs},
            {"the_first_state_that_holds_wins", t_the_first_state_that_holds_wins},
            {"a_set_shows_its_worst_picture", t_a_set_shows_its_worst_picture},
            {"a_waived_size_counts_as_nothing", t_a_waived_size_counts_as_nothing},
            {"the_book_knows_its_files_and_wants_earlier_ones_for_90_days", t_the_book_knows_its_files_and_wants_earlier_ones_for_90_days},
            {"a_zero_hash_is_never_known_or_wanted", t_a_zero_hash_is_never_known_or_wanted},
            {"a_picture_with_a_standing_ok_is_wanted_for_good", t_a_picture_with_a_standing_ok_is_wanted_for_good})
