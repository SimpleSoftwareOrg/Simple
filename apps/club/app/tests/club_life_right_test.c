#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { RIGHT_SETTLE_S = 1200, RIGHT_LONG_S = 2700, RIGHT_WORDS = 64, RIGHT_CALLS = 2 };

typedef struct right_numbers {
    const char *right;
    const char *wrong;
} right_numbers;

static const right_numbers right_of[] = {
    [CLUB_LIFE_TWINS_GOOGLE] = {"live2", "live3"},
    [CLUB_LIFE_TWINS_FACEBOOK] = {"300003_9002", "300003_9003"},
    [CLUB_LIFE_TWINS_TELEGRAM] = {"43", "44"},
};
static const char right_text[] = "Person wrote Band 02";
static char right_post[CLUB_LIFE_POST_CHARS];

static bool right_is_named(uint8_t channel) {
    char right[RIGHT_WORDS];
    char wrong[RIGHT_WORDS];
    (void)snprintf(right, sizeof right, "whether message %s is this post", right_of[channel].right);
    (void)snprintf(wrong, sizeof wrong, "message %s ", right_of[channel].wrong);
    if (strstr(club_life_reply(), right) != NULL && strstr(club_life_reply(), wrong) == NULL) return true;
    (void)fprintf(stderr, "wanted: %s, got: %.900s\n", right, club_life_reply());
    return false;
}

static bool right_alert_names_it(uint8_t channel) {
    return club_life_call("posting", "\"action\":\"alerts\"") && right_is_named(channel);
}

static bool right_is_given(uint8_t channel) {
    char more[RIGHT_WORDS];
    (void)snprintf(more, sizeof more, ",\"message\":\"%s\"", right_of[channel].right);
    return club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", more) && club_life_pass(RIGHT_SETTLE_S);
}

static bool right_wrong_number(uint8_t channel) {
    return club_life_twins_open(channel) && club_life_twins_last_week() && club_life_pairs_typed(channel);
}

static bool right_correction_fails(void) {
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, right_post) || !club_life_twins_rename(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_approve(right_post) && club_life_pass(RIGHT_SETTLE_S);
}

static void right_open(ctest_t *test, uint8_t channel, bool restarts) {
    CHECK(test, right_wrong_number(channel));
    CHECK(test, right_correction_fails());
    CHECK(test, right_is_given(channel) && club_life_twins_calm());
    if (restarts) CHECK(test, club_life_twins_restart() && club_life_pass(RIGHT_SETTLE_S));
}

static void right_ends(ctest_t *test, uint32_t online, uint32_t calls) {
    CHECK(test, club_life_pass(RIGHT_LONG_S) && club_life_twins_calm());
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), online);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_text("By hand"), 1);
    CHECK_EQ_U64(test, club_life_change.calls, calls);
}

static void right_corrected(ctest_t *test, uint8_t channel, bool restarts) {
    right_open(test, channel, restarts);
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_approve(right_post) && right_is_named(channel));
    CHECK(test, club_life_pass(RIGHT_SETTLE_S) && right_alert_names_it(channel));
    CHECK(test, club_life_twins_correct_named(right_of[channel].right, right_text));
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ""));
    right_ends(test, 1, RIGHT_CALLS);
    CHECK_EQ_U64(test, club_life_twins_text(right_text), 1);
}

static void right_taken_down(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_withdraw(right_post) && right_is_named(channel));
    CHECK(test, club_life_pass(RIGHT_SETTLE_S) && right_alert_names_it(channel));
    CHECK(test, club_life_twins_remove(right_of[channel].right));
    CHECK(test, !club_life_withdraw(right_post) && club_life_advice_answer("not_online"));
}

static void right_withdrawn(ctest_t *test, uint8_t channel, bool restarts) {
    right_open(test, channel, restarts);
    right_taken_down(test, channel);
    right_ends(test, 0, RIGHT_CALLS);
}

static void right_of_another_post(ctest_t *test, uint8_t channel) {
    static const char owner[] = "belongs to another post on this channel, the post for \\\"";
    CHECK(test, club_life_twins_open(channel) && club_life_twins_last_week());
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(RIGHT_LONG_S));
    CHECK(test, !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ",\"message\":\"42\""));
    CHECK(test, strstr(club_life_reply(), owner) != NULL && right_is_given(channel) && club_life_twins_calm());
    CHECK_EQ_U64(test, club_life_change.calls, RIGHT_CALLS);
}

static void club_life_right_google_text_is_corrected(ctest_t *test) {
    right_corrected(test, CLUB_LIFE_TWINS_GOOGLE, false);
}

static void club_life_right_google_text_is_corrected_after_a_restart(ctest_t *test) {
    right_corrected(test, CLUB_LIFE_TWINS_GOOGLE, true);
}

static void club_life_right_facebook_text_is_corrected(ctest_t *test) {
    right_corrected(test, CLUB_LIFE_TWINS_FACEBOOK, false);
}

static void club_life_right_facebook_text_is_corrected_after_a_restart(ctest_t *test) {
    right_corrected(test, CLUB_LIFE_TWINS_FACEBOOK, true);
}

static void club_life_right_telegram_text_is_corrected_after_a_restart(ctest_t *test) {
    right_corrected(test, CLUB_LIFE_TWINS_TELEGRAM, true);
}

static void club_life_right_google_post_is_withdrawn(ctest_t *test) {
    right_withdrawn(test, CLUB_LIFE_TWINS_GOOGLE, false);
}

static void club_life_right_google_post_is_withdrawn_after_a_restart(ctest_t *test) {
    right_withdrawn(test, CLUB_LIFE_TWINS_GOOGLE, true);
}

static void club_life_right_facebook_post_is_withdrawn(ctest_t *test) {
    right_withdrawn(test, CLUB_LIFE_TWINS_FACEBOOK, false);
}

static void club_life_right_facebook_post_is_withdrawn_after_a_restart(ctest_t *test) {
    right_withdrawn(test, CLUB_LIFE_TWINS_FACEBOOK, true);
}

static void club_life_right_telegram_post_is_withdrawn_after_a_restart(ctest_t *test) {
    right_withdrawn(test, CLUB_LIFE_TWINS_TELEGRAM, true);
}

static void club_life_right_telegram_number_of_another_post_is_refused(ctest_t *test) {
    right_of_another_post(test, CLUB_LIFE_TWINS_TELEGRAM);
}

CTEST_SUITE("club_life_right",
            {"google_text_is_corrected", club_life_right_google_text_is_corrected},
            {"google_text_is_corrected_after_a_restart", club_life_right_google_text_is_corrected_after_a_restart},
            {"facebook_text_is_corrected", club_life_right_facebook_text_is_corrected},
            {"facebook_text_is_corrected_after_a_restart", club_life_right_facebook_text_is_corrected_after_a_restart},
            {"telegram_text_is_corrected_after_a_restart", club_life_right_telegram_text_is_corrected_after_a_restart},
            {"google_post_is_withdrawn", club_life_right_google_post_is_withdrawn},
            {"google_post_is_withdrawn_after_a_restart", club_life_right_google_post_is_withdrawn_after_a_restart},
            {"facebook_post_is_withdrawn", club_life_right_facebook_post_is_withdrawn},
            {"facebook_post_is_withdrawn_after_a_restart", club_life_right_facebook_post_is_withdrawn_after_a_restart},
            {"telegram_post_is_withdrawn_after_a_restart", club_life_right_telegram_post_is_withdrawn_after_a_restart},
            {"telegram_number_of_another_post_is_refused", club_life_right_telegram_number_of_another_post_is_refused})
