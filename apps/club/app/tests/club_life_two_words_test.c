#include <string.h>

#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_two.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { WORDS_FIRST = 0, WORDS_SECOND = 1 };

static char words_post[CLUB_LIFE_POST_CHARS];

static void words_are_for_a_person(ctest_t *test, const char *wanted) {
    CHECK(test, club_life_two_at_once(WORDS_SECOND) && !club_life_two[WORDS_FIRST].is_good);
    CHECK(test, club_life_two_says(WORDS_FIRST, wanted));
    CHECK(test, strstr(club_life_two[WORDS_FIRST].reply, "transition") == NULL);
}

static void words_open(ctest_t *test) {
    CHECK(test, club_life_begun_unsent(CLUB_LIFE_TWINS_TELEGRAM) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, words_post));
    CHECK(test, club_life_two_approve(WORDS_FIRST, words_post) && club_life_two_approve(WORDS_SECOND, words_post));
}

static void club_life_two_words_approved_by_somebody_else(ctest_t *test) {
    words_open(test);
    words_are_for_a_person(test, "approved already");
}

static void club_life_two_words_withdrawn_by_somebody_else(ctest_t *test) {
    words_open(test);
    club_life_two_ask(WORDS_SECOND, "withdraw", words_post, "");
    words_are_for_a_person(test, "withdrawn");
}

CTEST_SUITE("club_life_two_words", {"approved_by_somebody_else", club_life_two_words_approved_by_somebody_else},
            {"withdrawn_by_somebody_else", club_life_two_words_withdrawn_by_somebody_else})
