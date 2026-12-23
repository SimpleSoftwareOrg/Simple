#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_typed_telegram_typed_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_ALL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_telegram_typed_then_moved(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_ALL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_telegram_typed_then_renamed(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_ALL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

CTEST_SUITE("club_life_pairs_typed_telegram",
            {"typed_then_edited", club_life_pairs_typed_telegram_typed_then_edited},
            {"typed_then_moved", club_life_pairs_typed_telegram_typed_then_moved},
            {"typed_then_renamed", club_life_pairs_typed_telegram_typed_then_renamed})
