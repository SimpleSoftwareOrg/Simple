#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_unclear_google_sent_unheard_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_REFUSED | CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_unclear_google_sent_unheard_then_moved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_unclear_google_sent_unheard_looked_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_DONE_UNHEARD | CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_unclear_google_sent_unheard_looked_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_ALL,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

CTEST_SUITE("club_life_pairs_unclear_google",
            {"sent_unheard_then_withdrawn", club_life_pairs_unclear_google_sent_unheard_then_withdrawn},
            {"sent_unheard_then_moved", club_life_pairs_unclear_google_sent_unheard_then_moved},
            {"sent_unheard_looked_then_edited", club_life_pairs_unclear_google_sent_unheard_looked_then_edited},
            {"sent_unheard_looked_then_withdrawn", club_life_pairs_unclear_google_sent_unheard_looked_then_withdrawn})
