#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/live_words/live_words.h"

static char live_room[512];

static const char *live_says(live_words_case item) {
    posting_view_buf buf = {.data = live_room, .cap = sizeof live_room - 1u};
    memset(live_room, 0, sizeof live_room);
    live_words_do(&buf, &item);
    return buf.overflow ? "" : live_room;
}

static const char *live_left_says(live_words_case item) {
    posting_view_buf buf = {.data = live_room, .cap = sizeof live_room - 1u};
    memset(live_room, 0, sizeof live_room);
    live_words_left_do(&buf, &item);
    return buf.overflow ? "" : live_room;
}

static void t_live_words_lead_to_the_new_version(ctest_t *test) {
    live_words_case item = {.reason = POSTING_ALERT_REASON_EVENT, .post_state = EDITORIAL_POST_DRAFT, .can_edit = 1};
    CHECK_EQ_STR(test, live_words_action(&item), "show");
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show, then approve it");
    item.post_state = EDITORIAL_POST_STALE_STATE;
    CHECK_EQ_STR(test, live_says(item), "look at it with show, call edit with the new text, then approve");
    item.is_kept = 1;
    CHECK_EQ_STR(test, live_says(item), "the text was kept: call show, choose a text, call edit with it, then approve");
    item.post_state = EDITORIAL_POST_APPROVED_STATE;
    CHECK_EQ_STR(test, live_says(item), "nothing, the new version is approved and replaces the old text by itself");
}

static void t_live_words_promise_nothing_after_a_change_that_did_not_arrive(ctest_t *test) {
    live_words_case item = {.reason = POSTING_ALERT_REASON_EVENT, .post_state = EDITORIAL_POST_SCHEDULED_STATE, .can_edit = 1, .is_ended = 1};
    CHECK_EQ_STR(test, live_says(item), "look at it with show, call edit with the new text, then approve");
    CHECK_EQ_STR(test, live_left_says(item), "look at it with show, call edit with the new text, then approve");
    item.post_state = EDITORIAL_POST_DRAFT;
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show, then approve it");
}

static void t_live_words_name_the_hand_only_when_nothing_else_works(ctest_t *test) {
    for (uint8_t reason = POSTING_ALERT_REASON_EVENT; reason <= POSTING_ALERT_REASON_EVENT_HIDDEN; reason++) {
        live_words_case item = {.reason = reason, .post_state = EDITORIAL_POST_STALE_STATE, .can_delete = 1};
        CHECK(test, strstr(live_says(item), "by hand") == NULL);
        CHECK(test, strstr(live_room, "call withdraw to take it down") != NULL);
        item.can_delete = 0;
        CHECK(test, strstr(live_says(item), "this channel cannot ") != NULL);
        CHECK(test, strstr(live_room, "remove it by hand in the channel and call withdraw") != NULL);
        CHECK_EQ_STR(test, live_words_action(&item), reason == POSTING_ALERT_REASON_EVENT ? "show" : "withdraw");
    }
}

static void t_live_words_leave_a_typed_number_to_the_hand(ctest_t *test) {
    live_words_case item = {.reason = POSTING_ALERT_REASON_EVENT, .post_state = EDITORIAL_POST_STALE_STATE, .can_delete = 1, .is_typed = 1};
    CHECK(test, strstr(live_says(item), "remove it by hand in the channel and call withdraw") != NULL);
    item.reason = POSTING_ALERT_REASON_EVENT_HIDDEN;
    CHECK(test, strstr(live_says(item), "Simple does not delete it; if it should not stay online, look first whether ") != NULL);
    CHECK(test, strstr(live_room, "because its number was typed by hand or found by a look") != NULL);
    CHECK(test, strstr(live_room, "remove it by hand in the channel and call withdraw") != NULL);
}

static void t_live_words_name_the_week_only_when_the_text_waits_for_it(ctest_t *test) {
    live_words_case item = {.post_state = EDITORIAL_POST_APPROVED_STATE, .can_edit = 1, .is_typed = 1};
    CHECK(test, strstr(live_left_says(item), "nothing yet; when the other posts of the week are approved, look first whether ") != NULL);
    item.is_soon = 1;
    CHECK_EQ_STR(test, live_left_says(item), "nothing yet; in a few minutes this alert says what to do");
    item.is_typed = 0;
    CHECK_EQ_STR(test, live_left_says(item), "nothing, the new version is approved and replaces the old text by itself");
}

static void t_live_words_look_first_whether_the_number_is_right(ctest_t *test) {
    posting_view_buf buf = {.data = live_room, .cap = sizeof live_room - 1u};
    live_words_case item = {.number = core_str_from_cstr("42"), .is_typed = 1};
    live_words_typed_step(&buf, &item, "");
    live_room[buf.used] = '\0';
    CHECK_EQ_STR(test, live_room, "look first whether message 42 is this post, because its number was typed by hand or found by a look; if it is not,"
                                  " leave that message alone and find this post on the channel. Then ");
}

static const char *live_match_says(live_words_match item, void (*put)(posting_view_buf *buf, const live_words_match *item)) {
    posting_view_buf buf = {.data = live_room, .cap = sizeof live_room - 1u};
    memset(live_room, 0, sizeof live_room);
    item.number = core_str_from_cstr("42");
    put(&buf, &item);
    return buf.overflow ? "" : live_room;
}

static void t_live_words_of_a_possible_match_say_what_was_found(ctest_t *test) {
    live_words_match item = {.text = core_str_from_cstr("Come")};
    CHECK_EQ_STR(test, live_match_says(item, live_words_found),
                 "a look found a message that may be this post; Simple does not know whether it is its own post, so it neither"
                 " changes nor deletes it message=42 begins=\"Come\"");
    item.is_cut = 1u;
    item.is_new_held = 1u;
    CHECK(test, strstr(live_match_says(item, live_words_found), " begins=\"Come...\"") != NULL);
    CHECK(test, strstr(live_room, "nor deletes it, and the new text was not sent message=42") != NULL);
    item.text = (core_str_t){NULL, 0};
    CHECK(test, strstr(live_match_says(item, live_words_found), "begins") == NULL);
}

static void t_live_words_of_a_possible_match_name_every_way(ctest_t *test) {
    live_words_match item = {0};
    CHECK(test, strstr(live_match_says(item, live_words_found_do), "look whether message 42 is this post: if it is, call resolve with") != NULL);
    CHECK(test, strstr(live_room, "if it is not, leave it alone and call resolve with outcome \"not_online\"") != NULL);
    CHECK(test, strstr(live_room, "delete it there by hand and call resolve with outcome \"not_online\"") != NULL);
    item.is_changed = 1u;
    CHECK(test, strstr(live_match_says(item, live_words_found_do), "if it is, correct it there by hand") != NULL);
    item.is_withdrawn = 1u;
    CHECK_EQ_STR(test, live_match_says(item, live_words_found_do),
                 "look whether message 42 is this post: it was withdrawn, so if the message is this post, delete it there by hand; if it is"
                 " not, leave it alone. Then call resolve with outcome \"not_online\"");
}

static void t_live_words_of_an_old_post_that_stayed(ctest_t *test) {
    static const char ways[] = "; it replaces the old text there; or call withdraw to take the old post down";
    live_words_case item = {.post_state = EDITORIAL_POST_DRAFT, .can_edit = 1, .can_delete = 1};
    CHECK(test, strstr(live_left_says(item), "look at it with show, then approve it") != NULL && strstr(live_room, ways) != NULL);
    item.post_state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK_EQ_STR(test, live_left_says(item), "nothing, the new version is approved and replaces the old text by itself");
    item.can_edit = 0;
    CHECK(test, strstr(live_left_says(item), "this channel cannot change a post that is online; if its text is wrong, ") != NULL);
    item.is_moved = 1;
    CHECK(test, strstr(live_left_says(item), "this channel has another destination since then, so Simple cannot change the old post; if its") != NULL);
    item.is_moved = 2;
    CHECK(test, strstr(live_left_says(item), "Simple no longer knows where this message was sent, so Simple cannot change the old post; if") != NULL);
    CHECK(test, strstr(live_room, "this channel cannot change a post") == NULL);
    CHECK_EQ_STR(test, live_words_left(true), "two posts are online: this old one and the new one");
    CHECK_EQ_STR(test, live_words_left(false), "Simple has changed nothing: the old post is still online, so the new text was not sent");
}

static void t_live_words_leave_a_good_post_online_after_the_start(ctest_t *test) {
    live_words_case item = {.reason = 1, .post_state = EDITORIAL_POST_APPROVED_STATE, .can_delete = 1, .is_begun = 1};
    CHECK_EQ_STR(test, live_left_says(item), "the new text can not go out any more, because the event has begun; if the text online is wrong, correct it"
                                             " there by hand, or call withdraw to take the post down; otherwise this row ends with the event");
    item.can_delete = 0;
    CHECK(test, strstr(live_left_says(item), "correct it there by hand, or delete it there by hand and call withdraw; otherwise") != NULL);
}

static void t_live_words_cover_only_a_changed_event(ctest_t *test) {
    CHECK(test, live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT));
    CHECK(test, live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT_HIDDEN));
    CHECK(test, live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_CHANGE_REFUSED));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_CANNOT_DELETE + 1u));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_DELETE_REFUSED));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_ADDRESS));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, 1u));
    CHECK(test, !live_words_covers(POSTING_ALERT_POST_MISSED, POSTING_ALERT_REASON_EVENT));
}

static void t_live_words_a_refused_change_leads_to_a_new_post(ctest_t *test) {
    live_words_case item = {.reason = POSTING_ALERT_REASON_CHANGE_REFUSED, .can_delete = 1};
    live_words_case moved = {.reason = POSTING_ALERT_REASON_PLACE_MOVED, .can_edit = 1, .can_delete = 1};
    CHECK_EQ_STR(test, live_words_action(&moved), "withdraw");
    CHECK_EQ_STR(test, live_says(moved), "delete it there by hand, then call withdraw: that closes it");
    CHECK_EQ_STR(test, live_words_action(&item), "withdraw");
    CHECK_EQ_STR(test, live_says(item), "call withdraw to take it down, then edit, approve and schedule it: it goes out as a new post");
    item.can_delete = 0;
    CHECK(test, strstr(live_says(item), "delete it there by hand and call withdraw, then edit, approve and schedule it") != NULL);
    item.is_begun = 1;
    CHECK_EQ_STR(test, live_words_action(&item), "show");
    CHECK_EQ_STR(test, live_says(item), "Simple cannot change this post; if its text is wrong, correct it there by hand");
}

static void t_live_words_a_refused_change_is_tried_again_in_place(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_STALE_STATE};
    live_words_case item = {.reason = POSTING_ALERT_REASON_CHANGE_REFUSED, .can_edit = 1, .can_delete = 1};
    for (size_t index = 0; index < sizeof STATES / sizeof STATES[0]; index++) {
        item.post_state = STATES[index];
        item.is_begun = index % 2u == 0u ? 1u : 0u;
        CHECK_EQ_STR(test, live_words_action(&item), "show");
        CHECK_EQ_STR(test, live_says(item), "look at it with show, call edit with the new text, then approve");
    }
    item.post_state = EDITORIAL_POST_DRAFT;
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show, then approve it");
}

CTEST_SUITE("live_words",
            {"leave_a_good_post_online_after_the_start", t_live_words_leave_a_good_post_online_after_the_start},
            {"promise_nothing_after_a_change_that_did_not_arrive", t_live_words_promise_nothing_after_a_change_that_did_not_arrive},
            {"lead_to_the_new_version", t_live_words_lead_to_the_new_version},
            {"name_the_hand_only_when_nothing_else_works", t_live_words_name_the_hand_only_when_nothing_else_works},
            {"leave_a_typed_number_to_the_hand", t_live_words_leave_a_typed_number_to_the_hand},
            {"name_the_week_only_when_the_text_waits_for_it", t_live_words_name_the_week_only_when_the_text_waits_for_it},
            {"look_first_whether_the_number_is_right", t_live_words_look_first_whether_the_number_is_right},
            {"of_a_possible_match_say_what_was_found", t_live_words_of_a_possible_match_say_what_was_found},
            {"of_a_possible_match_name_every_way", t_live_words_of_a_possible_match_name_every_way},
            {"of_an_old_post_that_stayed", t_live_words_of_an_old_post_that_stayed},
            {"cover_only_a_changed_event", t_live_words_cover_only_a_changed_event},
            {"a_refused_change_leads_to_a_new_post", t_live_words_a_refused_change_leads_to_a_new_post},
            {"a_refused_change_is_tried_again_in_place", t_live_words_a_refused_change_is_tried_again_in_place})
