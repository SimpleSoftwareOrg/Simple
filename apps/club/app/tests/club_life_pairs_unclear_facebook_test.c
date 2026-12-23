#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_unclear_facebook_sent_unheard_then_withdrawn_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_then_withdrawn_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_then_moved_well(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_WELL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_then_moved_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_then_moved_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_then_moved_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_edited_well(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_WELL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_edited_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_edited_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_well(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_WELL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

CTEST_SUITE("club_life_pairs_unclear_facebook",
            {"sent_unheard_then_withdrawn_refused", club_life_pairs_unclear_facebook_sent_unheard_then_withdrawn_refused},
            {"sent_unheard_then_withdrawn_lost", club_life_pairs_unclear_facebook_sent_unheard_then_withdrawn_lost},
            {"sent_unheard_then_moved_well", club_life_pairs_unclear_facebook_sent_unheard_then_moved_well},
            {"sent_unheard_then_moved_refused", club_life_pairs_unclear_facebook_sent_unheard_then_moved_refused},
            {"sent_unheard_then_moved_unheard", club_life_pairs_unclear_facebook_sent_unheard_then_moved_unheard},
            {"sent_unheard_then_moved_lost", club_life_pairs_unclear_facebook_sent_unheard_then_moved_lost},
            {"sent_unheard_looked_then_edited_well", club_life_pairs_unclear_facebook_sent_unheard_looked_then_edited_well},
            {"sent_unheard_looked_then_edited_unheard", club_life_pairs_unclear_facebook_sent_unheard_looked_then_edited_unheard},
            {"sent_unheard_looked_then_edited_lost", club_life_pairs_unclear_facebook_sent_unheard_looked_then_edited_lost},
            {"sent_unheard_looked_then_withdrawn_well", club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_well},
            {"sent_unheard_looked_then_withdrawn_refused", club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_refused},
            {"sent_unheard_looked_then_withdrawn_unheard", club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_unheard},
            {"sent_unheard_looked_then_withdrawn_lost", club_life_pairs_unclear_facebook_sent_unheard_looked_then_withdrawn_lost})
