#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "ctest/ctest.h"

enum { BEGUN_ENDS_ARGUMENTS = 128, BEGUN_ENDS_SENDS = 2 };

static const char begun_ends_text[] = "Person wrote Band 02";
static const char begun_ends_no_edit[] =
    "\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"telegram_test\",\"flags\":2,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
    "\"image_rule\":1,\"image_max\":1";

static void begun_ends_nobody_approves(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_OVER_S));
    CHECK(test, club_life_begun_settled(1) && club_life_begun_lists_are_clean());
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
}

static bool begun_ends_gone_and_approved(uint8_t channel, char post[CLUB_LIFE_POST_CHARS]) {
    if (!club_life_begun_live(channel) || !club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S)) return false;
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    if (!club_life_twins_rename(CLUB_LIFE_THIS_WEEK) || !club_life_pass(CLUB_LIFE_TWINS_SOON_S)) return false;
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_approve(post) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S);
}

static void begun_ends_message_is_gone(ctest_t *test, uint8_t channel) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, begun_ends_gone_and_approved(channel, post));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
    CHECK(test, club_life_begun_lists_are_clean());
    CHECK(test, club_life_withdraw(post) && club_life_begun_reply_is_clean());
    CHECK(test, club_life_begun_settled(0) && club_life_begun_lists_are_clean());
    CHECK_EQ_U64(test, club_life_telegram.sends, BEGUN_ENDS_SENDS);
}

static void begun_ends_cannot_edit(ctest_t *test, uint8_t channel) {
    char arguments[BEGUN_ENDS_ARGUMENTS];
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_begun_live(channel) && club_life_call("posting", begun_ends_no_edit));
    CHECK(test, club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, post));
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", post, begun_ends_text);
    CHECK(test, !club_life_call("posting", arguments) && club_life_begun_reply_is_clean());
    CHECK(test, strstr(club_life_reply(), "by hand") != NULL);
    CHECK(test, club_life_begun_settled(1) && club_life_begun_lists_are_clean());
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
}

static void club_life_begun_ends_telegram_a_correction_nobody_approves_closes_with_the_event(ctest_t *test) {
    begun_ends_nobody_approves(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_ends_telegram_a_message_that_is_gone_is_not_sent_again(ctest_t *test) {
    begun_ends_message_is_gone(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_begun_ends_telegram_without_the_right_to_edit_it_is_done_by_hand(ctest_t *test) {
    begun_ends_cannot_edit(test, CLUB_LIFE_TWINS_TELEGRAM);
}

CTEST_SUITE("club_life_begun_ends",
            {"telegram_a_correction_nobody_approves_closes_with_the_event", club_life_begun_ends_telegram_a_correction_nobody_approves_closes_with_the_event},
            {"telegram_a_message_that_is_gone_is_not_sent_again", club_life_begun_ends_telegram_a_message_that_is_gone_is_not_sent_again},
            {"telegram_without_the_right_to_edit_it_is_done_by_hand", club_life_begun_ends_telegram_without_the_right_to_edit_it_is_done_by_hand})
