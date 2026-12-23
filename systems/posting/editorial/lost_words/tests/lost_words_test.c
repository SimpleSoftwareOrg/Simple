#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/lost_words/lost_words.h"

enum { LOST_MOVED = 7, LOST_CONTENT = 10, LOST_SETUP = 15 };

static posting_content_state lost_content;
static char lost_room[1024];
static const uint8_t lost_post[EDITORIAL_ID_BYTES] = {5};

static void lost_open(uint8_t why) {
    posting_content_post *post = &lost_content.posts[0];
    memset(&lost_content, 0, sizeof lost_content);
    memcpy(post->post_id, lost_post, EDITORIAL_ID_BYTES);
    post->event_id[0] = 6;
    post->event_start_utc = 1800093600;
    post->earlier_why = why;
    post->used = 1;
}

static void lost_event(int64_t start_utc) {
    posting_content_event *event = &lost_content.events[0];
    event->event_id[0] = 6;
    event->start_utc = start_utc;
    event->has_core = 1;
    event->used = 1;
}

static const char *lost_says(uint8_t stale_reason) {
    posting_view_buf buf = {.data = lost_room, .cap = sizeof lost_room - 1u};
    lost_words_plan plan = {.content = &lost_content, .post_id = lost_post, .approved_start_utc = 1800007200,
                            .stale_reason = stale_reason};
    memset(lost_room, 0, sizeof lost_room);
    lost_words_why(&buf, &plan);
    return lost_room;
}

static void t_lost_words_name_the_approved_and_the_new_time(ctest_t *test) {
    lost_open(LOST_MOVED);
    lost_event(1800093600);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_CHANGED),
                 "the event was moved from start_utc 1800007200 to start_utc 1800093600 after this post was written.");
}

static void t_lost_words_say_why_without_what_to_do(ctest_t *test) {
    lost_open(LOST_CONTENT);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_CHANGED),
                 "a picture, the event's title or its end is no longer the approved one.");
}

static void t_lost_words_fall_back_to_the_reason_of_the_post(ctest_t *test) {
    lost_open(0);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_CHANGED), "the event, a picture or a setting changed after the approval.");
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_CHANNEL_DISABLED), "the channel was taken out of use.");
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_PERSON_EDITS), "a person writes a new text.");
    CHECK_EQ_STR(test, lost_says(200), "the approval no longer counts.");
    lost_open(LOST_MOVED);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_REMOVED), "the event is no longer in the calendar.");
    memset(&lost_content, 0, sizeof lost_content);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_RULE_CHANGED), "a rule of the plan changed after the approval.");
}

static void t_lost_words_say_that_the_event_was_hidden_or_completed(ctest_t *test) {
    lost_open(POSTING_APPROVAL_EVENT_NOT_PUBLIC);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_WITHHELD),
                 "its event was hidden in the calendar after a person had approved it, so Simple stopped this post.");
    lost_open(POSTING_APPROVAL_EVENT_OVER);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_WITHHELD),
                 "its event was set to completed in the calendar after a person had approved it, so Simple stopped this post.");
    memset(&lost_content, 0, sizeof lost_content);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_WITHHELD),
                 "its event was no longer published in the calendar after a person had approved it, so Simple stopped this post.");
}

static bool lost_step(uint8_t state, const char *action, const char *todo) {
    lost_words_step step = lost_words_next(&lost_content, lost_post, state);
    return strcmp(step.action, action) == 0 && strstr(step.todo, todo) != NULL;
}

static void t_lost_words_name_the_next_step(ctest_t *test) {
    lost_open(LOST_CONTENT);
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "edit", "call edit, approve it and schedule it again"));
    CHECK(test, lost_step(EDITORIAL_POST_DRAFT, "approve", "approve it and schedule it again"));
    CHECK(test, lost_step(EDITORIAL_POST_APPROVED_STATE, "schedule", "schedule it again with at=now"));
}

static void t_lost_words_send_no_approved_post_of_a_moved_event(ctest_t *test) {
    posting_content_post *post = &lost_content.posts[0];
    lost_open(0);
    lost_event(1800097200);
    lost_content.events[0].status = POSTING_CONTENT_STATUS_PUBLISHED;
    post->state = EDITORIAL_POST_APPROVED_STATE;
    CHECK(test, lost_step(EDITORIAL_POST_APPROVED_STATE, "withdraw", "withdraw it, call edit, approve it and schedule it again"));
    lost_content.events[0].start_utc = 1800093600;
    CHECK(test, lost_step(EDITORIAL_POST_APPROVED_STATE, "schedule", "schedule it again"));
}

static void t_lost_words_ask_for_an_approval_when_a_setting_changed(ctest_t *test) {
    posting_content_post *post = &lost_content.posts[0];
    lost_open(LOST_SETUP);
    post->state = EDITORIAL_POST_STALE_STATE;
    post->lost_why = LOST_SETUP;
    post->channel = 1;
    memcpy(post->lang, "en", sizeof post->lang);
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "withdraw", "write it with compose"));
    lost_content.places.routes[0] = (posting_route_row){.used = 1, .enabled = 1, .channel = 1, .kind_mask = 1, .lang = {'e', 'n'}};
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "approve", "then approve it and schedule it again"));
}

static void lost_send_is_lost(uint8_t state) {
    posting_content_pub *pub = &lost_content.pubs[0];
    memset(pub, 0, sizeof *pub);
    memcpy(pub->post_id, lost_post, EDITORIAL_ID_BYTES);
    pub->pub_id[0] = 9;
    pub->revision = 1;
    pub->due_utc = 1800000000;
    pub->state = state;
    pub->wait_reason = EDITORIAL_WAIT_UNKNOWN;
    pub->used = 1;
}

static void t_lost_words_lead_a_draft_of_another_date_to_edit(ctest_t *test) {
    lost_open(LOST_MOVED);
    lost_event(1800007200);
    lost_content.posts[0].state = EDITORIAL_POST_DRAFT;
    lost_content.events[0].status = POSTING_CONTENT_STATUS_PUBLISHED;
    CHECK(test, lost_step(EDITORIAL_POST_DRAFT, "edit", "call edit, approve it"));
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_CHANGED),
                 "the event was moved from start_utc 1800093600 to start_utc 1800007200 after this post was written.");
    lost_event(1800093600);
    CHECK(test, lost_step(EDITORIAL_POST_DRAFT, "approve", "approve it and schedule it again"));
}

static void t_lost_words_settle_a_lost_answer_first(ctest_t *test) {
    static const uint8_t states[3] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE};
    lost_open(LOST_MOVED);
    lost_send_is_lost(EDITORIAL_PUB_WAITS_PERSON_STATE);
    for (uint32_t index = 0; index < 3u; index++) {
        lost_words_step step = lost_words_next(&lost_content, lost_post, states[index]);
        CHECK_EQ_STR(test, step.action, "resolve");
        CHECK(test, strstr(step.todo, "look whether this post is online and call resolve; after that") != NULL);
        CHECK(test, step.pub_id != NULL && step.pub_id[0] == 9);
    }
    lost_send_is_lost(EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "edit", "call edit"));
    CHECK(test, lost_words_next(&lost_content, lost_post, EDITORIAL_POST_STALE_STATE).pub_id == NULL);
}

static void t_lost_words_replace_a_post_the_channel_cannot_change(ctest_t *test) {
    lost_open(0);
    lost_content.posts[0].channel = 1;
    lost_content.posts[0].older_live = 1;
    lost_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.flags = EDITORIAL_CHAN_CAN_DELETE, .mode = EDITORIAL_MODE_API}};
    lost_event(1800093600);
    lost_content.events[0].status = POSTING_CONTENT_STATUS_PUBLISHED;
    CHECK(test, lost_step(EDITORIAL_POST_APPROVED_STATE, "withdraw",
                          "call withdraw (if an alert then says that the old post is still online, do what it says first), then edit"));
    CHECK(test, lost_step(EDITORIAL_POST_DRAFT, "withdraw", "if its text is right, reject the new one"));
}

static void t_lost_words_ask_for_a_missing_number_first(ctest_t *test) {
    lost_words_step step;
    lost_open(LOST_MOVED);
    lost_send_is_lost(EDITORIAL_PUB_LIVE_STATE);
    lost_content.pubs[0].mode = EDITORIAL_MODE_API;
    lost_content.posts[0].channel = 1;
    lost_content.posts[0].state = EDITORIAL_POST_DRAFT;
    lost_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.flags = EDITORIAL_CHAN_CAN_EDIT}};
    step = lost_words_settle(&lost_content, lost_post);
    CHECK(test, step.pub_id != NULL && step.pub_id[0] == 9 && strcmp(step.action, "resolve") == 0);
    CHECK(test, step.todo != NULL && strstr(step.todo, "Simple does not know its number: call resolve") != NULL);
    lost_content.pubs[0].remote_id_bytes = 2;
    CHECK(test, lost_words_settle(&lost_content, lost_post).pub_id == NULL);
}

static void t_lost_words_ask_first_whose_message_a_look_found(ctest_t *test) {
    static const uint8_t states[3] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE};
    lost_open(0);
    lost_send_is_lost(EDITORIAL_PUB_LIVE_STATE);
    lost_content.posts[0].channel = 1;
    lost_content.posts[0].older_live = 1;
    lost_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.flags = EDITORIAL_CHAN_CAN_EDIT, .mode = EDITORIAL_MODE_API}};
    lost_content.pubs[0].remote_id_bytes = 2;
    lost_content.pubs[0].is_match = 1;
    for (uint32_t index = 0; index < 3u; index++) {
        lost_words_step step = lost_words_next(&lost_content, lost_post, states[index]);
        CHECK_EQ_STR(test, step.action, "resolve");
        CHECK(test, strstr(step.todo, "a look found a message that may be this post") != NULL);
        CHECK(test, step.pub_id != NULL && step.pub_id[0] == 9);
    }
    lost_content.pubs[0].is_match = 0;
    CHECK(test, lost_words_settle(&lost_content, lost_post).pub_id == NULL);
}

CTEST_SUITE("lost_words",
            {"ask_first_whose_message_a_look_found", t_lost_words_ask_first_whose_message_a_look_found},
            {"replace_a_post_the_channel_cannot_change", t_lost_words_replace_a_post_the_channel_cannot_change},
            {"ask_for_a_missing_number_first", t_lost_words_ask_for_a_missing_number_first},
            {"lead_a_draft_of_another_date_to_edit", t_lost_words_lead_a_draft_of_another_date_to_edit},
            {"settle_a_lost_answer_first", t_lost_words_settle_a_lost_answer_first},
            {"name_the_approved_and_the_new_time", t_lost_words_name_the_approved_and_the_new_time},
            {"say_why_without_what_to_do", t_lost_words_say_why_without_what_to_do},
            {"fall_back_to_the_reason_of_the_post", t_lost_words_fall_back_to_the_reason_of_the_post},
            {"send_no_approved_post_of_a_moved_event", t_lost_words_send_no_approved_post_of_a_moved_event},
            {"say_that_the_event_was_hidden_or_completed", t_lost_words_say_that_the_event_was_hidden_or_completed},
            {"name_the_next_step", t_lost_words_name_the_next_step},
            {"ask_for_an_approval_when_a_setting_changed", t_lost_words_ask_for_an_approval_when_a_setting_changed})
