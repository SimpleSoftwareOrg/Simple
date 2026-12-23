#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_change.h"
#include "ctest/ctest.h"

enum { BEGUN_FOUND_LEAD_S = 160, BEGUN_FOUND_CALLS = 2, BEGUN_FOUND_ARGUMENTS = 128 };

static const char begun_found_key[] = "0123456789abcdef0123456789abcdef";

static void begun_found_is_settled(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_advice_open(), 1);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "a look found a message that may be this post"));
    CHECK(test, club_life_advice_follow_all(1, false) && club_life_begun_settled(1));
    CHECK_EQ_U64(test, club_life_change.calls, BEGUN_FOUND_CALLS);
}

static void begun_found(ctest_t *test, uint8_t channel) {
    uint32_t looks;
    CHECK(test, club_life_begun_unsent(channel) && club_life_begun_go_to(-BEGUN_FOUND_LEAD_S));
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    looks = club_life_twins_looks();
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_begun_go_to(0));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=unknown"));
    CHECK_EQ_U64(test, club_life_twins_looks(), looks);
    CHECK(test, club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && club_life_begun_lists_are_clean());
    CHECK(test, club_life_twins_looks() > looks && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    begun_found_is_settled(test);
}

static bool begun_found_approved(uint8_t channel, char post[CLUB_LIFE_POST_CHARS]) {
    if (!club_life_begun_unsent(channel) || !club_life_begun_go_to(CLUB_LIFE_BEGUN_BEFORE_S)) return false;
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_approve(post);
}

static void begun_found_is_not_planned(ctest_t *test, uint8_t channel) {
    char arguments[BEGUN_FOUND_ARGUMENTS];
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, begun_found_approved(channel, post));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S) && club_life_begun_lists_are_clean());
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", post);
    CHECK(test, !club_life_call("posting", arguments) && club_life_begun_reply_is_clean());
    CHECK(test, strstr(club_life_reply(), "what this post is about already started on ") != NULL);
    CHECK(test, club_life_begun_settled(0));
}

static void begun_found_written_post(ctest_t *test, uint8_t channel) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_begun_unsent(channel) && club_life_begun_go_to(-CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_compose(begun_found_key, CLUB_LIFE_HOUR_S, post) && club_life_approve(post));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S) && club_life_schedule(post, CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_begun_settled(0));
    CHECK_EQ_U64(test, club_life_twins_text(begun_found_key), 1);
}

static void club_life_begun_found_google_a_look_finds_the_post_after_the_start(ctest_t *test) {
    begun_found(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_begun_found_facebook_a_look_finds_the_post_after_the_start(ctest_t *test) {
    begun_found(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_begun_found_telegram_a_first_post_is_not_planned_after_the_start(ctest_t *test) {
    begun_found_is_not_planned(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_found_telegram_a_written_post_is_planned_at_any_time(ctest_t *test) {
    begun_found_written_post(test, CLUB_LIFE_TWINS_TELEGRAM);
}

CTEST_SUITE("club_life_begun_found",
            {"google_a_look_finds_the_post_after_the_start", club_life_begun_found_google_a_look_finds_the_post_after_the_start},
            {"facebook_a_look_finds_the_post_after_the_start", club_life_begun_found_facebook_a_look_finds_the_post_after_the_start},
            {"telegram_a_first_post_is_not_planned_after_the_start", club_life_begun_found_telegram_a_first_post_is_not_planned_after_the_start},
            {"telegram_a_written_post_is_planned_at_any_time", club_life_begun_found_telegram_a_written_post_is_planned_at_any_time})
