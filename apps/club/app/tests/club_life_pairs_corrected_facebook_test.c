#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_corrected_facebook_corrected_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD | CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_BAD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_moved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_BAD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_BAD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_BAD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

CTEST_SUITE("club_life_pairs_corrected_facebook",
            {"corrected_then_edited", club_life_pairs_corrected_facebook_corrected_then_edited},
            {"corrected_then_withdrawn", club_life_pairs_corrected_facebook_corrected_then_withdrawn},
            {"corrected_then_moved", club_life_pairs_corrected_facebook_corrected_then_moved},
            {"corrected_unheard_then_withdrawn", club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn},
            {"corrected_unheard_looked_then_withdrawn", club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn})
