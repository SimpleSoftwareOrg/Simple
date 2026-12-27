#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 5, MANY = 6 };

static const intake_change *row_of(uint32_t change) {
    return intake_find(intake_kit_book(), change);
}

static bool not_known(uint32_t change) {
    intake_kit_fit trial = intake_kit_trial(change);
    trial.result = LANDING_FITTED_NOT_KNOWN;
    return intake_kit_fitted(&trial);
}

static void t_before_latest_is_known(ctest_t *test) {
    CHECK(test, intake_kit_open_empty());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    CHECK(test, intake_kit_count(INTAKE_BIND_FIT_WANTED) == 0 && intake_kit_quiet());
    CHECK(test, intake_kit_moves(1) && !intake_kit_quiet());
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    CHECK(test, row_of(change)->trial.wanted_on == 1 && intake_kit_quiet());
}

static void t_a_trial_without_an_end(ctest_t *test) {
    static const uint32_t waits[] = {10, 20, 40, 80, 160, 320, 600, 600};
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    for (uint32_t index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        CHECK(test, not_known(change) && !intake_kit_quiet());
        CHECK_EQ_U64(test, intake_kit_tick(waits[index] - 1), EVTEST_OK);
        CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 0);
        CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
        CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    }
    CHECK(test, intake_kit_fits(change) && row_of(change)->trial.failures == 0 && intake_kit_quiet());
}

static void t_a_trial_that_never_answers(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    intake_kit_fit lost = intake_kit_trial(change);
    CHECK(test, intake_kit_book()->wake_s != 0);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_TRIAL_MOST_S - 1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 0);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    CHECK(test, intake_kit_fitted(&lost) && row_of(change)->trial.result == 0);
    CHECK(test, intake_kit_fits(change) && row_of(change)->trial.result == LANDING_FITTED_FITS);
}

static void t_the_same_number_again(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    intake_kit_fit old = intake_kit_trial(change);
    CHECK(test, intake_kit_fits(change) && intake_kit_moves_to(1, WORD));
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, row_of(change)->seat, 0);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    CHECK(test, intake_kit_fitted(&old) && row_of(change)->seat == 0);
    CHECK(test, intake_kit_fits(change) && row_of(change)->seat == 1);
}

static void t_an_answer_for_an_old_latest(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    intake_kit_fit old = intake_kit_trial(change);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK(test, intake_kit_moves(2) && intake_kit_fitted(&old));
    CHECK_EQ_U64(test, row_of(change)->seat, 0);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, row_of(change)->trial.wanted_on, 2);
    CHECK(test, intake_kit_fitted(&old) && row_of(change)->seat == 0);
    CHECK(test, intake_kit_fits(change) && row_of(change)->seat == 1);
}

static void t_an_old_answer_without_a_word(ctest_t *test) {
    uint32_t first = 0;
    uint32_t last = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first));
    for (uint32_t index = 1; index <= MANY; index++) last = intake_kit_push(WORD + index, WORD + index).change;
    intake_kit_fit old = intake_kit_trial(last);
    old.result = LANDING_FITTED_NOT_KNOWN;
    CHECK(test, intake_kit_opens(&first, 1) && intake_kit_lands() && row_of(last)->trial.wanted_on == 1);
    CHECK(test, intake_kit_fitted(&old) && row_of(last)->trial.failures == 0);
}

static void t_an_old_trial_does_not_count(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    CHECK(test, intake_kit_fits(change) && intake_kit_moves(2));
    CHECK(test, intake_kit_quiet());
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK(test, row_of(change)->seat == 0 && !intake_kit_quiet());
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK(test, intake_kit_fits(change) && row_of(change)->seat == 1);
}

static void t_four_at_a_time(ctest_t *test) {
    CHECK(test, intake_kit_open_empty());
    for (uint32_t word = 1; word <= MANY; word++) CHECK_EQ_U64(test, intake_kit_push(word, word).change, word);
    CHECK(test, intake_kit_moves(1));
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 4);
    CHECK_EQ_U64(test, intake_kit_start(), EVTEST_OK);
    CHECK(test, !intake_kit_quiet());
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 2);
    CHECK(test, intake_kit_quiet() && intake_kit_folds_again());
}

CTEST_SUITE("intake_clock", {"changes_wait_until_latest_is_known", t_before_latest_is_known},
            {"a_trial_that_ended_without_an_answer_comes_again_later", t_a_trial_without_an_end},
            {"a_trial_that_never_answers_is_asked_again", t_a_trial_that_never_answers},
            {"another_commit_with_the_same_number_needs_a_new_trial", t_the_same_number_again},
            {"an_answer_for_an_old_latest_gives_no_place", t_an_answer_for_an_old_latest},
            {"an_old_answer_without_a_word_is_no_failure", t_an_old_answer_without_a_word},
            {"a_yes_after_latest_moved_asks_for_a_new_trial", t_an_old_trial_does_not_count},
            {"four_trials_at_a_time_and_a_start_forgets_none", t_four_at_a_time})
