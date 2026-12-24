#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/failed_words/failed_words.h"

static char failed_room[256];
static posting_content_state failed_content;
static const uint8_t failed_post[EDITORIAL_ID_BYTES] = {7};

static const char *failed_says(failed_words_case item) {
    posting_view_buf buf = {.data = failed_room, .cap = sizeof failed_room - 1u};
    memset(failed_room, 0, sizeof failed_room);
    failed_words_why(&buf, &item);
    return failed_room;
}

static void t_failed_words_repeat_what_was_told(ctest_t *test) {
    failed_words_case item = {.told = {"the picture is too large", 24}, .http_status = 400, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK_EQ_STR(test, failed_says(item), "the picture is too large");
}

static void t_failed_words_fall_back_to_who_and_status(ctest_t *test) {
    failed_words_case item = {.http_status = 422, .actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    CHECK_EQ_STR(test, failed_says(item), "the platform refused it with status 422");
    item.http_status = 0;
    CHECK_EQ_STR(test, failed_says(item), "it was refused, no reason was given");
    item.held_why = POSTING_APPROVAL_OLD_ONLINE;
    CHECK_EQ_STR(test, failed_says(item), "Simple did not send it; an older message of this post may still be online, and a new text is"
                                          " not sent beside it");
    item.held_why = 200;
    CHECK_EQ_STR(test, failed_says(item), "Simple did not send it, the reason is not known");
    item.actor = EDITORIAL_PUB_ACTOR_WORKER;
    CHECK_EQ_STR(test, failed_says(item), "the desk run ended without posting it");
    item.actor = EDITORIAL_PUB_ACTOR_PERSON;
    CHECK_EQ_STR(test, failed_says(item), "a person reported that it was not posted");
}

static bool failed_step(uint8_t state, const char *action, const char *todo) {
    lost_words_step step = failed_words_next(&failed_content, failed_post, state);
    return strcmp(step.action, action) == 0 && strstr(step.todo, todo) != NULL;
}

static void t_failed_words_tell_a_way_that_works_from_each_state(ctest_t *test) {
    CHECK(test, failed_step(EDITORIAL_POST_SCHEDULED_STATE, "withdraw", "withdraw it, call edit, approve it and schedule it again"));
    CHECK(test, failed_step(EDITORIAL_POST_DRAFT, "approve", "approve it and schedule it again"));
    CHECK(test, failed_step(EDITORIAL_POST_APPROVED_STATE, "schedule", "schedule it again"));
    CHECK(test, failed_step(EDITORIAL_POST_STALE_STATE, "edit", "call edit"));
}

static void t_failed_words_name_compose_when_no_rule_sends_the_event(ctest_t *test) {
    posting_content_post *post = &failed_content.posts[0];
    memcpy(post->post_id, failed_post, sizeof post->post_id);
    memcpy(post->lang, "en", sizeof post->lang);
    post->event_id[0] = 6;
    post->channel = 1;
    post->used = 1;
    post->state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK(test, failed_step(EDITORIAL_POST_SCHEDULED_STATE, "withdraw", "to post it all the same, write it with compose"));
    failed_content.places.routes[0] = (posting_route_row){.used = 1, .enabled = 1, .channel = 1, .kind_mask = 1, .lang = {'e', 'n'}};
    CHECK(test, failed_step(EDITORIAL_POST_SCHEDULED_STATE, "withdraw", "call edit, approve it and schedule it again"));
}

static void failed_send_is_lost(uint8_t state) {
    posting_content_pub *pub = &failed_content.pubs[0];
    memset(pub, 0, sizeof *pub);
    memcpy(pub->post_id, failed_post, EDITORIAL_ID_BYTES);
    pub->pub_id[0] = 9;
    pub->revision = 1;
    pub->due_utc = 1800000000;
    pub->state = state;
    pub->wait_reason = EDITORIAL_WAIT_UNKNOWN;
    pub->used = 1;
}

static void t_failed_words_settle_a_lost_answer_first(ctest_t *test) {
    memset(&failed_content, 0, sizeof failed_content);
    failed_send_is_lost(EDITORIAL_PUB_UNKNOWN_STATE);
    CHECK(test, failed_step(EDITORIAL_POST_SCHEDULED_STATE, "resolve", "call resolve; after that"));
    failed_send_is_lost(EDITORIAL_PUB_FAILED_STATE);
    CHECK(test, failed_step(EDITORIAL_POST_SCHEDULED_STATE, "withdraw", "call edit"));
}

CTEST_SUITE("failed_words",
            {"settle_a_lost_answer_first", t_failed_words_settle_a_lost_answer_first},
            {"repeat_what_was_told", t_failed_words_repeat_what_was_told},
            {"fall_back_to_who_and_status", t_failed_words_fall_back_to_who_and_status},
            {"tell_a_way_that_works_from_each_state", t_failed_words_tell_a_way_that_works_from_each_state},
            {"name_compose_when_no_rule_sends_the_event", t_failed_words_name_compose_when_no_rule_sends_the_event})
