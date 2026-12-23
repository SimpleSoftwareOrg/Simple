#include <string.h>

#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void need_of_a_live_post(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_picture(CLUB_LIFE_THIS_WEEK, "blue.webp"));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alert kind=draft_wait"));
    CHECK(test, strstr(club_life_reply(), "WebP") == NULL);
}

static void club_life_need_telegram_live_post_needs_no_other_picture(ctest_t *test) {
    need_of_a_live_post(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_need_google_live_post_needs_no_other_picture(ctest_t *test) {
    need_of_a_live_post(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_need_facebook_live_post_needs_no_other_picture(ctest_t *test) {
    need_of_a_live_post(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void need_picture_alone(ctest_t *test, uint8_t channel) {
    uint32_t edits;
    CHECK(test, club_life_begun_live(channel));
    edits = club_life_begun_edits();
    CHECK(test, club_life_twins_picture(CLUB_LIFE_THIS_WEEK, "blue.webp") && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0 ") && club_life_told("\"action\":\"waiting\"", "waiting: 0"));
    CHECK_EQ_U64(test, club_life_begun_edits(), edits);
}

static void club_life_need_telegram_a_new_picture_alone_asks_for_nothing(ctest_t *test) {
    need_picture_alone(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_need_facebook_a_new_picture_alone_asks_for_nothing(ctest_t *test) {
    need_picture_alone(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_need",
            {"telegram_a_new_picture_alone_asks_for_nothing", club_life_need_telegram_a_new_picture_alone_asks_for_nothing},
            {"facebook_a_new_picture_alone_asks_for_nothing", club_life_need_facebook_a_new_picture_alone_asks_for_nothing},
            {"telegram_live_post_needs_no_other_picture", club_life_need_telegram_live_post_needs_no_other_picture},
            {"google_live_post_needs_no_other_picture", club_life_need_google_live_post_needs_no_other_picture},
            {"facebook_live_post_needs_no_other_picture", club_life_need_facebook_live_post_needs_no_other_picture})
