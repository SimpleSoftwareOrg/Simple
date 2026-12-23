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
    CHECK_EQ_STR(test, lost_says(200), "the approval no longer counts.");
    lost_open(LOST_MOVED);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_REMOVED), "the event is no longer in the calendar.");
    memset(&lost_content, 0, sizeof lost_content);
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_RULE_CHANGED), "a rule of the plan changed after the approval.");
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

CTEST_SUITE("lost_words",
            {"name_the_approved_and_the_new_time", t_lost_words_name_the_approved_and_the_new_time},
            {"say_why_without_what_to_do", t_lost_words_say_why_without_what_to_do},
            {"fall_back_to_the_reason_of_the_post", t_lost_words_fall_back_to_the_reason_of_the_post},
            {"name_the_next_step", t_lost_words_name_the_next_step},
            {"ask_for_an_approval_when_a_setting_changed", t_lost_words_ask_for_an_approval_when_a_setting_changed})
