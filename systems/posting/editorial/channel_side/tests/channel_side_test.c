#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/channel_side/channel_side.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static char side_text[1024];

static uint8_t side_said(uint8_t setting, uint8_t descriptor) {
    return posting_channel_mode_by_descriptor(posting_channel_mode_by_setting(0, setting), descriptor);
}

static const char *side_mode(uint8_t setting, uint8_t descriptor) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_mode(&buf, side_said(setting, descriptor), 3);
    return side_text;
}

static const char *side_note(uint8_t setting, uint8_t descriptor) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_note(&buf, side_said(setting, descriptor), 3);
    return side_text;
}

static void t_channel_side_agreeing_sides_need_no_call(ctest_t *test) {
    CHECK_EQ_STR(test, side_mode(0, 0), "");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_API, EDITORIAL_MODE_API), "Mode that counts: API, Simple posts by itself.\n");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_MANUAL), "Mode that counts: by hand, a person posts.\n");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK), "Mode that counts: desk, the desk posts.\n");
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_API, EDITORIAL_MODE_API), "");
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_MANUAL), "");
}

static void t_channel_side_names_the_one_call_that_ends_it(ctest_t *test) {
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL),
                 "Mode that counts: by hand, a person posts.\nOnly the descriptor of the channel says so, and that is enough: Simple sends"
                 " nothing there. To end that call posting_channel_desc_set with channel=3, mode=1, its service (1 to 8) and its other"
                 " values as they are.\n");
    CHECK_EQ_STR(test, side_mode(EDITORIAL_MODE_DESK, EDITORIAL_MODE_API),
                 "Mode that counts: desk, the desk posts.\nOnly the setting of the channel says so, and that is enough: Simple sends"
                 " nothing there. To end that call posting_channel_set with channel=3, mode=1 and its other values as they are.\n");
}

static void t_channel_side_the_note_names_the_same_call(ctest_t *test) {
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL),
                 " note=Simple sends nothing to this channel, because its descriptor alone still says so; to end that call"
                 " posting_channel_desc_set with channel=3, mode=1, its service (1 to 8) and its other values as they are;"
                 " that does not send this post");
    CHECK_EQ_STR(test, side_note(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_API),
                 " note=Simple sends nothing to this channel, because its setting alone still says so; to end that call"
                 " posting_channel_set with channel=3, mode=1 and its other values as they are; that does not send this post");
}

static const char *side_step(channel_side_stay stay) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {0x10u};
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_step(&buf, stay, post_id);
    return side_text;
}

static const char *side_ahead(bool has_place, bool is_off) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_ahead(&buf, has_place, is_off);
    return side_text;
}

static void t_channel_side_every_heading_asks_for_a_post_made_by_hand(ctest_t *test) {
    CHECK_EQ_STR(test, side_ahead(true, false),
                 "These posts go out by themselves again; if a person already posted one of them there, stop it, or it is online twice:\n");
    CHECK_EQ_STR(test, side_ahead(true, true),
                 "These posts go out by themselves once the channel is switched on; if a person already posted one of them there,"
                 " stop it, or it is online twice:\n");
    CHECK_EQ_STR(test, side_ahead(false, false),
                 "These posts have no destination and go out by themselves once one is set (alerts names the call); if a person already"
                 " posted one of them there, stop it, or it is online twice:\n");
    CHECK_EQ_STR(test, side_ahead(false, true),
                 "These posts have no destination and go out by themselves once one is set (alerts names the call) and the channel is"
                 " switched on; if a person already posted one of them there, stop it, or it is online twice:\n");
}

static void t_channel_side_what_was_due_is_counted(ctest_t *test) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    for (uint32_t due = 0; due < 3u; due++) channel_side_put_due(&buf, due);
    CHECK_EQ_STR(test, side_text,
                 "No post is due there now.\n"
                 "1 post that was due is now for a person; within a minute alerts names it with its next step.\n"
                 "2 posts that were due are now for a person; within a minute alerts names each with its next step.\n");
}

static void t_channel_side_a_post_that_stays_has_one_next_step(ctest_t *test) {
    CHECK_EQ_STR(test, side_step(CHANNEL_SIDE_PACK),
                 "; a person posts it there by hand, then calls manual_posted, or manual_skip if nobody posts it\n");
    CHECK_EQ_STR(test, side_step(CHANNEL_SIDE_LATE),
                 "; to send it after all call schedule with at=\"now\" or a new time and post_id=10000000000000000000000000000000\n");
    CHECK_EQ_STR(test, side_step(CHANNEL_SIDE_LATE_BEGUN), "; its event has begun, so it stays unsent\n");
    CHECK_EQ_STR(test, side_step(CHANNEL_SIDE_UNSENT), "; show names the next step, post_id=10000000000000000000000000000000\n");
}

static void t_channel_side_only_what_was_never_sent_has_a_step(ctest_t *test) {
    static posting_book_pub pub;
    pub.mode = EDITORIAL_MODE_MANUAL;
    pub.state = POSTING_BOOK_PUB_DUE;
    CHECK_EQ_I64(test, channel_side_stay_of(&pub), CHANNEL_SIDE_PACK);
    pub.mode = EDITORIAL_MODE_API;
    CHECK_EQ_I64(test, channel_side_stay_of(&pub), CHANNEL_SIDE_UNSENT);
    pub.state = POSTING_BOOK_PUB_WAITS;
    CHECK_EQ_I64(test, channel_side_stay_of(&pub), CHANNEL_SIDE_NOT_DUE);
    pub.state = POSTING_BOOK_PUB_LIVE;
    CHECK_EQ_I64(test, channel_side_stay_of(&pub), CHANNEL_SIDE_NOT_DUE);
    pub.state = POSTING_BOOK_PUB_FAILED;
    pub.sent.has_left = 1u;
    CHECK_EQ_I64(test, channel_side_stay_of(&pub), CHANNEL_SIDE_NOT_DUE);
}

static void t_channel_side_finds_the_publication_of_this_revision(ctest_t *test) {
    static posting_content_state content;
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {7u};
    const channel_side_post first = {.post_id = post_id, .revision = 1u, .channel = 3u};
    const channel_side_post second = {.post_id = post_id, .revision = 2u, .channel = 3u};
    content.pubs[4] = (posting_book_pub){.used = 1u, .channel = 3u, .revision = 2u};
    memcpy(content.pubs[4].post_id, post_id, sizeof post_id);
    CHECK(test, channel_side_publication_of(&content, &first) == NULL);
    CHECK(test, channel_side_publication_of(&content, &second) == &content.pubs[4]);
}

static void t_channel_side_what_has_no_room_is_counted(ctest_t *test) {
    posting_view_buf buf = {.data = side_text, .cap = sizeof side_text - 1u};
    memset(side_text, 0, sizeof side_text);
    channel_side_put_more(&buf, 0, "alerts");
    CHECK_EQ_STR(test, side_text, "");
    channel_side_put_more(&buf, 4u, "alerts");
    CHECK_EQ_STR(test, side_text, "and 4 more; alerts names them\n");
    memset(side_text, 0, sizeof side_text);
    buf.used = 0;
    channel_side_put_more_going(&buf, 0);
    CHECK_EQ_STR(test, side_text, "");
    channel_side_put_more_going(&buf, 1u);
    CHECK_EQ_STR(test, side_text,
                 "and 1 more; waiting does not list a planned post: call where with the event_id of its event, or show with its post_id\n");
}

CTEST_SUITE("channel_side",
            {"every_heading_asks_for_a_post_made_by_hand", t_channel_side_every_heading_asks_for_a_post_made_by_hand},
            {"what_was_due_is_counted", t_channel_side_what_was_due_is_counted},
            {"a_post_that_stays_has_one_next_step", t_channel_side_a_post_that_stays_has_one_next_step},
            {"only_what_was_never_sent_has_a_step", t_channel_side_only_what_was_never_sent_has_a_step},
            {"finds_the_publication_of_this_revision", t_channel_side_finds_the_publication_of_this_revision},
            {"what_has_no_room_is_counted", t_channel_side_what_has_no_room_is_counted},
            {"agreeing_sides_need_no_call", t_channel_side_agreeing_sides_need_no_call},
            {"names_the_one_call_that_ends_it", t_channel_side_names_the_one_call_that_ends_it},
            {"the_note_names_the_same_call", t_channel_side_the_note_names_the_same_call})
