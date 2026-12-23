#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_spoken.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { PAST_STEPS = 6, PAST_TWO_HOURS_S = 7200, PAST_HALF_HOUR_S = 1800 };

static const char past_short_limit[] = "\"action\":\"limits_set\",\"missed_limit_s\":600";
static char past_post[CLUB_LIFE_POST_CHARS];

static bool past_change_waits(uint8_t channel) {
    if (!club_life_begun_live(channel) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, past_post)) return false;
    if (!club_life_twins_switch(false) || !club_life_twins_rename(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_approve(past_post) && club_life_pass(PAST_TWO_HOURS_S);
}

static void past_change(ctest_t *test, uint8_t channel) {
    CHECK(test, past_change_waits(channel) && club_life_begun_edits() == 0u);
    CHECK(test, club_life_twins_switch(true) && club_life_begun_settled(1));
    CHECK(test, club_life_begun_edits() == 1u && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void past_unclear(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_unsent(channel) && club_life_call("posting", past_short_limit));
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(PAST_TWO_HOURS_S));
    CHECK(test, !club_life_twins_show(CLUB_LIFE_THIS_WEEK, "missed") && club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    club_life_twins_well();
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(PAST_STEPS, false) && club_life_begun_settled(1));
}

static bool past_shortened(uint8_t channel) {
    if (!club_life_begun_unsent(channel) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK)) return false;
    if (!club_life_twins_switch(false) || !club_life_pass(PAST_HALF_HOUR_S)) return false;
    return club_life_call("posting", past_short_limit) && club_life_twins_switch(true);
}

static void past_limit_shortened(ctest_t *test, uint8_t channel) {
    CHECK(test, past_shortened(channel));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u);
    CHECK(test, club_life_spoken_waiting(CLUB_LIFE_THIS_WEEK) && club_life_begun_settled(1));
}

static void past_deletion_after_the_end(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, past_post));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_BEFORE_S) && club_life_twins_switch(false) && club_life_withdraw(past_post));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_OVER_S) && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u);
    CHECK(test, club_life_twins_switch(true) && club_life_begun_settled(0));
}

static void club_life_past_telegram_change_waits_past_the_limit(ctest_t *test) {
    past_change(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_past_google_change_waits_past_the_limit(ctest_t *test) {
    past_change(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_past_facebook_change_waits_past_the_limit(ctest_t *test) {
    past_change(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_past_telegram_unclear_post_is_not_called_missed(ctest_t *test) {
    past_unclear(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_past_google_unclear_post_is_not_called_missed(ctest_t *test) {
    past_unclear(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_past_facebook_unclear_post_is_not_called_missed(ctest_t *test) {
    past_unclear(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_past_telegram_limit_shortened_while_held(ctest_t *test) {
    past_limit_shortened(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_past_telegram_deletion_waits_past_the_end(ctest_t *test) {
    past_deletion_after_the_end(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_past_google_deletion_waits_past_the_end(ctest_t *test) {
    past_deletion_after_the_end(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_past_facebook_deletion_waits_past_the_end(ctest_t *test) {
    past_deletion_after_the_end(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_past",
            {"telegram_change_waits_past_the_limit", club_life_past_telegram_change_waits_past_the_limit},
            {"google_change_waits_past_the_limit", club_life_past_google_change_waits_past_the_limit},
            {"facebook_change_waits_past_the_limit", club_life_past_facebook_change_waits_past_the_limit},
            {"telegram_unclear_post_is_not_called_missed", club_life_past_telegram_unclear_post_is_not_called_missed},
            {"google_unclear_post_is_not_called_missed", club_life_past_google_unclear_post_is_not_called_missed},
            {"facebook_unclear_post_is_not_called_missed", club_life_past_facebook_unclear_post_is_not_called_missed},
            {"telegram_limit_shortened_while_held", club_life_past_telegram_limit_shortened_while_held},
            {"telegram_deletion_waits_past_the_end", club_life_past_telegram_deletion_waits_past_the_end},
            {"google_deletion_waits_past_the_end", club_life_past_google_deletion_waits_past_the_end},
            {"facebook_deletion_waits_past_the_end", club_life_past_facebook_deletion_waits_past_the_end})
