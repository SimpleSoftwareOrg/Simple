#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_promise_facebook_moved_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_MOVE,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_moved_then_renamed(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_MOVE,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_renamed_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_RENAME,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_renamed_then_moved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_RENAME,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_renamed_then_renamed(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_RENAME,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_renamed_then_approved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_RENAME,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_SEND,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_sent_unheard_looked_then_renamed(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_promise_facebook_sent_then_renamed(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

CTEST_SUITE("club_life_pairs_promise_facebook",
            {"moved_then_edited", club_life_pairs_promise_facebook_moved_then_edited},
            {"moved_then_renamed", club_life_pairs_promise_facebook_moved_then_renamed},
            {"renamed_then_edited", club_life_pairs_promise_facebook_renamed_then_edited},
            {"renamed_then_moved", club_life_pairs_promise_facebook_renamed_then_moved},
            {"renamed_then_renamed", club_life_pairs_promise_facebook_renamed_then_renamed},
            {"renamed_then_approved", club_life_pairs_promise_facebook_renamed_then_approved},
            {"sent_unheard_looked_then_renamed", club_life_pairs_promise_facebook_sent_unheard_looked_then_renamed},
            {"sent_then_renamed", club_life_pairs_promise_facebook_sent_then_renamed})
