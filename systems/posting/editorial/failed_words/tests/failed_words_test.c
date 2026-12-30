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

static void t_failed_words_leave_the_step_out_of_the_reason(ctest_t *test) {
    failed_words_case item = {.actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    item.told = core_str_from_cstr("not sent: its time passed too long ago; to send it, schedule it again");
    CHECK_EQ_STR(test, failed_says(item), "its time passed too long ago");
    item.told = core_str_from_cstr("not sent: its time passed too long ago");
    CHECK_EQ_STR(test, failed_says(item), "not sent: its time passed too long ago");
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

static failed_words_way failed_goes(uint8_t state, const char *told) {
    return failed_words_way_of(&failed_content, failed_post, state, core_str_from_cstr(told));
}

static void t_failed_words_name_the_ways_that_send_again(ctest_t *test) {
    memset(&failed_content, 0, sizeof failed_content);
    CHECK(test, failed_goes(EDITORIAL_POST_SCHEDULED_STATE,
                            failed_words_next(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE).todo) == FAILED_WORDS_SEND_AGAIN);
    CHECK(test, failed_goes(EDITORIAL_POST_SCHEDULED_STATE,
                            failed_words_next_shown(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE).todo) == FAILED_WORDS_SEND_AGAIN);
    CHECK(test, failed_goes(EDITORIAL_POST_SCHEDULED_STATE, "in other words") == FAILED_WORDS_OTHER_WAY);
    CHECK(test, failed_goes(EDITORIAL_POST_APPROVED_STATE, "schedule it again") == FAILED_WORDS_OTHER_WAY);
}

static void t_failed_words_know_that_the_old_message_is_online(ctest_t *test) {
    memset(&failed_content, 0, sizeof failed_content);
    failed_content.posts[0] = (posting_content_post){.used = 1, .channel = 1, .state = EDITORIAL_POST_SCHEDULED_STATE, .is_live = 1};
    memcpy(failed_content.posts[0].post_id, failed_post, sizeof failed_post);
    CHECK(test, failed_goes(EDITORIAL_POST_SCHEDULED_STATE, "whatever the alert says") == FAILED_WORDS_SEND_AGAIN_ONLINE);
    CHECK(test, failed_goes(EDITORIAL_POST_DRAFT, "whatever the alert says") == FAILED_WORDS_OTHER_WAY);
    failed_content.posts[0].is_live = 0;
    CHECK(test, failed_goes(EDITORIAL_POST_SCHEDULED_STATE, failed_words_next(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE).todo) ==
                    FAILED_WORDS_OTHER_WAY);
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

static void t_failed_words_shown_omits_look_with_show(ctest_t *test) {
    lost_words_step step;
    memset(&failed_content, 0, sizeof failed_content);
    step = failed_words_next_shown(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_STR(test, step.action, "withdraw");
    CHECK_EQ_STR(test, step.todo, "withdraw it, call edit, approve it and schedule it again; or only withdraw it");
    failed_content.posts[0] = (posting_content_post){.channel = 1, .used = 1, .state = EDITORIAL_POST_SCHEDULED_STATE};
    memcpy(failed_content.posts[0].post_id, failed_post, EDITORIAL_ID_BYTES);
    memcpy(failed_content.posts[0].lang, "en", 2u);
    failed_content.posts[0].event_id[0] = 6;
    step = failed_words_next_shown(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_STR(test, step.todo, "withdraw it; to post it all the same, write it with compose");
    failed_send_is_lost(EDITORIAL_PUB_UNKNOWN_STATE);
    step = failed_words_next_shown(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_STR(test, step.action, "resolve");
    CHECK(test, strstr(step.todo, "call resolve; after that") != NULL);
    memset(&failed_content, 0, sizeof failed_content);
    step = failed_words_next_shown(&failed_content, failed_post, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_STR(test, step.action, "schedule");
    CHECK(test, strstr(step.todo, "look at it with show") == NULL);
}

static void t_failed_words_shown_for_online_post(ctest_t *test) {
    lost_words_step step;
    memset(&failed_content, 0, sizeof failed_content);
    failed_content.posts[0] = (posting_content_post){.channel = 1, .used = 1, .state = EDITORIAL_POST_SCHEDULED_STATE};
    memcpy(failed_content.posts[0].post_id, failed_post, EDITORIAL_ID_BYTES);
    failed_content.pubs[0] = (posting_content_pub){.used = 1, .revision = 1, .channel = 1, .state = POSTING_BOOK_PUB_LIVE};
    memcpy(failed_content.pubs[0].post_id, failed_post, EDITORIAL_ID_BYTES);
    failed_content.pubs[0].pub_id[0] = 4;
    step = failed_words_next(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK(test, strstr(step.todo, "look at it with show, then withdraw it, which takes back") != NULL);
    step = failed_words_next_shown(&failed_content, failed_post, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_STR(test, step.todo, "withdraw it, which takes back the post that is online, call edit, approve it and"
                                  " schedule it again");
}

static char failed_show_room[256];

static void t_failed_words_put_show_says_not_sent_once(ctest_t *test) {
    posting_view_buf buf = {.data = failed_show_room, .cap = sizeof failed_show_room - 1u};
    const lost_words_step step = {.action = "edit", .todo = "call edit"};
    failed_words_case item = {.actor = EDITORIAL_PUB_ACTOR_SYSTEM};
    item.told = core_str_from_cstr("not sent: its time passed too long ago; to send it, schedule it again");
    memset(failed_show_room, 0, sizeof failed_show_room);
    failed_words_put_show(&buf, &item, &step);
    CHECK_EQ_STR(test, failed_show_room, "not sent: its time passed too long ago\ndo: call edit\n");
}

static void t_failed_words_put_show_lines(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = failed_show_room, .cap = sizeof failed_show_room - 1u, .parts = &parts};
    const failed_words_case item = {.actor = EDITORIAL_PUB_ACTOR_PERSON};
    const lost_words_step step = {.action = "withdraw", .todo = "withdraw it"};
    core_str_t reason;
    memset(failed_show_room, 0, sizeof failed_show_room);
    failed_words_put_show(&buf, &item, &step);
    CHECK(test, !buf.overflow);
    CHECK_EQ_STR(test, failed_show_room, "not sent: a person reported that it was not posted\ndo: withdraw it\n");
    reason = posting_view_buf_part_of(&buf, POSTING_PART_REASON);
    CHECK_EQ_MEM(test, reason.ptr, reason.len, "a person reported that it was not posted", 40u);
    CHECK_EQ_U64(test, parts.against_yes, POSTING_STEP_AGAINST_YES);
}

CTEST_SUITE("failed_words",
            {"put_show_lines", t_failed_words_put_show_lines},
            {"put_show_says_not_sent_once", t_failed_words_put_show_says_not_sent_once},
            {"name_the_ways_that_send_again", t_failed_words_name_the_ways_that_send_again},
            {"know_that_the_old_message_is_online", t_failed_words_know_that_the_old_message_is_online},
            {"settle_a_lost_answer_first", t_failed_words_settle_a_lost_answer_first},
            {"shown_omits_look_with_show", t_failed_words_shown_omits_look_with_show},
            {"shown_for_online_post", t_failed_words_shown_for_online_post},
            {"repeat_what_was_told", t_failed_words_repeat_what_was_told},
            {"leave_the_step_out_of_the_reason", t_failed_words_leave_the_step_out_of_the_reason},
            {"fall_back_to_who_and_status", t_failed_words_fall_back_to_who_and_status},
            {"tell_a_way_that_works_from_each_state", t_failed_words_tell_a_way_that_works_from_each_state},
            {"name_compose_when_no_rule_sends_the_event", t_failed_words_name_compose_when_no_rule_sends_the_event})
