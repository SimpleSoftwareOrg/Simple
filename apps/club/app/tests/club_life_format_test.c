#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { FORMAT_STEPS = 6, FORMAT_TWO_HOURS_S = 7200 };

static const char format_webp[] = "blue.webp";
static const char format_prefix[] = "as=jpeg/";
static const char format_refused[] = " does not take WebP pictures, and a picture of this post is one. An owner sets the channel's picture form";
static char format_post[CLUB_LIFE_POST_CHARS];

static bool format_is_told(void) {
    return strstr(club_life_reply(), format_refused) != NULL;
}

static bool format_picture_is_sent(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_FACEBOOK) return club_life_facebook.made[1].photo;
    return club_life_twins_text(format_prefix) == 1u;
}

static bool format_goes_out(uint8_t channel) {
    return club_life_begun_settled(1) && format_picture_is_sent(channel);
}

static bool format_nothing_leaves(void) {
    bool passed = club_life_pass(FORMAT_TWO_HOURS_S + CLUB_LIFE_BEGUN_SETTLE_S);
    return passed && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u && club_life_advice_names(CLUB_LIFE_THIS_WEEK);
}

static bool format_open(uint8_t channel) {
    return club_life_twins_open(channel) && club_life_twins_last_week() && club_life_twins_id(CLUB_LIFE_THIS_WEEK, format_post);
}

static bool format_becomes_webp(void) {
    return club_life_twins_picture(CLUB_LIFE_THIS_WEEK, format_webp) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static bool format_edit_is_refused(void) {
    if (club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Person wrote Band 02") || !format_is_told()) return false;
    return club_life_show(format_post) && format_is_told();
}

static bool format_advice_works(void) {
    club_life_advice_wants(true);
    return club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_advice_follow_all(FORMAT_STEPS, false);
}

static void format_changes_before(ctest_t *test, uint8_t channel) {
    CHECK(test, format_open(channel) && club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, FORMAT_TWO_HOURS_S));
    CHECK(test, format_becomes_webp() && club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, format_nothing_leaves());
    CHECK(test, format_edit_is_refused());
    CHECK(test, club_life_twins_prefix(format_prefix) && format_advice_works());
    CHECK(test, format_goes_out(channel));
}

static void format_live_corrected(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, format_post));
    CHECK(test, club_life_twins_picture(CLUB_LIFE_THIS_WEEK, format_webp) && club_life_twins_rename(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "picture: stays as it is online"));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_advice_follow_all(FORMAT_STEPS, false));
    CHECK(test, club_life_begun_settled(1) && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
}

static bool format_webp_is_live(void) {
    if (!club_life_twins_picture(CLUB_LIFE_THIS_WEEK, format_webp) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u;
}

static bool format_loses_the_prefix(void) {
    return club_life_twins_prefix("") && club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_twins_calm();
}

static void format_prefix_gone(ctest_t *test, uint8_t channel) {
    CHECK(test, format_open(channel) && club_life_twins_prefix(format_prefix));
    CHECK(test, format_webp_is_live());
    CHECK(test, format_loses_the_prefix());
    CHECK(test, club_life_twins_id(CLUB_LIFE_THIS_WEEK, format_post) && club_life_withdraw(format_post));
    CHECK(test, club_life_begun_settled(0));
}

static void club_life_format_telegram_refused_picture_before_the_time(ctest_t *test) {
    format_changes_before(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_format_google_refused_picture_before_the_time(ctest_t *test) {
    format_changes_before(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_format_facebook_refused_picture_before_the_time(ctest_t *test) {
    format_changes_before(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_format_telegram_refused_picture_and_a_correction(ctest_t *test) {
    format_live_corrected(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_format_google_refused_picture_and_a_correction(ctest_t *test) {
    format_live_corrected(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_format_facebook_refused_picture_and_a_correction(ctest_t *test) {
    format_live_corrected(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_format_telegram_prefix_taken_away_and_withdrawn(ctest_t *test) {
    format_prefix_gone(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_format_google_prefix_taken_away_and_withdrawn(ctest_t *test) {
    format_prefix_gone(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_format_facebook_prefix_taken_away_and_withdrawn(ctest_t *test) {
    format_prefix_gone(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_format",
            {"telegram_refused_picture_before_the_time", club_life_format_telegram_refused_picture_before_the_time},
            {"google_refused_picture_before_the_time", club_life_format_google_refused_picture_before_the_time},
            {"facebook_refused_picture_before_the_time", club_life_format_facebook_refused_picture_before_the_time},
            {"telegram_refused_picture_and_a_correction", club_life_format_telegram_refused_picture_and_a_correction},
            {"google_refused_picture_and_a_correction", club_life_format_google_refused_picture_and_a_correction},
            {"facebook_refused_picture_and_a_correction", club_life_format_facebook_refused_picture_and_a_correction},
            {"telegram_prefix_taken_away_and_withdrawn", club_life_format_telegram_prefix_taken_away_and_withdrawn},
            {"google_prefix_taken_away_and_withdrawn", club_life_format_google_prefix_taken_away_and_withdrawn},
            {"facebook_prefix_taken_away_and_withdrawn", club_life_format_facebook_prefix_taken_away_and_withdrawn})
