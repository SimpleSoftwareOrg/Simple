#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "ctest/ctest.h"

enum { BEGUN_CORRECT_STEPS = 6 };

static const char begun_correct_text[] = "Person wrote Band 02";

static void begun_correct_typo(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, begun_correct_text) && club_life_begun_reply_is_clean());
    CHECK(test, club_life_begun_settled(1) && club_life_begun_lists_are_clean());
    CHECK_EQ_U64(test, club_life_twins_text(begun_correct_text), 1);
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
}

static void begun_correct_follow(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_begun_lists_are_clean());
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(BEGUN_CORRECT_STEPS, false));
    CHECK(test, club_life_begun_settled(1) && club_life_begun_lists_are_clean());
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
}

static void begun_correct_title(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK));
    begun_correct_follow(test);
    CHECK(test, !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void begun_correct_time(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    begun_correct_follow(test);
    CHECK(test, strstr(club_life_google.made[1].body, "\"startTime\":{\"hours\":21,") != NULL);
}

static void club_life_begun_correct_telegram_a_wrong_text_is_corrected_in_place(ctest_t *test) {
    begun_correct_typo(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_correct_google_a_wrong_text_is_corrected_in_place(ctest_t *test) {
    begun_correct_typo(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_begun_correct_facebook_a_wrong_text_is_corrected_in_place(ctest_t *test) {
    begun_correct_typo(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_begun_correct_telegram_a_new_title_is_corrected_in_place(ctest_t *test) {
    begun_correct_title(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_correct_google_a_new_title_is_corrected_in_place(ctest_t *test) {
    begun_correct_title(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_begun_correct_google_a_new_time_is_corrected_in_place(ctest_t *test) {
    begun_correct_time(test, CLUB_LIFE_TWINS_GOOGLE);
}

CTEST_SUITE("club_life_begun_correct",
            {"telegram_a_wrong_text_is_corrected_in_place", club_life_begun_correct_telegram_a_wrong_text_is_corrected_in_place},
            {"google_a_wrong_text_is_corrected_in_place", club_life_begun_correct_google_a_wrong_text_is_corrected_in_place},
            {"facebook_a_wrong_text_is_corrected_in_place", club_life_begun_correct_facebook_a_wrong_text_is_corrected_in_place},
            {"telegram_a_new_title_is_corrected_in_place", club_life_begun_correct_telegram_a_new_title_is_corrected_in_place},
            {"google_a_new_title_is_corrected_in_place", club_life_begun_correct_google_a_new_title_is_corrected_in_place},
            {"google_a_new_time_is_corrected_in_place", club_life_begun_correct_google_a_new_time_is_corrected_in_place})
