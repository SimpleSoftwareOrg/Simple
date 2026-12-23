#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { NEW_TEXT_ARGUMENTS = 160 };

static const char new_text_own[] = "Doors at nine, Band 02 at ten";
static char new_text_post[CLUB_LIFE_POST_CHARS];

static bool new_text_renamed(uint8_t channel) {
    if (!club_life_begun_live(channel) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, new_text_post)) return false;
    return club_life_twins_switch(false) && club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static bool new_text_approved_and_moved(void) {
    if (!club_life_approve(new_text_post) || !club_life_pass(CLUB_LIFE_TWINS_SOON_S)) return false;
    if (!club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !club_life_pass(CLUB_LIFE_TWINS_SOON_S)) return false;
    return club_life_twins_switch(true) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static bool new_text_has(const char *words) {
    if (club_life_show(new_text_post) && strstr(club_life_reply(), words) != NULL) return true;
    (void)fprintf(stderr, "wanted: %s, got: %.1600s\n", words, club_life_reply());
    return false;
}

static bool new_text_alert_says(const char *words) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    for (uint32_t index = 0; club_life_advice_row(index, row); index++) {
        if (strstr(row, new_text_post) != NULL && strstr(row, words) != NULL) return true;
    }
    (void)fprintf(stderr, "wanted: %s, last alert: %.900s\n", words, row);
    return false;
}

static void new_text_is_shown(ctest_t *test, uint8_t channel) {
    CHECK(test, new_text_renamed(channel) && new_text_approved_and_moved());
    CHECK(test, new_text_alert_says("a new version is ready"));
    CHECK(test, new_text_has("\\u000atext:\\u000aRed Party") && new_text_has("state: draft"));
}

static void new_text_goes_out(ctest_t *test, uint8_t channel) {
    new_text_is_shown(test, channel);
    CHECK(test, club_life_approve(new_text_post) && club_life_begun_settled(1));
    CHECK(test, club_life_begun_edits() == 1u && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void new_text_of_a_person_stays(ctest_t *test, uint8_t channel) {
    char arguments[NEW_TEXT_ARGUMENTS];
    CHECK(test, new_text_renamed(channel));
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", new_text_post, new_text_own);
    CHECK(test, club_life_call("posting", arguments) && new_text_approved_and_moved());
    CHECK(test, new_text_has("\\u000atext:\\u000aDoors at nine, Band 02 at ten"));
    CHECK(test, new_text_has("new_text is written by Simple") && new_text_has("\\u000a| Red Party"));
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
}

static void club_life_new_text_telegram_is_shown(ctest_t *test) {
    new_text_is_shown(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_new_text_google_is_shown(ctest_t *test) {
    new_text_is_shown(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_new_text_facebook_is_shown(ctest_t *test) {
    new_text_is_shown(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_new_text_telegram_goes_out_as_shown(ctest_t *test) {
    new_text_goes_out(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_new_text_telegram_of_a_person_stays(ctest_t *test) {
    new_text_of_a_person_stays(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_new_text_google_of_a_person_stays(ctest_t *test) {
    new_text_of_a_person_stays(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_new_text_facebook_of_a_person_stays(ctest_t *test) {
    new_text_of_a_person_stays(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_new_text", {"telegram_is_shown", club_life_new_text_telegram_is_shown},
            {"google_is_shown", club_life_new_text_google_is_shown}, {"facebook_is_shown", club_life_new_text_facebook_is_shown},
            {"telegram_goes_out_as_shown", club_life_new_text_telegram_goes_out_as_shown},
            {"telegram_of_a_person_stays", club_life_new_text_telegram_of_a_person_stays},
            {"google_of_a_person_stays", club_life_new_text_google_of_a_person_stays},
            {"facebook_of_a_person_stays", club_life_new_text_facebook_of_a_person_stays})
