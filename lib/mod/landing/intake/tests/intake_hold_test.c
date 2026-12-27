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

CTEST_SUITE("intake_hold", {"a_yes_that_comes_later_ends_the_hold", t_two_readers}, {"an_owner_has_to_agree", t_an_owner},
            {"an_owner_without_a_reader_is_not_enough", t_an_owner_alone},
            {"an_owner_who_wrote_it_needs_two_readers", t_an_owner_who_wrote_it}, {"a_judge_lands_alone", t_a_judge_lands_alone},
            {"a_change_with_a_seat_is_held_when_its_files_are_protected_since", t_protected_since})
