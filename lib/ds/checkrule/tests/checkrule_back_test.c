#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkrule/checkrule.h"
#include "lib/ds/checkrule/tests/checkrule_kit.h"

enum { SLIPS = 3, PAIRS = 3 };

static const uint32_t g_full_week[2] = {CHECKRULE_KIT_TODAY, CHECKRULE_KIT_TODAY};
static const checkrule_reason g_slips[SLIPS] = {CHECKRULE_MISSED, CHECKRULE_RED_DRAWN, CHECKRULE_RED_BEFORE_GOOD};

static checkrule_kit_case slipped(uint32_t slip, uint32_t count) {
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.state = CHECKRULE_DRAWN;
    given.facts.moves = g_full_week;
    given.facts.move_count = 2;
    if (slip == 0) given.facts.misses = count;
    if (slip == 1) given.facts.reds_drawn = count;
    if (slip == 2) given.facts.reds_before_good = count;
    return given;
}

static void t_one_miss_brings_it_back_at_once(ctest_t *test) {
    for (uint32_t slip = 0; slip < SLIPS; slip++) {
        checkrule_kit_case given = slipped(slip, 0);
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_QUIET));
        given = slipped(slip, 1);
        for (uint32_t stage = 0; stage < CHECKRULE_KIT_STAGES; stage++) {
            given.facts.stage = (checkrule_stage)stage;
            CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, g_slips[slip]));
            CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, 1000);
        }
        given.figures = (checkrule_figures){0};
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, g_slips[slip]));
    }
}

static void t_a_slip_comes_before_a_yes_with_proof(ctest_t *test) {
    for (uint32_t slip = 0; slip < SLIPS; slip++) {
        checkrule_kit_case given = slipped(slip, 1);
        given.facts.yes = 1;
        given.facts.proof = 1;
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, g_slips[slip]));
    }
}

static void t_a_slip_moves_no_check_that_is_not_drawn(ctest_t *test) {
    for (uint32_t slip = 0; slip < SLIPS; slip++) {
        checkrule_kit_case given = slipped(slip, 1);
        given.facts.state = CHECKRULE_ALWAYS;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_WEEK_FULL));
        given.facts.state = CHECKRULE_REMOVED;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_GONE));
    }
}

static void t_never_red_is_no_reason_to_remove(ctest_t *test) {
    static const uint64_t yes[PAIRS] = {0, UINT64_MAX, 0};
    static const uint64_t proof[PAIRS] = {0, 0, UINT64_MAX};
    checkrule_kit_case given = checkrule_kit_good();
    checkrule_kit_runs(&given, UINT32_MAX - 1, UINT32_MAX);
    given.facts.today = UINT32_MAX;
    given.figures.chance = 1;
    for (uint32_t pair = 0; pair < PAIRS; pair++) {
        given.facts.yes = yes[pair];
        given.facts.proof = proof[pair];
        given.facts.state = CHECKRULE_ALWAYS;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_NO_LOOK));
        given.facts.state = CHECKRULE_DRAWN;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_QUIET));
        given.facts.state = CHECKRULE_TRIAL;
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_TRIAL_PASSED));
    }
}

static void t_a_yes_with_proof_removes(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.yes = 1;
    given.facts.proof = 1;
    for (uint32_t state = CHECKRULE_TRIAL; state <= CHECKRULE_DRAWN; state++) {
        given.facts.state = (checkrule_state)state;
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_REMOVED, CHECKRULE_YES_AND_PROOF));
        CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, 0);
    }
    given.facts.state = CHECKRULE_ALWAYS;
    given.facts.group = CHECKRULE_SECURITY;
    CHECK(test, checkrule_kit_moves(&given, CHECKRULE_REMOVED, CHECKRULE_YES_AND_PROOF));
}

static void t_a_drawn_check_always_has_a_share_above_zero(ctest_t *test) {
    static const uint32_t refused[PAIRS] = {0, 1001, UINT32_MAX};
    static const uint32_t allowed[PAIRS] = {1, 100, 1000};
    checkrule_kit_case given = checkrule_kit_good();
    CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, 100);
    for (uint32_t index = 0; index < PAIRS; index++) {
        given.limits.start_share = refused[index];
        given.facts.state = CHECKRULE_ALWAYS;
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_SHARE_REFUSED));
        given.facts.state = CHECKRULE_DRAWN;
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_SHARE_REFUSED));
        CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, 1000);
        given.limits.start_share = allowed[index];
        CHECK(test, checkrule_kit_stays(&given, CHECKRULE_QUIET));
        CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, allowed[index]);
        given.facts.state = CHECKRULE_ALWAYS;
        CHECK(test, checkrule_kit_moves(&given, CHECKRULE_DRAWN, CHECKRULE_QUIET));
        CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, allowed[index]);
    }
}

static void t_an_unknown_state_runs_always(ctest_t *test) {
    checkrule_kit_case given = checkrule_kit_good();
    given.facts.yes = 1;
    given.facts.proof = 1;
    given.facts.state = (checkrule_state)0;
    CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_STATE_UNKNOWN));
    CHECK_EQ_U64(test, checkrule_kit_ask(&given).share, 1000);
    given.facts.state = (checkrule_state)(CHECKRULE_REMOVED + 1);
    CHECK(test, checkrule_kit_moves(&given, CHECKRULE_ALWAYS, CHECKRULE_STATE_UNKNOWN));
}

static void t_the_numbers_never_change(ctest_t *test) {
    CHECK_EQ_U64(test, CHECKRULE_TRIAL * 1000 + CHECKRULE_ALWAYS * 100 + CHECKRULE_DRAWN * 10 + CHECKRULE_REMOVED, 1234);
    CHECK_EQ_U64(test, CHECKRULE_RECORD * 1000 + CHECKRULE_REPAIR * 100 + CHECKRULE_ADD * 10 + CHECKRULE_SWITCH, 1234);
    CHECK_EQ_U64(test, CHECKRULE_NO_GROUP * 100 + CHECKRULE_SECURITY * 10 + CHECKRULE_MEMORY, 123);
    CHECK_EQ_U64(test, CHECKRULE_LOST_DATA * 100 + CHECKRULE_SECRETS * 10 + CHECKRULE_SANDBOX, 456);
    CHECK_EQ_U64(test, CHECKRULE_OLD_LOGS * 100 + CHECKRULE_WAY_BACK * 10 + CHECKRULE_INCIDENT, 789);
    CHECK_EQ_U64(test, CHECKRULE_QUIET * 100 + CHECKRULE_MISSED * 10 + CHECKRULE_RED_DRAWN, 123);
    CHECK_EQ_U64(test, CHECKRULE_RED_BEFORE_GOOD * 100 + CHECKRULE_YES_AND_PROOF * 10 + CHECKRULE_TRIAL_PASSED, 456);
    CHECK_EQ_U64(test, CHECKRULE_PROTECTED * 100 + CHECKRULE_SHARE_REFUSED * 10 + CHECKRULE_STATE_UNKNOWN, 789);
}

CTEST_SUITE("checkrule_back",
            {"r6_one_miss_brings_it_back_at_once", t_one_miss_brings_it_back_at_once},
            {"r6_a_slip_comes_before_a_yes_with_proof", t_a_slip_comes_before_a_yes_with_proof},
            {"r6_a_slip_moves_no_check_that_is_not_drawn", t_a_slip_moves_no_check_that_is_not_drawn},
            {"r7_never_red_is_no_reason_to_remove", t_never_red_is_no_reason_to_remove},
            {"r7_a_yes_with_proof_removes", t_a_yes_with_proof_removes},
            {"a_drawn_check_always_has_a_share_above_zero", t_a_drawn_check_always_has_a_share_above_zero},
            {"an_unknown_state_runs_always", t_an_unknown_state_runs_always},
            {"the_numbers_never_change", t_the_numbers_never_change})
