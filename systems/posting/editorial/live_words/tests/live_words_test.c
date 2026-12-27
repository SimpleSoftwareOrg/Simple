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
    live_words_case item = {.reason = POSTING_ALERT_REASON_EVENT, .post_state = EDITORIAL_POST_DRAFT, .can_edit = 1,
                            .approve_verdict = LIVE_WORDS_APPROVE_TAKES};
    CHECK_EQ_STR(test, live_words_action(&item), "show");
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show, then approve it");
    item.approve_verdict = LIVE_WORDS_APPROVE_NOT_ASKED;
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show");
    item.approve_verdict = LIVE_WORDS_APPROVE_REFUSES;
    CHECK_EQ_STR(test, live_says(item), "look at it with show; `approve` refuses this post now, and show says why");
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
    item.approve_verdict = LIVE_WORDS_APPROVE_TAKES;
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
    CHECK(test, strstr(live_room, "because its number was typed by hand") != NULL);
    CHECK(test, strstr(live_room, "remove it by hand in the channel and call withdraw") != NULL);
}

static void t_live_words_look_first_whether_the_number_is_right(ctest_t *test) {
    posting_view_buf buf = {.data = live_room, .cap = sizeof live_room - 1u};
    live_words_case item = {.number = core_str_from_cstr("42"), .is_typed = 1};
    live_words_typed_step(&buf, &item, "");
    live_room[buf.used] = '\0';
    CHECK_EQ_STR(test, live_room, "look first whether message 42 is this post, because its number was typed by hand; if it is not, leave that"
                                  " message alone and find this post on the channel. Then ");
}

static void t_live_words_of_an_old_post_that_stayed(ctest_t *test) {
    static const char ways[] = "; it replaces the old text there; or call withdraw to take the old post down";
    live_words_case item = {.post_state = EDITORIAL_POST_DRAFT, .can_edit = 1, .can_delete = 1,
                            .approve_verdict = LIVE_WORDS_APPROVE_TAKES};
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

static void t_live_words_promise_no_change_of_a_withdrawn_post(ctest_t *test) {
    static const char step[] = "the new text is for a new post, so Simple does not change the old post; if its text is wrong, remove it by"
                               " hand in the channel and call withdraw, then do what its answer says, then edit, approve and schedule it:"
                               " it goes out as a new post";
    live_words_case item = {.post_state = EDITORIAL_POST_APPROVED_STATE, .can_edit = 1, .can_delete = 1, .is_withdrawn = 1, .is_apart = 1};
    CHECK_EQ_STR(test, live_left_says(item), step);
    CHECK_EQ_STR(test, live_words_left_action(&item), "withdraw");
    item.is_begun = 1;
    CHECK(test, strstr(live_left_says(item), "the new text can not go out any more, because the event has begun; ") != NULL);
    CHECK_EQ_STR(test, live_words_left_action(&item), "show");
    item = (live_words_case){.post_state = EDITORIAL_POST_DRAFT, .can_edit = 1, .can_delete = 1, .is_withdrawn = 1,
                             .approve_verdict = LIVE_WORDS_APPROVE_TAKES};
    CHECK_EQ_STR(test, live_left_says(item), "a new version is ready: look at it with show, then approve it");
    item = (live_words_case){.post_state = EDITORIAL_POST_APPROVED_STATE, .can_edit = 1, .can_delete = 1};
    CHECK_EQ_STR(test, live_words_left_action(&item), "show");
}

static void t_live_words_leave_a_good_post_online_after_the_start(ctest_t *test) {
    live_words_case item = {.reason = 1, .post_state = EDITORIAL_POST_APPROVED_STATE, .can_delete = 1, .is_begun = 1};
    CHECK_EQ_STR(test, live_left_says(item), "the new text can not go out any more, because the event has begun; if the text online is wrong, correct it"
                                             " there by hand, or call withdraw to take the post down; otherwise this row ends with the event");
    item.can_delete = 0;
    CHECK(test, strstr(live_left_says(item), "correct it there by hand, or delete it there by hand, call withdraw and do what its answer says;"
                                             " otherwise") != NULL);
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
    CHECK_EQ_STR(test, live_says(moved), "delete it there by hand, then call withdraw, then do what its answer says");
    moved.can_delete = 0;
    moved.is_moved = 1;
    CHECK_EQ_STR(test, live_says(moved), "delete it there by hand, then call withdraw, then do what its answer says");
    CHECK_EQ_STR(test, live_words_action(&item), "withdraw");
    CHECK_EQ_STR(test, live_says(item), "call withdraw to take it down, then edit, approve and schedule it: it goes out as a new post");
    item.can_delete = 0;
    CHECK(test, strstr(live_says(item), "delete it there by hand and call withdraw, then do what its answer says, then edit, approve and schedule it") != NULL);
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
    item.approve_verdict = LIVE_WORDS_APPROVE_TAKES;
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show, then approve it");
}

CTEST_SUITE("live_words",
            {"leave_a_good_post_online_after_the_start", t_live_words_leave_a_good_post_online_after_the_start},
            {"promise_nothing_after_a_change_that_did_not_arrive", t_live_words_promise_nothing_after_a_change_that_did_not_arrive},
            {"lead_to_the_new_version", t_live_words_lead_to_the_new_version},
            {"name_the_hand_only_when_nothing_else_works", t_live_words_name_the_hand_only_when_nothing_else_works},
            {"leave_a_typed_number_to_the_hand", t_live_words_leave_a_typed_number_to_the_hand},
            {"look_first_whether_the_number_is_right", t_live_words_look_first_whether_the_number_is_right},
            {"of_an_old_post_that_stayed", t_live_words_of_an_old_post_that_stayed},
            {"promise_no_change_of_a_withdrawn_post", t_live_words_promise_no_change_of_a_withdrawn_post},
            {"cover_only_a_changed_event", t_live_words_cover_only_a_changed_event},
            {"a_refused_change_leads_to_a_new_post", t_live_words_a_refused_change_leads_to_a_new_post},
            {"a_refused_change_is_tried_again_in_place", t_live_words_a_refused_change_is_tried_again_in_place})
