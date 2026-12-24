#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { OWN_SETTLE_S = 1200, OWN_LONG_S = 2700, OWN_WORDS = 64, OWN_CALLS = 2, OWN_STEPS = 6 };

typedef struct own_numbers {
    const char *right;
    const char *wrong;
} own_numbers;

static const own_numbers own_of[] = {
    [CLUB_LIFE_TWINS_GOOGLE] = {"live2", "live3"},
    [CLUB_LIFE_TWINS_FACEBOOK] = {"300003_9002", "300003_9003"},
    [CLUB_LIFE_TWINS_TELEGRAM] = {"43", "44"},
};
static const char own_again[] = "Sent again Band 02";
static char own_post[CLUB_LIFE_POST_CHARS];

static bool own_is_named(uint8_t channel) {
    char right[OWN_WORDS];
    char wrong[OWN_WORDS];
    (void)snprintf(right, sizeof right, "whether message %s is this post", own_of[channel].right);
    (void)snprintf(wrong, sizeof wrong, "message %s ", own_of[channel].wrong);
    if (strstr(club_life_reply(), right) != NULL && strstr(club_life_reply(), wrong) == NULL) return true;
    (void)fprintf(stderr, "wanted: %s, got: %.900s\n", right, club_life_reply());
    return false;
}

static bool own_alert_names_it(uint8_t channel) {
    return club_life_call("posting", "\"action\":\"alerts\"") && own_is_named(channel);
}

static bool own_is_given(uint8_t channel) {
    char more[OWN_WORDS];
    (void)snprintf(more, sizeof more, ",\"message\":\"%s\"", own_of[channel].right);
    return club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", more) && club_life_pass(OWN_SETTLE_S);
}

static bool own_typed_live(uint8_t channel) {
    if (!club_life_twins_open(channel) || !club_life_twins_last_week() || !club_life_pairs_typed(channel)) return false;
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, own_post) && club_life_twins_rename(CLUB_LIFE_THIS_WEEK);
}

static void own_open(ctest_t *test, uint8_t channel) {
    CHECK(test, own_typed_live(channel));
    CHECK(test, club_life_approve(own_post) && club_life_pass(OWN_SETTLE_S));
    CHECK(test, own_is_given(channel) && club_life_twins_calm());
}

static void own_ends(ctest_t *test, uint32_t online, uint32_t calls) {
    CHECK(test, club_life_pass(OWN_LONG_S) && club_life_twins_calm());
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), online);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_text("By hand"), 1);
    CHECK_EQ_U64(test, club_life_change.calls, calls);
}

static void own_taken_down(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_withdraw(own_post) && own_is_named(channel));
    CHECK(test, club_life_pass(OWN_SETTLE_S) && own_alert_names_it(channel));
    CHECK(test, club_life_twins_remove(own_of[channel].right));
    CHECK(test, !club_life_withdraw(own_post) && club_life_advice_answer("not_online"));
}

static void own_is_simples(ctest_t *test, uint8_t channel) {
    own_open(test, channel);
    own_taken_down(test, channel);
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_MINUTE_S) && club_life_twins_edit(CLUB_LIFE_THIS_WEEK, own_again));
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    own_ends(test, 1, OWN_CALLS + 1u);
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_advice_follow_all(OWN_STEPS, false));
    own_ends(test, 1, OWN_CALLS + 2u);
    CHECK(test, club_life_withdraw(own_post));
    own_ends(test, 0, OWN_CALLS + 3u);
}

static bool own_rests(void) {
    return club_life_pass(OWN_LONG_S) && club_life_twins_calm();
}

static bool own_taken_down_by_simple(uint8_t channel) {
    if (!club_life_twins_open(channel) || !club_life_twins_last_week() || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK)) return false;
    if (!club_life_pass(OWN_LONG_S) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, own_post)) return false;
    return club_life_withdraw(own_post) && own_rests();
}

static void own_down_and_again(ctest_t *test, uint8_t channel) {
    CHECK(test, own_taken_down_by_simple(channel));
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, own_again) && club_life_twins_now(CLUB_LIFE_THIS_WEEK) && own_rests());
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_advice_follow_all(OWN_STEPS, false) && own_rests());
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void club_life_own_google_a_post_sent_again_is_simples_own(ctest_t *test) {
    own_is_simples(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_own_facebook_a_post_sent_again_is_simples_own(ctest_t *test) {
    own_is_simples(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_own_telegram_a_message_taken_down_gives_no_alert(ctest_t *test) {
    own_down_and_again(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_own_google_a_message_taken_down_gives_no_alert(ctest_t *test) {
    own_down_and_again(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_own_facebook_a_message_taken_down_gives_no_alert(ctest_t *test) {
    own_down_and_again(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_own",
            {"google_a_post_sent_again_is_simples_own", club_life_own_google_a_post_sent_again_is_simples_own},
            {"facebook_a_post_sent_again_is_simples_own", club_life_own_facebook_a_post_sent_again_is_simples_own},
            {"telegram_a_message_taken_down_gives_no_alert", club_life_own_telegram_a_message_taken_down_gives_no_alert},
            {"google_a_message_taken_down_gives_no_alert", club_life_own_google_a_message_taken_down_gives_no_alert},
            {"facebook_a_message_taken_down_gives_no_alert", club_life_own_facebook_a_message_taken_down_gives_no_alert})
