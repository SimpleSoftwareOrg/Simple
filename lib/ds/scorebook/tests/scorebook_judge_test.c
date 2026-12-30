#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/scorebook/tests/scorebook_kit.h"

enum { MODEL = 1, YOUNG_FAILURES = 30 };

static void check_share(ctest_t *test, scorebook_share seen, uint32_t hits, uint32_t of) {
    CHECK(test, seen.enough);
    CHECK_EQ_U64(test, seen.pieces, of);
    CHECK_EQ_U64(test, seen.hits, hits);
    CHECK_EQ_U64(test, seen.of, of);
}

static void check_shown(ctest_t *test, scorebook_share seen, uint32_t share_ppm, scorebook_range range) {
    CHECK_EQ_U64(test, seen.share_ppm, share_ppm);
    CHECK_EQ_U64(test, seen.range.low_ppm, range.low_ppm);
    CHECK_EQ_U64(test, seen.range.high_ppm, range.high_ppm);
}

static void check_nothing(ctest_t *test, scorebook_share seen) {
    CHECK(test, !seen.enough);
    CHECK_EQ_U64(test, seen.pieces, 0);
    CHECK_EQ_U64(test, seen.hits, 0);
    CHECK_EQ_U64(test, seen.of, 0);
    check_shown(test, seen, 0, (scorebook_range){0, 0});
}

static void t_accepted_is_not_first_check_green(ctest_t *test) {
    scorebook_share share;
    scorebook_sums sums;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(MODEL, 40, 40));
    share = scorebook_kit_look(MODEL, SCOREBOOK_GREEN_AT_ONCE, 30);
    check_share(test, share, 40, 40);
    check_shown(test, share, 1000000, (scorebook_range){912375, 1000000});
    check_nothing(test, scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 30));
    sums = scorebook_sum(scorebook_kit_cell(MODEL), scorebook_kit_day(30));
    CHECK_EQ_U64(test, sums.open, 40);
    CHECK_EQ_U64(test, sums.accepted, 0);
}

static void t_landed_work_is_accepted_after_its_trial(ctest_t *test) {
    scorebook_share share;
    scorebook_sums sums;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(MODEL, 40, 40));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 30, 1));
    check_nothing(test, scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 2));
    share = scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 30);
    check_share(test, share, 30, 30);
    check_shown(test, share, 1000000, (scorebook_range){886482, 1000000});
    sums = scorebook_sum(scorebook_kit_cell(MODEL), scorebook_kit_day(30));
    CHECK_EQ_U64(test, sums.pieces, 40);
    CHECK_EQ_U64(test, sums.open, 10);
    CHECK_EQ_U64(test, sums.accepted, 30);
}

static void t_taken_back_on_day_13_and_on_day_15(ctest_t *test) {
    scorebook_share share;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(MODEL, 30, 30));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 30, 0));
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 1, 13), SCOREBOOK_NOTED);
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 2, 15), SCOREBOOK_NOTED);
    share = scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 16);
    check_share(test, share, 29, 30);
    check_shown(test, share, 966666, (scorebook_range){833295, 994089});
    CHECK_EQ_U64(test, scorebook_kit_tell(SCOREBOOK_TAKEN_BACK, MODEL, 3, 14), SCOREBOOK_NOTED);
    share = scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 16);
    check_share(test, share, 28, 30);
    check_shown(test, share, 933333, (scorebook_range){786765, 981520});
}

static void t_the_trial_ends_after_14_days(ctest_t *test) {
    scorebook_piece piece = {.item = 1, .ended_us = 5, .marks = SCOREBOOK_MARK_LANDED};
    CHECK_EQ_U64(test, scorebook_end_of(&piece, 4), SCOREBOOK_IS_OPEN);
    CHECK_EQ_U64(test, scorebook_end_of(&piece, INT64_C(1209600000005)), SCOREBOOK_IS_OPEN);
    CHECK_EQ_U64(test, scorebook_end_of(&piece, INT64_C(1209600000006)), SCOREBOOK_IS_ACCEPTED);
}

static void t_given_up_work_counts_as_not_accepted(ctest_t *test) {
    scorebook_share share;
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(MODEL, 30, 30));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 15, 0));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_GIVEN_UP, MODEL, 30, 0));
    share = scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 20);
    check_share(test, share, 15, 30);
    check_shown(test, share, 500000, (scorebook_range){331540, 668460});
}

static void check_young(ctest_t *test) {
    scorebook_share share;
    check_nothing(test, scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 10));
    check_nothing(test, scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 15));
    share = scorebook_kit_look(MODEL, SCOREBOOK_ACCEPTED, 16);
    check_share(test, share, 34, 64);
    check_shown(test, share, 531250, (scorebook_range){410719, 648242});
}

static void t_a_young_failure_waits_like_a_young_success(ctest_t *test) {
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(MODEL, 64, 64));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_GIVEN_UP, MODEL, YOUNG_FAILURES, 1));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 64, 1));
    CHECK_EQ_U64(test, scorebook_end_of(&scorebook_kit_cell(MODEL)->pieces[0], scorebook_kit_day(1)), SCOREBOOK_IS_NOT_ACCEPTED);
    check_young(test);
    scorebook_kit_begin(SCOREBOOK_KIT_CELLS);
    CHECK(test, scorebook_kit_fill(MODEL, 64, 64));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_LANDED, MODEL, 64, 1));
    CHECK(test, scorebook_kit_tell_all(SCOREBOOK_TAKEN_BACK, MODEL, YOUNG_FAILURES, 2));
    CHECK_EQ_U64(test, scorebook_end_of(&scorebook_kit_cell(MODEL)->pieces[0], scorebook_kit_day(2)), SCOREBOOK_IS_NOT_ACCEPTED);
    check_young(test);
}

CTEST_SUITE("scorebook_judge",
            {"accepted_is_not_first_check_green", t_accepted_is_not_first_check_green},
            {"landed_work_is_accepted_after_its_trial", t_landed_work_is_accepted_after_its_trial},
            {"taken_back_on_day_13_and_on_day_15", t_taken_back_on_day_13_and_on_day_15},
            {"the_trial_ends_after_14_days", t_the_trial_ends_after_14_days},
            {"given_up_work_counts_as_not_accepted", t_given_up_work_counts_as_not_accepted},
            {"a_young_failure_waits_like_a_young_success", t_a_young_failure_waits_like_a_young_success})
