#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 100, SEATS = 6 };

static const intake_change *row_of(uint32_t change) {
    return intake_find(intake_kit_book(), change);
}

static bool answers(uint32_t change, uint8_t result) {
    intake_kit_fit trial = intake_kit_trial(change);
    trial.result = result;
    return row_of(change)->trial.wanted != 0 && intake_kit_fitted(&trial);
}

static bool door_begins(void) {
    return intake_kit_door(LANDING_REASON_TRIALS_SILENT, LANDING_DOOR_BEGINS);
}

static uint32_t trials_after_a_door(uint8_t reason, uint8_t state) {
    if (!intake_kit_door(reason, state) || intake_kit_tick(1) != EVTEST_OK) return UINT32_MAX;
    return intake_kit_count(INTAKE_BIND_FIT_WANTED);
}

static uint32_t trials_after(uint32_t seconds) {
    return intake_kit_tick(seconds) == EVTEST_OK ? intake_kit_count(INTAKE_BIND_FIT_WANTED) : UINT32_MAX;
}

static void asks_while_shut(ctest_t *test, uint8_t reason) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first));
    CHECK_EQ_U64(test, trials_after_a_door(LANDING_REASON_STOPPED, LANDING_DOOR_BEGINS), 0);
    CHECK_EQ_U64(test, trials_after_a_door(reason, LANDING_DOOR_BEGINS), 1);
    CHECK(test, answers(first, LANDING_FITTED_FITS) && row_of(first)->seat == 1);
    CHECK_EQ_U64(test, trials_after_a_door(LANDING_REASON_STOPPED, LANDING_DOOR_ENDS), 0);
    CHECK_EQ_U64(test, trials_after(INTAKE_WAIT_LEAST_S), 1);
    CHECK(test, answers(first, LANDING_FITTED_FITS) && intake_kit_door(reason, LANDING_DOOR_ENDS));
    CHECK_EQ_U64(test, trials_after(INTAKE_WAIT_MOST_S), 0);
    CHECK_EQ_U64(test, intake_kit_folds_again(), true);
}

static void t_a_shut_door_asks_for_a_witness(ctest_t *test) {
    asks_while_shut(test, LANDING_REASON_TRIALS_SILENT);
    asks_while_shut(test, LANDING_REASON_LATEST_NOT_HERE);
}

static bool two_doors_and_one_ends(uint8_t ends) {
    uint32_t first = 0;
    bool fine = intake_kit_open() && intake_kit_seat(WORD, &first) && door_begins();
    return fine && intake_kit_door(LANDING_REASON_LATEST_NOT_HERE, LANDING_DOOR_BEGINS) && intake_kit_door(ends, LANDING_DOOR_ENDS);
}

static void t_two_shut_doors_end_one_by_one(ctest_t *test) {
    CHECK_EQ_U64(test, two_doors_and_one_ends(LANDING_REASON_TRIALS_SILENT) && trials_after(1) == 1, true);
    CHECK_EQ_U64(test, two_doors_and_one_ends(LANDING_REASON_LATEST_NOT_HERE) && trials_after(1) == 1, true);
}

static uint32_t asked_now(void) {
    unsigned char bytes[sizeof(landing_fit_wanted) + sizeof(landing_fit_row)];
    landing_fit_row one;
    if (intake_kit_count(INTAKE_BIND_FIT_WANTED) != 1 || !intake_kit_out(INTAKE_BIND_FIT_WANTED, 0, bytes, sizeof bytes)) return 0;
    memcpy(&one, bytes + sizeof(landing_fit_wanted), sizeof one);
    return one.change;
}

static const uint32_t pauses[] = {10, 20, 40, 80, 160, 320, 600, 600, 600, 600, 600, 600};

static bool six_seats_and_a_shut_door(uint32_t seats[SEATS]) {
    bool fine = intake_kit_open();
    for (uint32_t index = 0; index < SEATS; index++) fine = fine && intake_kit_seat(WORD + index, &seats[index]);
    return fine && door_begins() && intake_kit_tick(1) == EVTEST_OK && asked_now() == seats[0];
}

static void t_the_witness_goes_round_with_growing_pauses(ctest_t *test) {
    uint32_t seats[SEATS] = {0};
    CHECK(test, six_seats_and_a_shut_door(seats));
    for (uint32_t count = 0; count < sizeof pauses / sizeof pauses[0]; count++) {
        CHECK(test, answers(seats[count % SEATS], LANDING_FITTED_FITS));
        CHECK(test, intake_kit_tick(pauses[count] - 1) == EVTEST_OK && intake_kit_count(INTAKE_BIND_FIT_WANTED) == 0);
        CHECK_EQ_U64(test, intake_kit_tick(1), EVTEST_OK);
        CHECK_EQ_U64(test, count * 100 + asked_now(), count * 100 + seats[(count + 1) % SEATS]);
    }
    CHECK_EQ_U64(test, intake_kit_folds_again(), true);
}

static void t_the_witness_goes_round_past_a_silent_one(ctest_t *test) {
    uint32_t seats[SEATS] = {0};
    CHECK(test, six_seats_and_a_shut_door(seats));
    for (uint32_t index = 1; index < SEATS; index++) {
        CHECK_EQ_U64(test, intake_kit_tick(pauses[index - 1]), EVTEST_OK);
        CHECK_EQ_U64(test, asked_now(), seats[index]);
    }
}

static void t_the_longest_pause_stays(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && door_begins() && intake_kit_tick(1) == EVTEST_OK);
    for (uint32_t count = 0; count < UINT8_MAX + 2; count++) CHECK_EQ_U64(test, trials_after(INTAKE_WAIT_MOST_S), 1);
    CHECK_EQ_U64(test, trials_after(INTAKE_WAIT_MOST_S - 1), 0);
    CHECK_EQ_U64(test, trials_after(1), 1);
}

static void t_another_project_is_not_asked(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open());
    intake_kit_use(2);
    CHECK_EQ_U64(test, intake_kit_moves(1) && intake_kit_fits(intake_kit_push(WORD, WORD).change), true);
    intake_kit_use(1);
    CHECK_EQ_U64(test, intake_kit_seat(WORD, &first) && door_begins() && trials_after(1) == 1, true);
    CHECK_EQ_U64(test, row_of(first)->trial.wanted != 0, true);
}

static void t_an_open_landing_does_not_end_the_asking(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && intake_kit_seat(WORD + 1, &second));
    CHECK_EQ_U64(test, intake_kit_opens(&first, 1) && door_begins() && trials_after(1) == 1, true);
    CHECK_EQ_U64(test, trials_after(INTAKE_WAIT_LEAST_S) == 1 && row_of(second)->trial.wanted != 0, true);
}

static bool one_round(uint32_t silent, uint32_t witness) {
    if (intake_kit_tick(INTAKE_WAIT_MOST_S) != EVTEST_OK) return false;
    if (row_of(silent)->trial.wanted != 0 && !answers(silent, LANDING_FITTED_NOT_KNOWN)) return false;
    return row_of(witness)->trial.wanted == 0 || answers(witness, LANDING_FITTED_FITS);
}

static void t_who_is_held_for_a_silence_stays_asked(ctest_t *test) {
    uint32_t witness = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &witness));
    uint32_t change = intake_kit_push(WORD + 1, WORD + 1).change;
    CHECK_EQ_U64(test, intake_kit_fits(change) && intake_kit_moves(2) && door_begins(), true);
    for (uint32_t count = 0; count < 4 * INTAKE_FAILURES_MOST; count++) CHECK_EQ_U64(test, one_round(change, witness), true);
    CHECK_EQ_U64(test, row_of(change)->held_why * 10 + row_of(change)->trial.result, LANDING_HELD_NO_ANSWER * 10 + LANDING_FITTED_FITS);
    CHECK_EQ_U64(test, intake_kit_door(LANDING_REASON_TRIALS_SILENT, LANDING_DOOR_ENDS), true);
    CHECK_EQ_U64(test, trials_after(INTAKE_WAIT_MOST_S) == 1 && row_of(change)->trial.wanted != 0, true);
    CHECK_EQ_U64(test, answers(change, LANDING_FITTED_FITS) && row_of(change)->held_why == LANDING_HELD_NOT, true);
}

static void t_a_new_latest_begins_the_pauses_anew(ctest_t *test) {
    uint32_t first = 0;
    CHECK(test, intake_kit_open() && intake_kit_seat(WORD, &first) && door_begins() && intake_kit_tick(1) == EVTEST_OK);
    CHECK(test, answers(first, LANDING_FITTED_FITS) && intake_latest_of(intake_kit_book(), 1)->rounds == 1);
    CHECK(test, intake_kit_moves(2) && intake_latest_of(intake_kit_book(), 1)->rounds == 0 && intake_latest_of(intake_kit_book(), 1)->ask_s == 0);
}

CTEST_SUITE("intake_witness", {"a_shut_door_asks_for_a_witness", t_a_shut_door_asks_for_a_witness},
            {"two_shut_doors_end_one_by_one", t_two_shut_doors_end_one_by_one},
            {"the_witness_goes_round_with_growing_pauses", t_the_witness_goes_round_with_growing_pauses},
            {"the_witness_goes_round_past_a_silent_one", t_the_witness_goes_round_past_a_silent_one},
            {"the_longest_pause_stays", t_the_longest_pause_stays},
            {"another_project_is_not_asked", t_another_project_is_not_asked},
            {"an_open_landing_does_not_end_the_asking", t_an_open_landing_does_not_end_the_asking},
            {"who_is_held_for_a_silence_stays_asked", t_who_is_held_for_a_silence_stays_asked},
            {"a_new_latest_begins_the_pauses_anew", t_a_new_latest_begins_the_pauses_anew})
