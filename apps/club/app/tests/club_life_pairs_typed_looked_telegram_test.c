#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_well(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_WELL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_well(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_WELL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_MOVE,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_well(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_WELL,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_refused(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_unheard(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_lost(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_TYPED,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_RENAME,
        .answers = CLUB_LIFE_PAIRS_NOT_DONE_UNHEARD,
        .calls_nothing = true,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

CTEST_SUITE("club_life_pairs_typed_looked_telegram",
            {"typed_unheard_looked_then_edited_well", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_well},
            {"typed_unheard_looked_then_edited_refused", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_refused},
            {"typed_unheard_looked_then_edited_unheard", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_unheard},
            {"typed_unheard_looked_then_edited_lost", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_edited_lost},
            {"typed_unheard_looked_then_moved_well", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_well},
            {"typed_unheard_looked_then_moved_refused", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_refused},
            {"typed_unheard_looked_then_moved_unheard", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_unheard},
            {"typed_unheard_looked_then_moved_lost", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_moved_lost},
            {"typed_unheard_looked_then_renamed_well", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_well},
            {"typed_unheard_looked_then_renamed_refused", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_refused},
            {"typed_unheard_looked_then_renamed_unheard", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_unheard},
            {"typed_unheard_looked_then_renamed_lost", club_life_pairs_typed_looked_telegram_typed_unheard_looked_then_renamed_lost})
