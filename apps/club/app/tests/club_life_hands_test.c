#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { HANDS_STEPS = 6, HANDS_TWO_HOURS_S = 7200 };

static char hands_post[CLUB_LIFE_POST_CHARS];

static bool hands_open(uint8_t channel) {
    return club_life_twins_open(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, hands_post);
}

static bool hands_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static bool hands_picture(const char *picture) {
    return club_life_twins_picture(CLUB_LIFE_THIS_WEEK, picture) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static bool hands_nothing_leaves(void) {
    if (!club_life_advice_names(CLUB_LIFE_THIS_WEEK) || !club_life_pass(HANDS_TWO_HOURS_S + CLUB_LIFE_BEGUN_SETTLE_S)) return false;
    return club_life_hands.posts == 0u && club_life_advice_names(CLUB_LIFE_THIS_WEEK);
}

static bool hands_edit_is_refused(void) {
    if (club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Person wrote Band 02") || !hands_says("Not approved: ")) return false;
    return hands_says("a picture of this post ") && hands_says("posting_rule_set with kind image_form");
}

static void hands_changes_before(ctest_t *test, uint8_t channel) {
    CHECK(test, hands_open(channel) && club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, HANDS_TWO_HOURS_S));
    CHECK(test, hands_picture("blue.webp") && hands_nothing_leaves());
    CHECK(test, hands_edit_is_refused());
    CHECK(test, hands_picture("blue.jpg") && club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Good Band 02"));
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK_EQ_U64(test, club_life_hands.posts, 1);
}

static bool hands_is_live(uint8_t channel) {
    if (!hands_open(channel) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && club_life_hands.posts == 1u;
}

static bool hands_tells_to_delete(void) {
    if (!club_life_withdraw(hands_post) || !hands_says("Simple has deleted nothing")) return false;
    if (!hands_says("Delete the message there by hand, then call resolve with pub_id=")) return false;
    return club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && club_life_advice_names(CLUB_LIFE_THIS_WEEK);
}

static void hands_withdrawn(ctest_t *test, uint8_t channel) {
    CHECK(test, hands_is_live(channel) && hands_picture("blue.webp"));
    CHECK(test, hands_tells_to_delete());
    CHECK(test, !club_life_withdraw(hands_post) && club_life_advice_answer("not_online") && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, !club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK_EQ_U64(test, club_life_hands.posts, 1);
}

static bool hands_shows_the_doubt(void) {
    return club_life_twins_show(CLUB_LIFE_THIS_WEEK, "picture: the format of a picture could not be judged");
}

static bool hands_advice_works(void) {
    club_life_advice_wants(true);
    return club_life_advice_follow_all(HANDS_STEPS, false) && club_life_twins_calm();
}

static void hands_service_refuses(ctest_t *test, uint8_t channel) {
    CHECK(test, hands_open(channel) && hands_picture("blue"));
    club_life_hands.refuse_pictures = true;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK_EQ_U64(test, club_life_hands.refused_pictures, 1);
    CHECK(test, hands_shows_the_doubt() && club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    club_life_hands.refuse_pictures = false;
    CHECK(test, hands_picture("blue.jpg") && hands_advice_works());
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static void club_life_hands_viber_refused_picture_before_the_time(ctest_t *test) {
    hands_changes_before(test, CLUB_LIFE_TWINS_VIBER);
}

static void club_life_hands_instagram_refused_picture_before_the_time(ctest_t *test) {
    hands_changes_before(test, CLUB_LIFE_TWINS_INSTAGRAM);
}

static void club_life_hands_viber_refused_picture_and_withdrawn(ctest_t *test) {
    hands_withdrawn(test, CLUB_LIFE_TWINS_VIBER);
}

static void club_life_hands_instagram_refused_picture_and_withdrawn(ctest_t *test) {
    hands_withdrawn(test, CLUB_LIFE_TWINS_INSTAGRAM);
}

static void club_life_hands_telegram_service_refuses_the_picture(ctest_t *test) {
    hands_service_refuses(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_hands_google_service_refuses_the_picture(ctest_t *test) {
    hands_service_refuses(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_hands_facebook_service_refuses_the_picture(ctest_t *test) {
    hands_service_refuses(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_hands",
            {"viber_refused_picture_before_the_time", club_life_hands_viber_refused_picture_before_the_time},
            {"instagram_refused_picture_before_the_time", club_life_hands_instagram_refused_picture_before_the_time},
            {"viber_refused_picture_and_withdrawn", club_life_hands_viber_refused_picture_and_withdrawn},
            {"instagram_refused_picture_and_withdrawn", club_life_hands_instagram_refused_picture_and_withdrawn},
            {"telegram_service_refuses_the_picture", club_life_hands_telegram_service_refuses_the_picture},
            {"google_service_refuses_the_picture", club_life_hands_google_service_refuses_the_picture},
            {"facebook_service_refuses_the_picture", club_life_hands_facebook_service_refuses_the_picture})
