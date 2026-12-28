#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/lost_words/lost_words.h"

enum { LOST_MOVED = 7, LOST_CONTENT = 10, LOST_SETUP = 15, LOST_OLD_CAME = 24 };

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
                 "the event was moved from Friday, 15 January 2027 at 10:00 UTC to Saturday, 16 January 2027 at 10:00 UTC after this post was written.");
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

static void t_lost_words_ask_for_the_place_before_the_approval(ctest_t *test) {
    posting_content_post *post = &lost_content.posts[0];
    posting_content_approval now;
    lost_open(LOST_SETUP);
    post->state = EDITORIAL_POST_STALE_STATE;
    post->lost_why = LOST_SETUP;
    post->channel = 1;
    memcpy(post->lang, "en", sizeof post->lang);
    memcpy(post->text, "Text", 4);
    post->text_bytes = 4;
    lost_content.places.routes[0] = (posting_route_row){.used = 1, .enabled = 1, .channel = 1, .kind_mask = 1, .lang = {'e', 'n'}};
    lost_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.channel = 1, .mode = EDITORIAL_MODE_API}};
    CHECK(test, posting_content_approval_of(&lost_content, lost_post, &now));
    post->setup.route = now.route;
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "approve", "then approve it"));
    post->setup.route.place[0] ^= 1u;
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "route_ids_set", "set the channel's destination again with route_ids_set, then look at it"));
    post->state = EDITORIAL_POST_DRAFT;
    CHECK(test, lost_step(EDITORIAL_POST_DRAFT, "approve", "then approve it"));
    post->state = EDITORIAL_POST_STALE_STATE;
    lost_content.channels[0].desc.mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "approve", "then approve it"));
}

static void t_lost_words_ask_for_a_new_look_when_an_older_message_came(ctest_t *test) {
    posting_content_post *post = &lost_content.posts[0];
    lost_open(LOST_OLD_CAME);
    lost_event(1800093600);
    lost_content.events[0].status = POSTING_CONTENT_STATUS_PUBLISHED;
    lost_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.flags = EDITORIAL_CHAN_CAN_EDIT, .mode = EDITORIAL_MODE_API}};
    post->state = EDITORIAL_POST_STALE_STATE;
    post->lost_why = LOST_OLD_CAME;
    post->older_live = 1;
    post->channel = 1;
    CHECK_EQ_STR(test, lost_says(EDITORIAL_STALE_EVENT_CHANGED),
                 "this text was approved as a new post, and then an older message of this post turned out to be online.");
    CHECK(test, lost_step(EDITORIAL_POST_STALE_STATE, "approve", "look at it with show, then approve it again for the message that is online; or withdraw it"));
    post->lost_why = LOST_SETUP;
    CHECK(test, !lost_step(EDITORIAL_POST_STALE_STATE, "approve", "for the message that is online"));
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
                 "the event was moved from Saturday, 16 January 2027 at 10:00 UTC to Friday, 15 January 2027 at 10:00 UTC after this post was written.");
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
    lost_content.posts[0].channel = 1;
    lost_content.pubs[0].channel = 1;
    lost_content.pubs[0].mode = EDITORIAL_MODE_API;
    lost_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.flags = EDITORIAL_CHAN_CAN_EDIT, .mode = EDITORIAL_MODE_API}};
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

static void lost_words_check_rule_term(ctest_t *test) {
    static const char term_text[] = "Come for free drinks tonight";
    const char *todo = NULL;
    posting_view_buf buf = {.data = lost_room, .cap = sizeof lost_room - 1u};
    lost_words_rule rule = {.text = term_text, .text_len = sizeof term_text - 1u, .match_offset = 9u,
                            .match_len = 11u, .reason = POSTING_REASON_RESTRICTED_TERM};
    memset(lost_room, 0, sizeof lost_room);
    CHECK(test, lost_words_rule_why(&buf, &rule));
    CHECK_EQ_STR(test, lost_room, "the text contains \"free drinks\", a word that was added to the club's list after the approval");
    CHECK(test, strstr(lost_room, "posting_rule_set") == NULL);
    CHECK(test, lost_words_rule_todo_of(&rule, &todo) && strstr(todo, "posting_rule_set with kind term_remove") != NULL);
    CHECK(test, strstr(todo, "or withdraw it") != NULL);
}

static void lost_words_check_rule_online(ctest_t *test) {
    static const char term_text[] = "Come for free drinks tonight";
    const char *todo = NULL;
    posting_view_buf buf = {.data = lost_room, .cap = sizeof lost_room - 1u};
    lost_words_rule rule = {.text = term_text, .text_len = sizeof term_text - 1u, .match_offset = 9u,
                            .match_len = 11u, .reason = POSTING_REASON_RESTRICTED_TERM,
                            .in_event_name = 1u, .is_online = 1u};
    memset(lost_room, 0, sizeof lost_room);
    CHECK(test, lost_words_rule_why(&buf, &rule) && strstr(lost_room, "change the event name") == NULL);
    CHECK(test, lost_words_rule_todo_of(&rule, &todo) && strstr(todo, "change the event name in the calendar") != NULL);
    CHECK(test, strstr(todo, "or leave it as it is") != NULL && strstr(todo, "reject") == NULL);
    CHECK(test, strstr(todo, "withdraw") == NULL);
}

static void lost_words_check_rule_price(ctest_t *test) {
    static const char price_text[] = "Entry 20 EUR tonight";
    posting_view_buf buf = {.data = lost_room, .cap = sizeof lost_room - 1u};
    lost_words_rule rule = {.text = price_text, .text_len = sizeof price_text - 1u, .match_offset = 6u,
                            .match_len = 6u, .reason = POSTING_REASON_FORBIDDEN_PRICE};
    memset(lost_room, 0, sizeof lost_room);
    CHECK(test, lost_words_rule_parts(&buf, &rule));
    CHECK(test, strstr(lost_room, "reason=the text contains \"20 EUR\", and this channel takes no prices since then") != NULL);
    CHECK(test, strstr(lost_room, "do=change the text with edit") != NULL);
}

static void t_lost_words_rule_term_and_price_sentences(ctest_t *test) {
    lost_words_check_rule_term(test);
    lost_words_check_rule_online(test);
    lost_words_check_rule_price(test);
}

static void t_lost_words_quiet_text_keeps_the_other_words(ctest_t *test) {
    lost_words_step step;
    lost_open(LOST_CONTENT);
    step = lost_words_next(&lost_content, lost_post, EDITORIAL_POST_STALE_STATE);
    step = lost_words_quiet_text(true, step);
    CHECK_EQ_STR(test, step.todo, "look at it with show, then call edit, approve it; every day left before the event is a quiet day; or withdraw it");
    CHECK(test, strstr(step.todo, "schedule") == NULL && step.sends == 0u);
    lost_open(LOST_CONTENT);
    step = lost_words_next(&lost_content, lost_post, EDITORIAL_POST_APPROVED_STATE);
    step = lost_words_quiet_text(true, step);
    CHECK_EQ_STR(test, step.todo, "every day left before the event is a quiet day; or withdraw it");
    CHECK(test, strstr(step.todo, "schedule") == NULL && step.sends == 0u);
}

static void t_lost_words_quiet_text_keeps_the_reason_of_a_long_text(ctest_t *test) {
    const lost_words_step step = {
        .action = "edit", .todo = "call edit, then approve and schedule it (shorten the text first)",
        .names_a_day = 1u, .sends = POSTING_SENDS, .quiet_kind = LOST_WORDS_QUIET_TOO_LONG_STALE};
    const lost_words_step quiet = lost_words_quiet_text(true, step);
    CHECK_EQ_STR(test, quiet.todo, "call edit, then approve (shorten the text first); every day left before the event is a quiet day");
    CHECK_EQ_U64(test, quiet.sends, 0u);
    CHECK(test, strstr(quiet.todo, "schedule") == NULL);
}

static void t_lost_words_quiet_text_keeps_the_reason_of_a_banned_word(ctest_t *test) {
    static const char text[] = "Come for free drinks tonight";
    const lost_words_rule rule = {.text = text, .text_len = sizeof text - 1u, .match_offset = 9u,
                                  .match_len = 11u, .reason = POSTING_REASON_RESTRICTED_TERM, .all_quiet = 1u};
    const char *todo = NULL;
    CHECK(test, lost_words_rule_todo_of(&rule, &todo));
    CHECK(test, strstr(todo, "every day left before the event is a quiet day") != NULL);
    CHECK(test, strstr(todo, "schedule") == NULL);
}

CTEST_SUITE("lost_words",
            {"rule_term_and_price_sentences", t_lost_words_rule_term_and_price_sentences},
            {"ask_for_the_place_before_the_approval", t_lost_words_ask_for_the_place_before_the_approval},
            {"ask_for_a_new_look_when_an_older_message_came", t_lost_words_ask_for_a_new_look_when_an_older_message_came},
            {"replace_a_post_the_channel_cannot_change", t_lost_words_replace_a_post_the_channel_cannot_change},
            {"ask_for_a_missing_number_first", t_lost_words_ask_for_a_missing_number_first},
            {"lead_a_draft_of_another_date_to_edit", t_lost_words_lead_a_draft_of_another_date_to_edit},
            {"settle_a_lost_answer_first", t_lost_words_settle_a_lost_answer_first},
            {"name_the_approved_and_the_new_time", t_lost_words_name_the_approved_and_the_new_time},
            {"say_why_without_what_to_do", t_lost_words_say_why_without_what_to_do},
            {"fall_back_to_the_reason_of_the_post", t_lost_words_fall_back_to_the_reason_of_the_post},
            {"send_no_approved_post_of_a_moved_event", t_lost_words_send_no_approved_post_of_a_moved_event},
            {"name_the_next_step", t_lost_words_name_the_next_step},
            {"ask_for_an_approval_when_a_setting_changed", t_lost_words_ask_for_an_approval_when_a_setting_changed},
            {"quiet_text_keeps_the_other_words", t_lost_words_quiet_text_keeps_the_other_words},
            {"quiet_text_keeps_the_reason_of_a_long_text", t_lost_words_quiet_text_keeps_the_reason_of_a_long_text},
            {"quiet_text_keeps_the_reason_of_a_banned_word", t_lost_words_quiet_text_keeps_the_reason_of_a_banned_word})
