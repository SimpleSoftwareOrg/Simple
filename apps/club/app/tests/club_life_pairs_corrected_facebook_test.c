#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_corrected_facebook_corrected_then_edited_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_edited_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_withdrawn_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_withdrawn_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_withdrawn_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_moved_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_moved_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_then_moved_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

CTEST_SUITE("club_life_pairs_corrected_facebook",
            {"corrected_then_edited_unheard", club_life_pairs_corrected_facebook_corrected_then_edited_unheard},
            {"corrected_then_edited_lost", club_life_pairs_corrected_facebook_corrected_then_edited_lost},
            {"corrected_then_withdrawn_refused", club_life_pairs_corrected_facebook_corrected_then_withdrawn_refused},
            {"corrected_then_withdrawn_unheard", club_life_pairs_corrected_facebook_corrected_then_withdrawn_unheard},
            {"corrected_then_withdrawn_lost", club_life_pairs_corrected_facebook_corrected_then_withdrawn_lost},
            {"corrected_then_moved_refused", club_life_pairs_corrected_facebook_corrected_then_moved_refused},
            {"corrected_then_moved_unheard", club_life_pairs_corrected_facebook_corrected_then_moved_unheard},
            {"corrected_then_moved_lost", club_life_pairs_corrected_facebook_corrected_then_moved_lost},
            {"corrected_unheard_then_withdrawn_refused", club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn_refused},
            {"corrected_unheard_then_withdrawn_unheard", club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn_unheard},
            {"corrected_unheard_then_withdrawn_lost", club_life_pairs_corrected_facebook_corrected_unheard_then_withdrawn_lost},
            {"corrected_unheard_looked_then_withdrawn_refused", club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn_refused},
            {"corrected_unheard_looked_then_withdrawn_unheard", club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn_unheard},
            {"corrected_unheard_looked_then_withdrawn_lost", club_life_pairs_corrected_facebook_corrected_unheard_looked_then_withdrawn_lost})
