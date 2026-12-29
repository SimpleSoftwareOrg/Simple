#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/scorebook/tests/scorebook_kit.h"

enum { MODEL = 1, BAD_FACTS = 8 };

static scorebook_rc try_one(uint64_t item, uint64_t price, uint32_t share_ppm) {
    scorebook_fact fact = scorebook_kit_fact(SCOREBOOK_TRIED, MODEL, item, 0);
    fact.price = price;
    fact.share_ppm = share_ppm;
    return scorebook_kit_note(&fact);
}

static void t_the_65th_piece_pushes_the_oldest_out(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_TRIED, MODEL, SCOREBOOK_PIECES + 1, 0));
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 1, 1), SCOREBOOK_NO_SUCH_PIECE);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 2, 1), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TRIED, MODEL, SCOREBOOK_PIECES + 2, 0), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 2, 1), SCOREBOOK_NO_SUCH_PIECE);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 3, 1), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_cell(MODEL)->count, SCOREBOOK_PIECES);
    CHECK(test, scorebook_kit_outside_untouched());
}

static void t_a_new_piece_keeps_nothing_of_the_old_one(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    try_one(1, 100, 5);
    (void)scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 1, 1);
    for (uint64_t item = 2; item <= SCOREBOOK_PIECES + 1; item++) try_one(item, 1, 1);
    CHECK_EQ_U64(test, scorebook_kit_cell(MODEL)->pieces[0].item, SCOREBOOK_PIECES + 1);
    CHECK_EQ_U64(test, scorebook_kit_cell(MODEL)->pieces[0].price, 1);
    CHECK_EQ_U64(test, scorebook_kit_cell(MODEL)->pieces[0].marks, 0);
}

static void t_tries_add_up(ctest_t *test) {
    scorebook_sums sums;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    for (uint32_t step = 0; step < 3; step++) CHECK_EQ_U64(test, try_one(1, 100 * (step + 1), 5 + step), SCOREBOOK_NOTED);
    sums = scorebook_sum(scorebook_kit_cell(MODEL), 0);
    CHECK_EQ_U64(test, sums.pieces, 1);
    CHECK_EQ_U64(test, sums.tries, 3);
    CHECK_EQ_U64(test, sums.price, 600);
    CHECK_EQ_U64(test, sums.share_ppm, 18);
    try_one(1, UINT64_MAX, UINT32_MAX);
    try_one(2, 7, 7);
    sums = scorebook_sum(scorebook_kit_cell(MODEL), 0);
    CHECK_EQ_U64(test, sums.price, UINT64_MAX);
    CHECK_EQ_U64(test, sums.share_ppm, UINT64_C(4294967302));
    CHECK_EQ_U64(test, sums.tries, 5);
    CHECK_EQ_U64(test, sums.pieces, 2);
}

static void t_only_the_first_check_counts(ctest_t *test) {
    scorebook_share share;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_TRIED, MODEL, 3, 0));
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_CHECK_RED, MODEL, 1, 1), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_CHECK_GREEN, MODEL, 1, 1), SCOREBOOK_NOTHING_NEW);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_CHECK_GREEN, MODEL, 2, 1), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_CHECK_RED, MODEL, 2, 1), SCOREBOOK_NOTHING_NEW);
    share = scorebook_kit_look(MODEL, SCOREBOOK_GREEN_AT_ONCE, 1);
    CHECK_EQ_U64(test, share.hits, 1);
    CHECK_EQ_U64(test, share.of, 2);
}

static scorebook_end end_on(uint32_t slot, int64_t day) {
    return scorebook_end_of(&scorebook_kit_cell(MODEL)->pieces[slot], scorebook_kit_day(day));
}

static void t_a_second_word_changes_no_time(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_TRIED, MODEL, 2, 0));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 2, 1));
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 1, 9), SCOREBOOK_NOTHING_NEW);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 2, 16), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 2, 3), SCOREBOOK_NOTHING_NEW);
    CHECK_EQ_U64(test, end_on(0, 16), SCOREBOOK_IS_ACCEPTED);
    CHECK_EQ_U64(test, end_on(1, 16), SCOREBOOK_IS_ACCEPTED);
}

static void t_a_piece_ends_once(ctest_t *test) {
    scorebook_share share;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_TRIED, MODEL, 2, 0));
    (void)scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 1, 1);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_GIVEN_UP, MODEL, 1, 5), SCOREBOOK_NOTHING_NEW);
    (void)scorebook_kit_tell(SCOREBOOK_GIVEN_UP, MODEL, 2, 1);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL, 2, 5), SCOREBOOK_NOTHING_NEW);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 2, 6), SCOREBOOK_NOT_LANDED);
    CHECK_EQ_U64(test, end_on(0, 16), SCOREBOOK_IS_ACCEPTED);
    CHECK_EQ_U64(test, end_on(1, 16), SCOREBOOK_IS_NOT_ACCEPTED);
    share = scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 16);
    CHECK_EQ_U64(test, share.hits, 1);
    CHECK_EQ_U64(test, share.of, 2);
}

static void t_taken_back_needs_a_landing(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    (void)scorebook_kit_tell(SCOREBOOK_TRIED, MODEL, 1, 0);
    scorebook_kit_keep();
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 1, 1), SCOREBOOK_NOT_LANDED);
    CHECK(test, scorebook_kit_same());
}

static void t_bad_facts_change_nothing(ctest_t *test) {
    static scorebook_fact bad[BAD_FACTS];
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    (void)scorebook_kit_tell(SCOREBOOK_TRIED, MODEL, 1, 0);
    scorebook_kit_keep();
    for (uint32_t index = 0; index < BAD_FACTS; index++) bad[index] = scorebook_kit_fact(SCOREBOOK_TRIED, MODEL, 1, 1);
    bad[0].key.job = 0;
    bad[1].item = 0;
    bad[2].at_us = -1;
    bad[3].what = 0;
    bad[3].item = 2;
    bad[4].what = SCOREBOOK_READ + 1;
    bad[4].item = 2;
    bad[5].findings = SCOREBOOK_FINDINGS_MOST + 1;
    bad[6].missed = SCOREBOOK_FINDINGS_MOST + 1;
    bad[7].findings = 2;
    bad[7].right = 3;
    for (uint32_t index = 0; index < BAD_FACTS; index++) CHECK_EQ_U64(test, scorebook_kit_note(&bad[index]), SCOREBOOK_BAD_FACT);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_LANDED, MODEL + 1, 1, 1), SCOREBOOK_NO_SUCH_PIECE);
    CHECK(test, scorebook_kit_same());
}

static void t_the_largest_figures_are_good(ctest_t *test) {
    scorebook_fact fact = scorebook_kit_fact(SCOREBOOK_READ, MODEL, 1, 0);
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    (void)scorebook_kit_tell(SCOREBOOK_TRIED, MODEL, 1, 0);
    fact.findings = SCOREBOOK_FINDINGS_MOST;
    fact.right = SCOREBOOK_FINDINGS_MOST;
    fact.missed = SCOREBOOK_FINDINGS_MOST;
    CHECK_EQ_U64(test, scorebook_kit_note(&fact), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_look(MODEL, SCOREBOOK_FAULTS_NAMED, 0).of, 2 * SCOREBOOK_FINDINGS_MOST);
}

static void t_a_fifth_model_has_no_room(ctest_t *test) {
    scorebook_key nobody = {0};
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_find(scorebook_kit_at(0), SCOREBOOK_KIT_CELLS, &nobody) == NULL);
    for (uint32_t model = 1; model <= SCOREBOOK_KIT_CELLS; model++) (void)scorebook_kit_tell(SCOREBOOK_TRIED, model, 1, 0);
    scorebook_kit_keep();
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TRIED, SCOREBOOK_KIT_CELLS + 1, 1, 0), SCOREBOOK_NO_ROOM);
    CHECK(test, scorebook_kit_same());
    CHECK(test, scorebook_kit_cell(SCOREBOOK_KIT_CELLS + 1) == NULL);
    CHECK(test, scorebook_kit_cell(SCOREBOOK_KIT_CELLS) == scorebook_kit_at(SCOREBOOK_KIT_CELLS - 1));
    scorebook_kit_begin(0);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TRIED, MODEL, 1, 0), SCOREBOOK_NO_ROOM);
    CHECK(test, scorebook_kit_outside_untouched());
}

static void t_job_class_and_model_each_make_a_cell(ctest_t *test) {
    scorebook_fact fact = scorebook_kit_fact(SCOREBOOK_TRIED, MODEL, 1, 0);
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    (void)scorebook_kit_note(&fact);
    fact.key.model++;
    (void)scorebook_kit_note(&fact);
    fact.key = scorebook_kit_key(MODEL);
    fact.key.work_class++;
    (void)scorebook_kit_note(&fact);
    fact.key = scorebook_kit_key(MODEL);
    fact.key.job++;
    (void)scorebook_kit_note(&fact);
    for (uint32_t place = 0; place < SCOREBOOK_KIT_CELLS; place++) CHECK_EQ_U64(test, scorebook_kit_at(place)->count, 1);
}

CTEST_SUITE("scorebook_note",
            {"the_65th_piece_pushes_the_oldest_out", t_the_65th_piece_pushes_the_oldest_out},
            {"a_new_piece_keeps_nothing_of_the_old_one", t_a_new_piece_keeps_nothing_of_the_old_one},
            {"tries_add_up", t_tries_add_up},
            {"only_the_first_check_counts", t_only_the_first_check_counts},
            {"a_second_word_changes_no_time", t_a_second_word_changes_no_time},
            {"a_piece_ends_once", t_a_piece_ends_once},
            {"taken_back_needs_a_landing", t_taken_back_needs_a_landing},
            {"bad_facts_change_nothing", t_bad_facts_change_nothing},
            {"the_largest_figures_are_good", t_the_largest_figures_are_good},
            {"a_fifth_model_has_no_room", t_a_fifth_model_has_no_room},
            {"job_class_and_model_each_make_a_cell", t_job_class_and_model_each_make_a_cell})
