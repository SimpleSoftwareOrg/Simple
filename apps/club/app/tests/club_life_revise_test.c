#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { REVISE_SETTLE_S = 1200, REVISE_OVER_S = 129600, REVISE_STEPS = 6, REVISE_ARGUMENTS = 256, REVISE_HASH = 65, REVISE_DIGITS = 64 };

static const char revise_text[] = "Person wrote Band 02";
static const char revise_other[] = "Another person wrote Band 02";
static char revise_post[CLUB_LIFE_POST_CHARS];
static char revise_arguments[REVISE_ARGUMENTS];

static void revise_live(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, revise_post));
}

static void revise_ends(ctest_t *test, const char *text, uint32_t edits) {
    CHECK(test, club_life_begun_settled(1) && club_life_twins_calm());
    CHECK_EQ_U64(test, club_life_twins_text(text), 1);
    CHECK_EQ_U64(test, club_life_begun_edits(), edits);
}

static bool revise_reject(void) {
    (void)snprintf(revise_arguments, sizeof revise_arguments, "\"action\":\"reject\",\"post_id\":\"%s\"", revise_post);
    return club_life_call("posting", revise_arguments);
}

static bool revise_hash(char hash[REVISE_HASH]) {
    const char *place = club_life_show(revise_post) ? strstr(club_life_reply(), "content_hash: ") : NULL;
    if (place == NULL) return false;
    (void)snprintf(hash, REVISE_HASH, "%s", place + strlen("content_hash: "));
    return strspn(hash, "0123456789abcdef") == REVISE_DIGITS;
}

static bool revise_approve(const char *hash) {
    (void)snprintf(revise_arguments, sizeof revise_arguments, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                   revise_post, hash);
    return club_life_call("posting", revise_arguments);
}

static void revise_in_place(ctest_t *test, uint8_t channel) {
    revise_live(test, channel);
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_text) && club_life_pass(REVISE_SETTLE_S));
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
    CHECK(test, club_life_told("\"action\":\"waiting\"", revise_post) && club_life_approve(revise_post));
    revise_ends(test, revise_text, 1);
}

static void revise_rejected(ctest_t *test, uint8_t channel) {
    revise_live(test, channel);
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_other) && revise_reject());
    CHECK(test, club_life_begun_settled(1) && club_life_twins_calm());
    CHECK_EQ_U64(test, club_life_twins_text(revise_other), 0);
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, revise_text));
    revise_ends(test, revise_text, 1);
}

static void revise_two_people(ctest_t *test, uint8_t channel) {
    char seen[REVISE_HASH];
    revise_live(test, channel);
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_other) && revise_hash(seen));
    club_life_be("caller06");
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_text));
    club_life_be("caller01");
    CHECK(test, !revise_approve(seen));
    (void)fprintf(stderr, "@@ loser reads: %.700s\n", club_life_reply());
    CHECK(test, strstr(club_life_reply(), "show") != NULL);
    club_life_be("caller06");
    CHECK(test, club_life_approve(revise_post));
    club_life_be("caller01");
    revise_ends(test, revise_text, 1);
}

static void revise_event_moves(ctest_t *test, uint8_t channel) {
    revise_live(test, channel);
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_text) && club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_begun_edits() == 0u);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", revise_post), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, revise_text) && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "kept: a person wrote"));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK) && club_life_advice_follow_all(REVISE_STEPS, false));
    revise_ends(test, revise_text, 1);
}

static bool revise_moved_while_a_draft_waits(void) {
    if (!club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_text) || !club_life_twins_move(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_pass(REVISE_SETTLE_S);
}

static void revise_rejected_after_the_event_moved(ctest_t *test, uint8_t channel) {
    revise_live(test, channel);
    CHECK(test, revise_moved_while_a_draft_waits() && !revise_reject());
    CHECK(test, strstr(club_life_reply(), "Not rejected: this draft is stale, so it does not go out") != NULL);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", revise_post), 1);
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, revise_other) && revise_reject() && club_life_pass(REVISE_SETTLE_S));
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", revise_post), 1);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "the old text is still online"));
    CHECK(test, club_life_begun_go_to(REVISE_OVER_S) && club_life_twins_calm());
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
}

static void club_life_revise_telegram_an_edit_changes_the_message_in_place(ctest_t *test) {
    revise_in_place(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_revise_google_an_edit_changes_the_message_in_place(ctest_t *test) {
    revise_in_place(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_revise_facebook_an_edit_changes_the_message_in_place(ctest_t *test) {
    revise_in_place(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_revise_telegram_a_rejected_draft_leaves_the_old_text(ctest_t *test) {
    revise_rejected(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_revise_google_a_rejected_draft_leaves_the_old_text(ctest_t *test) {
    revise_rejected(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_revise_telegram_the_second_of_two_people_wins_and_the_first_is_told(ctest_t *test) {
    revise_two_people(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_revise_telegram_a_moved_event_keeps_the_waiting_text(ctest_t *test) {
    revise_event_moves(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_revise_google_a_moved_event_keeps_the_waiting_text(ctest_t *test) {
    revise_event_moves(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_revise_telegram_a_draft_rejected_after_a_move_leaves_one_alert(ctest_t *test) {
    revise_rejected_after_the_event_moved(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_revise_google_a_draft_rejected_after_a_move_leaves_one_alert(ctest_t *test) {
    revise_rejected_after_the_event_moved(test, CLUB_LIFE_TWINS_GOOGLE);
}

CTEST_SUITE("club_life_revise",
            {"telegram_an_edit_changes_the_message_in_place", club_life_revise_telegram_an_edit_changes_the_message_in_place},
            {"google_an_edit_changes_the_message_in_place", club_life_revise_google_an_edit_changes_the_message_in_place},
            {"facebook_an_edit_changes_the_message_in_place", club_life_revise_facebook_an_edit_changes_the_message_in_place},
            {"telegram_a_rejected_draft_leaves_the_old_text", club_life_revise_telegram_a_rejected_draft_leaves_the_old_text},
            {"google_a_rejected_draft_leaves_the_old_text", club_life_revise_google_a_rejected_draft_leaves_the_old_text},
            {"telegram_the_second_of_two_people_wins_and_the_first_is_told", club_life_revise_telegram_the_second_of_two_people_wins_and_the_first_is_told},
            {"telegram_a_moved_event_keeps_the_waiting_text", club_life_revise_telegram_a_moved_event_keeps_the_waiting_text},
            {"google_a_moved_event_keeps_the_waiting_text", club_life_revise_google_a_moved_event_keeps_the_waiting_text},
            {"telegram_a_draft_rejected_after_a_move_leaves_one_alert", club_life_revise_telegram_a_draft_rejected_after_a_move_leaves_one_alert},
            {"google_a_draft_rejected_after_a_move_leaves_one_alert", club_life_revise_google_a_draft_rejected_after_a_move_leaves_one_alert})
