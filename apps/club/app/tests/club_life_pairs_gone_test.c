#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_gone_facebook_sent_unheard_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_gone_google_sent_unheard_then_withdrawn(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOST,
        .second = CLUB_LIFE_PAIRS_WITHDRAW,
        .answers = CLUB_LIFE_PAIRS_WELL | CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

CTEST_SUITE("club_life_pairs_gone",
            {"facebook_sent_unheard_then_withdrawn", club_life_pairs_gone_facebook_sent_unheard_then_withdrawn},
            {"google_sent_unheard_then_withdrawn", club_life_pairs_gone_google_sent_unheard_then_withdrawn})
