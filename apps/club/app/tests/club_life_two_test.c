#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_two.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { TWO_FIRST = 0, TWO_SECOND = 1, TWO_CALLS = 2, TWO_STEPS = 6, TWO_PUB = 33, TWO_MORE = 80 };

static const char two_now[] = ",\"at\":\"now\"";
static const char *const two_numbers[] = {
    [CLUB_LIFE_TWINS_GOOGLE] = "live2",
    [CLUB_LIFE_TWINS_FACEBOOK] = "300003_9002",
    [CLUB_LIFE_TWINS_TELEGRAM] = "43",
};
static char two_post[CLUB_LIFE_POST_CHARS];

static bool two_open(uint8_t channel) {
    return club_life_begun_unsent(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, two_post);
}

static bool two_one_wins(void) {
    return club_life_two[TWO_FIRST].is_good != club_life_two[TWO_SECOND].is_good;
}

static void two_approve_and_plan(ctest_t *test, uint8_t channel) {
    CHECK(test, two_open(channel) && club_life_two_approve(TWO_FIRST, two_post));
    CHECK(test, club_life_two_approve(TWO_SECOND, two_post) && club_life_two_at_once(TWO_FIRST));
    CHECK(test, two_one_wins());
    club_life_two_ask(TWO_FIRST, "schedule", two_post, two_now);
    club_life_two_ask(TWO_SECOND, "schedule", two_post, two_now);
    CHECK(test, club_life_two_at_once(TWO_SECOND) && club_life_begun_settled(1));
    CHECK_EQ_U64(test, club_life_change.calls, TWO_CALLS);
}

static bool two_correction_waits(uint8_t channel) {
    if (!club_life_begun_live(channel) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, two_post)) return false;
    return club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static void two_approve_or_withdraw(ctest_t *test, uint8_t channel, uint32_t first) {
    CHECK(test, two_correction_waits(channel) && club_life_two_approve(TWO_FIRST, two_post));
    club_life_two_ask(TWO_SECOND, "withdraw", two_post, "");
    CHECK(test, club_life_two_at_once(first) && club_life_two[TWO_SECOND].is_good);
    CHECK(test, club_life_begun_settled(0));
}

static bool two_edit_or_approve(uint32_t first) {
    if (!two_open(CLUB_LIFE_TWINS_TELEGRAM) || !club_life_two_approve(TWO_FIRST, two_post)) return false;
    club_life_two_ask(TWO_SECOND, "edit", two_post, ",\"text\":\"Person wrote Band 02\"");
    return club_life_two_at_once(first) && two_one_wins();
}

static void club_life_two_telegram_edit_before_the_approval_of_the_old_text(ctest_t *test) {
    CHECK(test, two_edit_or_approve(TWO_SECOND) && club_life_two[TWO_SECOND].is_good);
    CHECK(test, club_life_two_says(TWO_FIRST, "Refused: content hash does not match the current text, somebody may have changed it."));
    CHECK(test, club_life_approve(two_post) && club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_begun_settled(1));
    CHECK_EQ_U64(test, club_life_twins_text("Person wrote Band 02"), 1);
}

static void club_life_two_telegram_edit_after_the_approval_of_the_old_text(ctest_t *test) {
    CHECK(test, two_edit_or_approve(TWO_FIRST) && club_life_two[TWO_FIRST].is_good);
    CHECK(test, club_life_two_says(TWO_SECOND, "To change it, call withdraw, then edit, approve and schedule."));
    CHECK(test, club_life_withdraw(two_post) && club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Person wrote Band 02"));
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_begun_settled(1));
    CHECK_EQ_U64(test, club_life_twins_text("Person wrote Band 02"), 1);
}

static bool two_lost(uint8_t channel) {
    if (!two_open(channel)) return false;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    return club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && club_life_show(two_post);
}

static bool two_answer_differently(uint8_t channel) {
    static const char before[] = "\\u000apub ";
    char pub[TWO_PUB];
    char more[TWO_MORE];
    const char *place = two_lost(channel) ? strstr(club_life_reply(), before) : NULL;
    if (place == NULL) return false;
    (void)snprintf(pub, sizeof pub, "%.32s", place + strlen(before));
    (void)snprintf(more, sizeof more, ",\"outcome\":\"online\",\"message\":\"%s\"", two_numbers[channel]);
    club_life_two_ask(TWO_FIRST, "resolve", pub, more);
    club_life_two_ask(TWO_SECOND, "resolve", pub, ",\"outcome\":\"send_again\"");
    return club_life_two_at_once(TWO_FIRST);
}

static void two_settle_a_lost_post(ctest_t *test, uint8_t channel) {
    CHECK(test, two_answer_differently(channel));
    CHECK(test, club_life_two[TWO_FIRST].is_good && !club_life_two[TWO_SECOND].is_good);
    CHECK(test, club_life_two_says(TWO_SECOND, "it is known that this post is online, or somebody settled it already."));
    club_life_twins_well();
    CHECK(test, club_life_begun_settled(1));
    CHECK_EQ_U64(test, club_life_change.calls, TWO_CALLS);
}

static void two_plan_and_move(ctest_t *test, uint8_t channel) {
    CHECK(test, two_open(channel) && club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S) && club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(TWO_STEPS, false) && club_life_begun_settled(1));
}

static void club_life_two_telegram_approve_and_plan_twice(ctest_t *test) {
    two_approve_and_plan(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_two_telegram_approval_before_the_withdrawal(ctest_t *test) {
    two_approve_or_withdraw(test, CLUB_LIFE_TWINS_TELEGRAM, TWO_FIRST);
}

static void club_life_two_telegram_approval_after_the_withdrawal(ctest_t *test) {
    two_approve_or_withdraw(test, CLUB_LIFE_TWINS_TELEGRAM, TWO_SECOND);
}

static void club_life_two_telegram_two_answers_to_a_lost_post(ctest_t *test) {
    two_settle_a_lost_post(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_two_google_approval_before_the_withdrawal(ctest_t *test) {
    two_approve_or_withdraw(test, CLUB_LIFE_TWINS_GOOGLE, TWO_FIRST);
}

static void club_life_two_google_approval_after_the_withdrawal(ctest_t *test) {
    two_approve_or_withdraw(test, CLUB_LIFE_TWINS_GOOGLE, TWO_SECOND);
}

static void club_life_two_google_two_answers_to_a_lost_post(ctest_t *test) {
    two_settle_a_lost_post(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_two_facebook_approval_before_the_withdrawal(ctest_t *test) {
    two_approve_or_withdraw(test, CLUB_LIFE_TWINS_FACEBOOK, TWO_FIRST);
}

static void club_life_two_facebook_approval_after_the_withdrawal(ctest_t *test) {
    two_approve_or_withdraw(test, CLUB_LIFE_TWINS_FACEBOOK, TWO_SECOND);
}

static void club_life_two_facebook_two_answers_to_a_lost_post(ctest_t *test) {
    two_settle_a_lost_post(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_two_telegram_planned_while_the_event_moves(ctest_t *test) {
    two_plan_and_move(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_two_google_planned_while_the_event_moves(ctest_t *test) {
    two_plan_and_move(test, CLUB_LIFE_TWINS_GOOGLE);
}

CTEST_SUITE("club_life_two",
            {"telegram_approve_and_plan_twice", club_life_two_telegram_approve_and_plan_twice},
            {"telegram_approval_before_the_withdrawal", club_life_two_telegram_approval_before_the_withdrawal},
            {"telegram_approval_after_the_withdrawal", club_life_two_telegram_approval_after_the_withdrawal},
            {"telegram_two_answers_to_a_lost_post", club_life_two_telegram_two_answers_to_a_lost_post},
            {"google_approval_before_the_withdrawal", club_life_two_google_approval_before_the_withdrawal},
            {"google_approval_after_the_withdrawal", club_life_two_google_approval_after_the_withdrawal},
            {"google_two_answers_to_a_lost_post", club_life_two_google_two_answers_to_a_lost_post},
            {"facebook_approval_before_the_withdrawal", club_life_two_facebook_approval_before_the_withdrawal},
            {"facebook_approval_after_the_withdrawal", club_life_two_facebook_approval_after_the_withdrawal},
            {"facebook_two_answers_to_a_lost_post", club_life_two_facebook_two_answers_to_a_lost_post},
            {"telegram_planned_while_the_event_moves", club_life_two_telegram_planned_while_the_event_moves},
            {"google_planned_while_the_event_moves", club_life_two_google_planned_while_the_event_moves},
            {"telegram_edit_before_the_approval_of_the_old_text", club_life_two_telegram_edit_before_the_approval_of_the_old_text},
            {"telegram_edit_after_the_approval_of_the_old_text", club_life_two_telegram_edit_after_the_approval_of_the_old_text})
