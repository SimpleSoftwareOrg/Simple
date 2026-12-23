#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void club_life_pairs_unclosed_facebook_corrected_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclosed_facebook_sent_unheard_looked_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclosed_facebook_sent_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_FACEBOOK, &set), 0);
}

static void club_life_pairs_unclosed_google_corrected_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_unclosed_google_sent_unheard_looked_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_LOOK,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_unclosed_google_sent_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_GOOGLE, &set), 0);
}

static void club_life_pairs_unclosed_telegram_corrected_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_EDIT,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

static void club_life_pairs_unclosed_telegram_sent_then_edited(ctest_t *test) {
    static const club_life_pairs_set set = {
        .first = CLUB_LIFE_PAIRS_SEND,
        .gap = CLUB_LIFE_PAIRS_AT_ONCE,
        .second = CLUB_LIFE_PAIRS_EDIT,
        .answers = CLUB_LIFE_PAIRS_REFUSED,
    };
    CHECK_EQ_U64(test, club_life_pairs_play(CLUB_LIFE_TWINS_TELEGRAM, &set), 0);
}

CTEST_SUITE("club_life_pairs_unclosed",
            {"facebook_corrected_then_edited", club_life_pairs_unclosed_facebook_corrected_then_edited},
            {"facebook_sent_unheard_looked_then_edited", club_life_pairs_unclosed_facebook_sent_unheard_looked_then_edited},
            {"facebook_sent_then_edited", club_life_pairs_unclosed_facebook_sent_then_edited},
            {"google_corrected_then_edited", club_life_pairs_unclosed_google_corrected_then_edited},
            {"google_sent_unheard_looked_then_edited", club_life_pairs_unclosed_google_sent_unheard_looked_then_edited},
            {"google_sent_then_edited", club_life_pairs_unclosed_google_sent_then_edited},
            {"telegram_corrected_then_edited", club_life_pairs_unclosed_telegram_corrected_then_edited},
            {"telegram_sent_then_edited", club_life_pairs_unclosed_telegram_sent_then_edited})
