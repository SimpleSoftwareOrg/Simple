#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 5, OTHER_OWNER = 9 };

static uint32_t guarded(ctest_t *test, uint8_t protected) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    intake_kit_fit trial = intake_kit_trial(change);
    trial.protected = protected;
    CHECK(test, intake_kit_fitted(&trial));
    return change;
}

static const intake_change *row_of(uint32_t change) {
    return intake_find(intake_kit_book(), change);
}

static uint8_t held_now(ctest_t *test) {
    landing_held held;
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_HELD), 1);
    CHECK(test, intake_kit_out(INTAKE_BIND_HELD, 0, &held, sizeof held));
    CHECK(test, held.project == 1 && held.version == 1 && held.behind == 0);
    return held.why;
}

static landing_answered second_yes(uint32_t change) {
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_OTHER_READER);
    return intake_kit_agree(&event);
}

static void t_two_readers(ctest_t *test) {
    uint32_t change = guarded(test, LANDING_GUARD_TWO_READERS);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_TWO_READERS);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK(test, row_of(change)->seat == 0 && intake_kit_count(INTAKE_BIND_HELD) == 0);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN_ALREADY);
    CHECK_EQ_U64(test, second_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NOT);
    CHECK(test, row_of(change)->seat == 1 && row_of(change)->held_why == LANDING_HELD_NOT);
    CHECK(test, intake_kit_folds_again());
}

static void t_an_owner(ctest_t *test) {
    static const uint8_t guards[] = {LANDING_GUARD_OWNER, LANDING_GUARD_NOT_KNOWN};
    for (uint32_t index = 0; index < 2; index++) {
        uint32_t change = guarded(test, guards[index]);
        landing_joined joined;
        CHECK_EQ_U64(test, held_now(test), LANDING_HELD_OWNER);
        CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
        CHECK_EQ_U64(test, second_yes(change).result, LANDING_RESULT_TAKEN);
        CHECK_EQ_U64(test, row_of(change)->seat, 0);
        CHECK_EQ_U64(test, intake_kit_owner_yes(change, INTAKE_KIT_OWNER).result, LANDING_RESULT_TAKEN);
        CHECK(test, intake_kit_out(INTAKE_BIND_JOINED, 0, &joined, sizeof joined));
        CHECK_EQ_U64(test, joined.alone, guards[index] == LANDING_GUARD_NOT_KNOWN);
        CHECK_EQ_U64(test, intake_kit_owner_yes(change, OTHER_OWNER).result, LANDING_RESULT_TAKEN_ALREADY);
    }
}

static void t_an_owner_alone(ctest_t *test) {
    uint32_t change = guarded(test, LANDING_GUARD_OWNER);
    CHECK_EQ_U64(test, intake_kit_owner_yes(change, INTAKE_KIT_OWNER).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_TWO_READERS);
    CHECK_EQ_U64(test, row_of(change)->seat, 0);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, row_of(change)->seat, 1);
}

static void t_an_owner_who_wrote_it(ctest_t *test) {
    CHECK(test, intake_kit_open());
    landing_brought brought = intake_kit_offer(WORD, WORD);
    brought.person = INTAKE_KIT_OWNER;
    uint32_t change = intake_kit_bring(&brought).change;
    intake_kit_fit trial = intake_kit_trial(change);
    trial.protected = LANDING_GUARD_OWNER;
    CHECK(test, intake_kit_fitted(&trial));
    CHECK_EQ_U64(test, intake_kit_owner_yes(change, INTAKE_KIT_OWNER).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_owner_yes(change, INTAKE_KIT_OWNER).result, LANDING_RESULT_TAKEN_ALREADY);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, row_of(change)->seat, 0);
    CHECK_EQ_U64(test, second_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, row_of(change)->seat, 1);
}

static void t_a_judge_lands_alone(ctest_t *test) {
    uint32_t change = guarded(test, LANDING_GUARD_JUDGE);
    landing_joined joined;
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK(test, intake_kit_out(INTAKE_BIND_JOINED, 0, &joined, sizeof joined));
    CHECK_EQ_U64(test, joined.alone, 1);
}

static void t_protected_since(ctest_t *test) {
    uint32_t change = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &change));
    CHECK(test, intake_kit_moves(2));
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    intake_kit_fit trial = intake_kit_trial(change);
    trial.protected = LANDING_GUARD_OWNER;
    CHECK(test, intake_kit_fitted(&trial));
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_OWNER);
    CHECK_EQ_U64(test, row_of(change)->seat, 1);
    CHECK_EQ_U64(test, intake_kit_owner_yes(change, INTAKE_KIT_OWNER).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NOT);
    CHECK(test, intake_kit_count(INTAKE_BIND_JOINED) == 0 && intake_kit_quiet());
}

static bool answers(uint32_t change, uint8_t result) {
    intake_kit_fit trial = intake_kit_trial(change);
    trial.result = result;
    return row_of(change)->trial.wanted != 0 && intake_kit_fitted(&trial);
}

static bool two_seats_and_a_new_latest(uint32_t *first, uint32_t *second) {
    bool fine = intake_kit_open() && intake_kit_seat(WORD, first) && intake_kit_seat(WORD + 1, second);
    return fine && intake_kit_moves(2) && intake_kit_tick(1) == EVTEST_OK;
}

static bool fails(uint32_t change, uint32_t times) {
    bool fine = true;
    for (uint32_t count = 0; count < times; count++) {
        if (count != 0) fine = fine && intake_kit_tick(INTAKE_WAIT_MOST_S) == EVTEST_OK;
        fine = fine && answers(change, LANDING_FITTED_NOT_KNOWN);
    }
    return fine;
}

static bool two_and_one_alone_fails(uint32_t *first, uint32_t *second) {
    bool fine = two_seats_and_a_new_latest(first, second) && fails(*first, 1) && answers(*second, LANDING_FITTED_FITS);
    return fine && row_of(*first)->trial.failures == 0 && intake_kit_tick(1) == EVTEST_OK && row_of(*first)->trial.wanted != 0;
}

static void t_the_first_steps_back_after_three_trials(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK_EQ_U64(test, two_and_one_alone_fails(&first, &second), true);
    CHECK_EQ_U64(test, fails(first, INTAKE_FAILURES_MOST - 1) && intake_kit_count(INTAKE_BIND_HELD) == 0, true);
    CHECK_EQ_U64(test, row_of(first)->seat, 1);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
    CHECK_EQ_U64(test, answers(first, LANDING_FITTED_NOT_KNOWN), true);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NO_ANSWER);
    CHECK_EQ_U64(test, row_of(first)->seat, 0);
    CHECK_EQ_U64(test, intake_may_land(intake_kit_book(), second), true);
    CHECK_EQ_U64(test, intake_may_land(intake_kit_book(), first), false);
}

static void t_an_answer_gives_a_new_seat(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    landing_joined joined;
    CHECK_EQ_U64(test, two_and_one_alone_fails(&first, &second) && fails(first, INTAKE_FAILURES_MOST), true);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_HELD), 0);
    CHECK_EQ_U64(test, answers(first, LANDING_FITTED_FITS), true);
    CHECK_EQ_U64(test, intake_kit_out(INTAKE_BIND_JOINED, 0, &joined, sizeof joined), true);
    CHECK_EQ_U64(test, joined.seat * 10 + joined.change, 30 + first);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NOT);
    CHECK_EQ_U64(test, row_of(first)->trial.others_answer, 0);
    CHECK_EQ_U64(test, intake_may_land(intake_kit_book(), first), true);
    CHECK_EQ_U64(test, intake_kit_quiet() && intake_kit_folds_again(), true);
}

static void t_only_the_first_steps_back(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, two_seats_and_a_new_latest(&first, &second) && fails(second, 1) && answers(first, LANDING_FITTED_FITS));
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK(test, fails(second, INTAKE_FAILURES_MOST + 1));
    CHECK(test, row_of(second)->seat == 2 && row_of(second)->held_why == LANDING_HELD_NOT);
    CHECK_EQ_U64(test, intake_kit_wish(first, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NO_ANSWER);
    CHECK_EQ_U64(test, row_of(second)->seat, 0);
}

static void t_without_a_seat_it_is_held_too(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    uint32_t witness = intake_kit_push(WORD + 1, WORD + 1).change;
    CHECK(test, fails(change, 1) && answers(witness, LANDING_FITTED_FITS));
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK(test, fails(change, INTAKE_FAILURES_MOST - 1));
    CHECK_EQ_U64(test, row_of(change)->held_why, LANDING_HELD_NOT);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
    CHECK(test, answers(change, LANDING_FITTED_NOT_KNOWN));
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NO_ANSWER);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, row_of(change)->seat, 0);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
    CHECK(test, intake_kit_fits(change));
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NOT);
    CHECK_EQ_U64(test, row_of(change)->seat, 1);
}

static void t_a_trial_that_never_ends_counts(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, two_and_one_alone_fails(&first, &second));
    for (uint32_t count = 1; count < INTAKE_FAILURES_MOST; count++) CHECK_EQ_U64(test, intake_kit_tick(INTAKE_TRIAL_MOST_S), EVTEST_OK);
    CHECK_EQ_U64(test, row_of(first)->held_why, LANDING_HELD_NOT);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_TRIAL_MOST_S), EVTEST_OK);
    CHECK_EQ_U64(test, row_of(first)->trial.failures, INTAKE_FAILURES_MOST);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK_EQ_U64(test, row_of(first)->held_why, LANDING_HELD_NO_ANSWER);
}

static bool both_fail(uint32_t first, uint32_t second) {
    if (!answers(first, LANDING_FITTED_NOT_KNOWN) || intake_kit_count(INTAKE_BIND_HELD) != 0) return false;
    if (!answers(second, LANDING_FITTED_NOT_KNOWN) || intake_kit_count(INTAKE_BIND_HELD) != 0) return false;
    return intake_kit_tick(INTAKE_WAIT_MOST_S) == EVTEST_OK && intake_kit_count(INTAKE_BIND_FIT_WANTED) == 2;
}

static void t_a_silence_holds_nobody(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, two_seats_and_a_new_latest(&first, &second));
    for (uint32_t count = 0; count < INTAKE_FAILURES_MOST * 3; count++) CHECK(test, both_fail(first, second));
    CHECK(test, answers(first, LANDING_FITTED_NOT_KNOWN) && answers(second, LANDING_FITTED_FITS));
    CHECK_EQ_U64(test, row_of(first)->trial.failures, 0);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    CHECK(test, answers(first, LANDING_FITTED_FITS) && intake_kit_count(INTAKE_BIND_HELD) == 0);
    CHECK_EQ_U64(test, row_of(first)->seat * 10 + row_of(second)->seat, 12);
    CHECK(test, intake_kit_quiet() && intake_kit_folds_again());
}

static bool door_begins(void) {
    return intake_kit_door(LANDING_REASON_TRIALS_SILENT, LANDING_DOOR_BEGINS);
}

static bool door_ends_and_a_second_passes(void) {
    return intake_kit_door(LANDING_REASON_TRIALS_SILENT, LANDING_DOOR_ENDS) && intake_kit_tick(1) == EVTEST_OK;
}

static bool the_first_is_silent(uint32_t *first, uint32_t *second) {
    bool fine = two_seats_and_a_new_latest(first, second) && answers(*second, LANDING_FITTED_FITS) && fails(*first, INTAKE_FAILURES_MOST - 1);
    fine = fine && row_of(*second)->trial.wanted == 0 && intake_kit_tick(INTAKE_WAIT_MOST_S) == EVTEST_OK && row_of(*second)->trial.wanted == 0;
    return fine && answers(*first, LANDING_FITTED_NOT_KNOWN) && intake_kit_count(INTAKE_BIND_HELD) == 0 && door_begins() && intake_kit_tick(1) == EVTEST_OK;
}

static void t_who_fits_is_asked_again_in_a_silence(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, the_first_is_silent(&first, &second));
    CHECK(test, row_of(second)->trial.wanted != 0 && intake_may_land(intake_kit_book(), second));
    CHECK(test, answers(second, LANDING_FITTED_FITS) && row_of(first)->trial.others_answer == 1);
    CHECK(test, door_ends_and_a_second_passes());
    CHECK(test, row_of(second)->trial.wanted == 0 && fails(first, INTAKE_FAILURES_MOST));
    CHECK_EQ_U64(test, held_now(test), LANDING_HELD_NO_ANSWER);
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
    CHECK_EQ_U64(test, row_of(second)->trial.wanted, 0);
}

static void t_who_is_asked_as_a_witness_is_not_blamed(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, the_first_is_silent(&first, &second));
    uint32_t third = intake_kit_push(WORD + 2, WORD + 2).change;
    CHECK(test, fails(second, INTAKE_FAILURES_MOST + 1) && answers(third, LANDING_FITTED_FITS));
    CHECK_EQ_U64(test, row_of(second)->trial.failures + row_of(second)->trial.others_answer, 0);
    CHECK(test, row_of(first)->trial.others_answer == 1 && row_of(second)->seat == 2);
    CHECK_EQ_U64(test, intake_may_land(intake_kit_book(), second), true);
}

static void t_only_an_answer_of_the_project_is_a_witness(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    uint32_t missing = intake_kit_push(WORD + 1, WORD + 1).change;
    CHECK(test, fails(change, 1) && answers(missing, LANDING_FITTED_LATEST_NOT_HERE) && row_of(change)->trial.others_answer == 0);
    intake_kit_use(2);
    CHECK(test, intake_kit_moves(1));
    uint32_t stranger = intake_kit_push(WORD, WORD + 2).change;
    CHECK(test, answers(stranger, LANDING_FITTED_FITS) && row_of(change)->trial.others_answer == 0);
    CHECK_EQ_U64(test, row_of(change)->trial.failures, 1);
    intake_kit_use(1);
}

static uint32_t five_more(void) {
    uint32_t last = 0;
    for (uint32_t index = 2; index < 7; index++) last = intake_kit_push(WORD + index, WORD + index).change;
    return last;
}

static void t_an_answer_for_an_old_latest_is_a_witness(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first));
    uint32_t second = intake_kit_push(WORD + 1, WORD + 1).change;
    uint32_t last = five_more();
    intake_kit_fit old = intake_kit_trial(last);
    CHECK(test, fails(second, 1) && fails(last, 1) && intake_kit_tick(INTAKE_WAIT_LEAST_S) == EVTEST_OK);
    old.wanted = intake_kit_trial(last).wanted;
    CHECK(test, intake_kit_opens(&first, 1) && intake_kit_lands() && intake_kit_fitted(&old));
    CHECK_EQ_U64(test, row_of(second)->trial.others_answer, 1);
    CHECK_EQ_U64(test, row_of(last)->trial.result + row_of(last)->trial.failures + row_of(last)->trial.others_answer, 0);
}

static bool lands_and_goes_on(uint32_t seat) {
    if (row_of(seat)->trial.wanted != 0 && !intake_kit_fits(seat)) return false;
    return intake_kit_opens(&seat, 1) && intake_kit_lands() && intake_kit_tick(1) == EVTEST_OK;
}

static void t_an_old_answer_ends_its_own_blame(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first));
    uint32_t witness = intake_kit_push(WORD + 1, WORD + 1).change;
    uint32_t last = five_more();
    CHECK(test, fails(last, 1) && answers(witness, LANDING_FITTED_FITS) && row_of(last)->trial.others_answer == 1);
    CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
    intake_kit_fit old = intake_kit_trial(last);
    CHECK(test, intake_kit_opens(&first, 1) && intake_kit_lands() && intake_kit_fitted(&old));
    CHECK_EQ_U64(test, row_of(last)->trial.others_answer, 0);
}

static void t_a_witness_does_not_end_a_running_trial(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, two_seats_and_a_new_latest(&first, &second) && fails(first, 1) && intake_kit_tick(INTAKE_WAIT_LEAST_S) == EVTEST_OK);
    uint64_t wanted = row_of(first)->trial.wanted;
    CHECK(test, wanted != 0 && answers(second, LANDING_FITTED_FITS) && row_of(first)->trial.others_answer == 1);
    CHECK(test, intake_kit_tick(1) == EVTEST_OK && intake_kit_count(INTAKE_BIND_FIT_WANTED) == 0);
    CHECK_EQ_U64(test, row_of(first)->trial.wanted, wanted);
}

static void t_an_open_landing_asks_nobody_twice(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && intake_kit_opens(&first, 1));
    uint32_t second = intake_kit_push(WORD + 1, WORD + 1).change;
    CHECK(test, answers(second, LANDING_FITTED_NOT_HERE));
    CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 0);
}

static void t_a_landing_that_overtakes_costs_nothing(ctest_t *test) {
    uint32_t seats[INTAKE_FAILURES_MOST + 1] = {0};
    CHECK(test, intake_kit_open());
    for (uint32_t index = 0; index <= INTAKE_FAILURES_MOST; index++) CHECK(test, intake_kit_seat(WORD + index, &seats[index]));
    uint32_t change = intake_kit_push(WORD + 9, WORD + 9).change;
    for (uint32_t index = 0; index <= INTAKE_FAILURES_MOST; index++) {
        CHECK(test, lands_and_goes_on(seats[index]));
        CHECK(test, row_of(change)->trial.wanted_on == index + 2 && row_of(change)->trial.failures == 0);
    }
}

static uint32_t not_here_while_open(void) {
    uint32_t first = 0;
    if (!intake_kit_open() || !intake_kit_seat(WORD, &first) || !intake_kit_opens(&first, 1)) return 0;
    uint32_t second = intake_kit_push(WORD + 1, WORD + 1).change;
    if (!answers(second, LANDING_FITTED_NOT_HERE) || !intake_kit_said(LANDING_SAID_NOT_DONE, 0, 0)) return 0;
    return intake_kit_tick(1) == EVTEST_OK ? second : 0;
}

static void t_not_known_is_never_does_not_fit(ctest_t *test) {
    static const uint8_t results[] = {LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_LATEST_NOT_HERE};
    for (uint32_t index = 0; index < sizeof results; index++) {
        uint32_t change = not_here_while_open();
        CHECK_EQ_U64(test, change != 0 && answers(change, results[index]), true);
        CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_LEFT), 0);
        CHECK_EQ_U64(test, intake_kit_tick(INTAKE_WAIT_MOST_S), EVTEST_OK);
        CHECK_EQ_U64(test, answers(change, LANDING_FITTED_NOT_HERE), true);
        CHECK_EQ_U64(test, intake_kit_left(change, 0), LANDING_LEFT_NOT_HERE);
    }
}

CTEST_SUITE("intake_hold", {"a_yes_that_comes_later_ends_the_hold", t_two_readers}, {"an_owner_has_to_agree", t_an_owner},
            {"an_owner_without_a_reader_is_not_enough", t_an_owner_alone},
            {"an_owner_who_wrote_it_needs_two_readers", t_an_owner_who_wrote_it}, {"a_judge_lands_alone", t_a_judge_lands_alone},
            {"a_change_with_a_seat_is_held_when_its_files_are_protected_since", t_protected_since},
            {"without_a_seat_it_is_held_too", t_without_a_seat_it_is_held_too},
            {"the_first_steps_back_after_three_trials", t_the_first_steps_back_after_three_trials},
            {"an_answer_gives_a_new_seat", t_an_answer_gives_a_new_seat},
            {"only_the_first_steps_back", t_only_the_first_steps_back},
            {"a_trial_that_never_ends_counts", t_a_trial_that_never_ends_counts},
            {"a_silence_holds_nobody", t_a_silence_holds_nobody},
            {"who_fits_is_asked_again_in_a_silence", t_who_fits_is_asked_again_in_a_silence},
            {"who_is_asked_as_a_witness_is_not_blamed", t_who_is_asked_as_a_witness_is_not_blamed},
            {"only_an_answer_of_the_project_is_a_witness", t_only_an_answer_of_the_project_is_a_witness},
            {"an_answer_for_an_old_latest_is_a_witness", t_an_answer_for_an_old_latest_is_a_witness},
            {"an_old_answer_ends_its_own_blame", t_an_old_answer_ends_its_own_blame},
            {"a_witness_does_not_end_a_running_trial", t_a_witness_does_not_end_a_running_trial},
            {"an_open_landing_asks_nobody_twice", t_an_open_landing_asks_nobody_twice},
            {"a_landing_that_overtakes_costs_nothing", t_a_landing_that_overtakes_costs_nothing},
            {"not_known_is_never_does_not_fit", t_not_known_is_never_does_not_fit})
