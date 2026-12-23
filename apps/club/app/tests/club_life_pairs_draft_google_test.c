#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_draft_google_moved_then_approved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_MOVE,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_SEND,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_REFUSED | CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_draft_google_moved_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_MOVE,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_REFUSED | CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_draft_google_moved_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_MOVE,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_ALL,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_draft_google_moved_then_moved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_MOVE,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_REFUSED | CLUB_LIFE_PAIRS_DONE_UNHEARD,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

CTEST_SUITE("club_life_pairs_draft_google",
            {"moved_then_approved", club_life_pairs_draft_google_moved_then_approved},
            {"moved_then_edited", club_life_pairs_draft_google_moved_then_edited},
            {"moved_then_withdrawn", club_life_pairs_draft_google_moved_then_withdrawn},
            {"moved_then_moved", club_life_pairs_draft_google_moved_then_moved})
