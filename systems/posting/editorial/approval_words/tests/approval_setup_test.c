#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"

enum { SETUP_CHANGED_AT = 1800007200, SETUP_CHANNEL = 3 };

typedef struct setup_line {
    const char *words;
    posting_content_approval found;
} setup_line;

static char setup_room[APPROVAL_WORDS_MAX];
static posting_content_state setup_content;
static posting_content_approval setup_found;

static bool setup_are(const posting_view_buf *buf, const char *expected) {
    core_str_t words = {setup_room, buf->used};
    return !buf->overflow && core_str_eq(words, core_str_from_cstr(expected));
}

static bool setup_says(uint8_t why, uint8_t online, uint8_t state, const char *expected) {
    posting_view_buf buf = {.data = setup_room, .cap = sizeof setup_room};
    approval_words_case item = {.lead = "", .content = &setup_content, .found = &setup_found, .why = why, .online = online, .state = state,
                                .will = {.kind = state == EDITORIAL_POST_DRAFT ? APPROVAL_WORDS_CHANGES : APPROVAL_WORDS_NOT_ASKED}};
    approval_words_say(&buf, &item);
    return setup_are(&buf, expected);
}

static void setup_open(bool has_zone) {
    memset(&setup_content, 0, sizeof setup_content);
    memset(&setup_found, 0, sizeof setup_found);
    setup_content.has_zone = has_zone ? 1 : 0;
    setup_content.zone.std_offset_s = 7200;
    setup_content.zone.dst_offset_s = 7200;
    setup_found.place_changed_us = (int64_t)SETUP_CHANGED_AT * 1000000;
}

static bool setup_marks_say(uint8_t marks, const char *expected) {
    setup_found.marks = marks;
    return setup_says(POSTING_APPROVAL_SETUP_CHANGED, 0, 0, expected);
}

static void t_every_changed_setting_has_its_own_words(ctest_t *test) {
    setup_open(true);
    CHECK(test, setup_marks_say(POSTING_ROUTE_PLACE_CHANGED,
                                "after this post was approved, the place this post goes to was changed on Friday, 15 January 2027 at"
                                " 12:00. To post it after all, approve it again, then call schedule."));
    setup_found.route.is_story = 1;
    CHECK(test, setup_marks_say(POSTING_ROUTE_FORM_CHANGED, "after this post was approved, it would now go out as a story, not a feed post. To"
                                                            " post it after all, approve it again, then call schedule."));
    setup_found.route.is_story = 0;
    setup_found.approved_story = 1;
    CHECK(test, setup_marks_say(POSTING_ROUTE_FORM_CHANGED, "after this post was approved, it would now go out as a feed post, not a story. To"
                                                            " post it after all, approve it again, then call schedule."));
    CHECK(test, setup_marks_say(POSTING_ROUTE_BASE_CHANGED, "after this post was approved, the picture folder was changed. To post it"
                                                            " after all, approve it again, then call schedule."));
    CHECK(test, setup_marks_say(POSTING_ROUTE_PREFIX_CHANGED, "after this post was approved, the prefix of this channel's picture"
                                                              " addresses was changed. To post it after all, approve it again, then"
                                                              " call schedule."));
    CHECK(test, setup_marks_say(POSTING_ROUTE_ZONE_CHANGED, "after this post was approved, the time zone was changed. To post it after"
                                                            " all, approve it again, then call schedule."));
}

static void t_two_changed_settings_are_both_named(ctest_t *test) {
    setup_open(false);
    CHECK(test, setup_marks_say(POSTING_ROUTE_PLACE_CHANGED | POSTING_ROUTE_FORM_CHANGED | POSTING_ROUTE_ZONE_CHANGED,
                                "after this post was approved, the place this post goes to was changed; this channel was switched"
                                " between story and feed post and back; the time zone was changed. To post it after all, approve it"
                                " again, then call schedule."));
    CHECK(test, setup_marks_say(0, "after this post was approved, the channel's setup was changed. To post it after all, approve it"
                                   " again, then call schedule."));
}

static void t_a_post_that_is_still_approved_is_told_to_withdraw_first(ctest_t *test) {
    static const char anew[] = "after this post was approved, the time zone was changed. To post it after all, call withdraw, then edit,"
                               " then approve, then schedule.";
    setup_open(true);
    setup_found.marks = POSTING_ROUTE_ZONE_CHANGED;
    CHECK(test, setup_says(POSTING_APPROVAL_SETUP_CHANGED, 0, EDITORIAL_POST_APPROVED_STATE, anew));
    CHECK(test, setup_says(POSTING_APPROVAL_SETUP_CHANGED, 0, EDITORIAL_POST_SCHEDULED_STATE, anew));
    setup_found.approve_again = 1;
    CHECK(test, setup_says(POSTING_APPROVAL_SETUP_CHANGED, 0, EDITORIAL_POST_STALE_STATE,
                           "after this post was approved, the time zone was changed. To post it after all, approve it again, then call"
                           " schedule."));
}

static void t_a_brand_without_a_place_is_named(ctest_t *test) {
    setup_open(true);
    setup_found.route.other_brands = 5;
    setup_found.subject.brand = 2;
    CHECK(test, setup_says(POSTING_APPROVAL_OTHER_BRANDS, 0, 0,
                           "this channel has places for brand 1, brand 3, but none for brand 2; set one, or choose another channel."
                           " To use the channel's main place, give brand 2 a rule with that place."));
}

static void t_an_event_posting_does_not_hold_gets_no_wrong_advice(ctest_t *test) {
    setup_open(true);
    CHECK(test, setup_says(POSTING_APPROVAL_EVENT_NO_ROOM, 0, 0,
                           "an event of this post is in the calendar, but posting has no room for it (it holds 128). Once fewer are coming, change"
                           " that event in the calendar: then it is taken in."
                           " Nothing goes out for it for now."));
    CHECK(test, setup_says(POSTING_APPROVAL_EVENT_UNKNOWN, 0, 0,
                           "posting does not hold this event; it may have been removed, or there was no room for it (it holds 128)."
                           " Nothing goes out for it for now."));
    CHECK(test, setup_says(POSTING_APPROVAL_NO_ROUTE, 0, 0,
                           "no rule sends this event to this channel any more (its brand or kind changed, or the rule was switched"
                           " off). To post it all the same, write it with compose."));
}

static bool setup_goes(const char *expected) {
    posting_view_buf buf = {.data = setup_room, .cap = sizeof setup_room};
    approval_words_goes_to(&buf, &setup_content, &setup_found);
    return setup_are(&buf, expected);
}

static void t_the_place_is_named_without_its_id(ctest_t *test) {
    setup_open(true);
    setup_found.subject = (posting_route_subject){.brand = 2, .lang = {'b', 'g'}};
    CHECK(test, setup_goes("goes to nowhere yet, no place is set for this channel, as a feed post"));
    setup_found.route = (posting_route_applied){.has_place = 1, .has_own = 1};
    CHECK(test, setup_goes("goes to the place set for brand 2, as a feed post"));
    setup_found.route = (posting_route_applied){.has_place = 1, .is_story = 1};
    CHECK(test, setup_goes("goes to the channel's main place, no place is set for brand 2, as a story"));
    setup_found.route = (posting_route_applied){.has_place = 1, .brand_has_place = 1};
    CHECK(test, setup_goes("goes to the channel's main place, no place is set for brand 2 in bg, as a feed post"));
    setup_found.route.lang_has_place = 1;
    CHECK(test, setup_goes("goes to the channel's main place, no place is set for brand 2 for this kind of event, as a feed post"));
    setup_found.subject.brand = 0;
    setup_found.route.brand_has_place = 0;
    CHECK(test, setup_goes("goes to the channel's main place, no place is set for posts without a brand, as a feed post"));
    setup_found.route_why = POSTING_APPROVAL_NO_ROUTE;
    CHECK(test, setup_goes("goes nowhere, no rule sends this event to this channel"));
    setup_found.edits_live = 1;
    CHECK(test, setup_goes("changes the post that is live"));
    setup_found.is_live = 1;
    CHECK(test, setup_goes("is online already"));
}

static void t_a_change_on_a_channel_by_hand_is_not_sent(ctest_t *test) {
    setup_open(true);
    setup_found.edits_live = 1;
    setup_found.subject.channel = 1;
    setup_content.channels[0].mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, setup_goes("is not sent, because this channel is worked by hand now: a person changes the post that is live"));
}

static void t_the_test_bot_is_named_after_the_place(ctest_t *test) {
    setup_open(true);
    setup_found.subject.brand = 2;
    setup_found.route = (posting_route_applied){.has_place = 1, .has_own = 1, .is_test = 1};
    CHECK(test, setup_goes("goes to the place set for brand 2, as a feed post, with the TEST bot"));
    setup_found.route.is_story = 1;
    CHECK(test, setup_goes("goes to the place set for brand 2, as a story, with the TEST bot"));
    setup_found.subject.channel = 1;
    setup_content.channels[0].mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, setup_goes("goes to the place set for brand 2, as a story"));
    setup_found.is_live = 1;
    CHECK(test, setup_goes("is online already"));
}

static void t_the_place_line_says_when_the_place_was_changed(ctest_t *test) {
    posting_view_buf buf = {.data = setup_room, .cap = sizeof setup_room};
    setup_open(true);
    setup_found.route = (posting_route_applied){.has_place = 1, .has_own = 1};
    setup_found.subject.brand = 2;
    setup_found.marks = POSTING_ROUTE_PLACE_CHANGED;
    approval_words_place_line(&buf, &setup_content, &setup_found, false);
    CHECK(test, setup_are(&buf, "place: goes to the place set for brand 2, as a feed post (the destination was changed on Friday, 15"
                                " January 2027 at 12:00)\n"));
}

static void t_a_live_post_asks_for_nothing(ctest_t *test) {
    static const char over[] = "the event is over. Nothing has to be done unless the text online is wrong.";
    static const char *const ways[4] = {" To correct it, approve this new text.", " To correct it, call edit, then approve.",
                                        " To correct it, call edit, then approve.",
                                        " To correct it, call edit, then approve."};
    static const uint8_t states[4] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_SCHEDULED_STATE,
                                      EDITORIAL_POST_WITHDRAWN_STATE};
    static char expected[APPROVAL_WORDS_MAX];
    setup_open(true);
    setup_found.can_edit = 1;
    for (uint32_t index = 0; index < 4; index++) {
        memcpy(expected, over, sizeof over);
        memcpy(expected + sizeof over - 1u, ways[index], strlen(ways[index]) + 1u);
        CHECK(test, setup_says(POSTING_APPROVAL_EVENT_OVER, 1, states[index], expected));
    }
    setup_found.can_edit = 0;
    CHECK(test, setup_says(POSTING_APPROVAL_EVENT_OVER, 1, EDITORIAL_POST_STALE_STATE,
                           "the event is over. Nothing has to be done unless the text online is wrong. To correct it, change it by"
                           " hand in the channel, or withdraw this post, then edit, approve and schedule it to send a new one."));
    CHECK(test, setup_says(POSTING_APPROVAL_EVENT_CANCELLED, 1, EDITORIAL_POST_STALE_STATE,
                           "the event was cancelled. If it should not stay online, withdraw this post, which takes it down."));
    CHECK(test, setup_says(POSTING_APPROVAL_EVENT_CANCELLED, 1, EDITORIAL_POST_WITHDRAWN_STATE,
                           "the event was cancelled. If it should not stay online, delete it there by hand, then call resolve as `alerts` says."));
}

static void t_only_a_draft_is_marked_as_said_to_be_approved(ctest_t *test) {
    static const uint8_t states[3] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    for (uint32_t index = 0; index < 3; index++) {
        posting_parts parts = {0};
        posting_view_buf buf = {.data = setup_room, .cap = sizeof setup_room, .parts = &parts};
        approval_words_case item = {.found = &setup_found, .why = POSTING_APPROVAL_EVENT_MOVED, .state = states[index],
                                    .will = {.kind = APPROVAL_WORDS_CHANGES}};
        setup_open(true);
        setup_found.can_edit = 1;
        approval_words_online(&buf, &item);
        CHECK_EQ_U64(test, (parts.flags & POSTING_PARTS_FLAG_SAID_APPROVE) != 0u, states[index] == EDITORIAL_POST_DRAFT);
    }
}

static void t_a_channel_that_cannot_take_down_gets_another_way(ctest_t *test) {
    setup_open(true);
    CHECK(test, setup_says(POSTING_APPROVAL_EDIT_ONLY, 0, 0,
                           "this approval was given to change the post that is live, not to send a new one. To send it as a new post,"
                           " call withdraw first, then edit, then approve, then schedule."));
    setup_found.older_live = POSTING_CONTENT_LIVE_KEPT;
    CHECK(test, setup_says(POSTING_APPROVAL_EDIT_ONLY, 0, 0,
                           "this approval was given to change the post that is live, not to send a new one. This channel cannot take a"
                           " post down, so the approved text goes to the post that is online. To send a new one, write it with"
                           " compose."));
}

static void setup_live_row(uint8_t older_live, uint8_t live_picture, uint8_t pictures) {
    posting_content_post *post = &setup_content.posts[0];
    setup_open(true);
    setup_content.channels[SETUP_CHANNEL - 1] = (posting_content_channel){.has_desc = 1, .desc = {.service = 1, .flags = EDITORIAL_CHAN_CAN_EDIT}};
    *post = (posting_content_post){.used = 1, .post_id = {9}, .channel = SETUP_CHANNEL, .revision = 2, .lang = {'e', 'n'},
                                   .older_live = older_live, .live_picture = live_picture, .image_count = pictures, .images = "square"};
    posting_approval_mark_no_event(post->event_id);
}

static bool setup_picture(const char *expected) {
    posting_view_buf buf = {.data = setup_room, .cap = sizeof setup_room};
    approval_words_picture_stays(&buf, &setup_content, setup_content.posts[0].post_id);
    return setup_are(&buf, expected);
}

static void t_the_picture_of_a_live_post_stays(ctest_t *test) {
    setup_live_row(1, 1, 1);
    CHECK(test, setup_picture("picture: stays as it is online: this channel cannot change the picture of a live post. The pictures named"
                              " below are not sent. To replace the picture too, withdraw the post and send it as a new one.\n"));
    setup_live_row(1, 1, 0);
    CHECK(test, setup_picture("picture: stays as it is online: this channel cannot change the picture of a live post. To replace the"
                              " picture too, withdraw the post and send it as a new one.\n"));
    setup_live_row(1, 0, 1);
    CHECK(test, setup_picture("picture: stays as it is online (none): this channel cannot change the picture of a live post. The pictures"
                              " named below are not sent. To replace the picture too, withdraw the post and send it as a new one.\n"));
    setup_live_row(1, 0, 0);
    CHECK(test, setup_picture(""));
    setup_live_row(0, 0, 1);
    CHECK(test, setup_picture(""));
}

static void t_a_new_picture_for_a_live_post_is_refused(ctest_t *test) {
    posting_view_buf buf = {.data = setup_room, .cap = sizeof setup_room};
    setup_live_row(1, 1, 1);
    CHECK(test, approval_words_no_new_picture(&buf, &setup_content, setup_content.posts[0].post_id));
    CHECK(test, setup_are(&buf, "Refused: this post is live, and this channel cannot change the picture of a live post. Leave images out, or"
                                " withdraw the post and send it as a new one."));
    setup_live_row(POSTING_CONTENT_LIVE_KEPT, 1, 1);
    buf = (posting_view_buf){.data = setup_room, .cap = sizeof setup_room};
    CHECK(test, approval_words_no_new_picture(&buf, &setup_content, setup_content.posts[0].post_id));
    CHECK(test, setup_are(&buf, "Refused: this post is live, and this channel cannot change the picture of a live post. Leave images out, or"
                                " write a new post with compose."));
    setup_live_row(POSTING_CONTENT_LIVE_LEAVING, 1, 1);
    CHECK(test, !approval_words_no_new_picture(&buf, &setup_content, setup_content.posts[0].post_id));
    setup_live_row(0, 0, 1);
    CHECK(test, !approval_words_no_new_picture(&buf, &setup_content, setup_content.posts[0].post_id));
    setup_live_row(1, 1, 1);
    setup_content.channels[SETUP_CHANNEL - 1].desc.flags = 0;
    CHECK(test, !approval_words_no_new_picture(&buf, &setup_content, setup_content.posts[0].post_id));
}

typedef struct setup_fact {
    uint8_t *byte;
    uint8_t is_place;
    uint8_t reserved[7];
} setup_fact;

static const setup_fact SETUP_FACTS[] = {
    {.byte = &setup_found.edits_live},
    {.byte = &setup_found.hash[0]},
    {.byte = &setup_found.hash[EDITORIAL_HASH_BYTES - 1]},
    {.byte = &setup_found.around[0]},
    {.byte = &setup_found.around[sizeof setup_found.around - 1]},
    {.byte = &setup_found.without_number},
    {.byte = &setup_found.event_why},
    {.byte = &setup_found.route_why},
    {.byte = &setup_found.pictures_why},
    {.byte = &setup_content.has_zone},
    {.byte = &setup_content.zone.dst_end_month},
    {.byte = &setup_content.channels[SETUP_CHANNEL - 1].desc.service, .is_place = 1},
    {.byte = &setup_found.route.is_test, .is_place = 1},
    {.byte = &setup_found.route.is_story, .is_place = 1},
    {.byte = &setup_found.route.has_place, .is_place = 1},
    {.byte = &setup_found.route.has_own, .is_place = 1},
    {.byte = &setup_found.route.brand_has_place, .is_place = 1},
    {.byte = &setup_found.route.lang_has_place, .is_place = 1},
    {.byte = &setup_found.subject.brand, .is_place = 1},
    {.byte = &setup_found.route.place[0], .is_place = 1},
    {.byte = &setup_found.route.place[POSTING_ROUTE_PLACE_BYTES - 1], .is_place = 1},
};

static void t_the_hash_on_the_sheet_covers_the_words_and_the_place(ctest_t *test) {
    const approval_words_post post = {.content = &setup_content, .post_id = setup_content.posts[0].post_id,
                                      .channel = SETUP_CHANNEL};
    uint8_t shown[EDITORIAL_HASH_BYTES];
    uint8_t other[EDITORIAL_HASH_BYTES];
    setup_open(true);
    setup_content.channels[SETUP_CHANNEL - 1].has_desc = 1;
    CHECK(test, !approval_words_sheet_hash(&post, &setup_found, shown));
    CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, shown), POSTING_REASON_STALE_HASH);
    setup_found.has_hash = 1;
    CHECK(test, approval_words_sheet_hash(&post, &setup_found, shown));
    CHECK(test, memcmp(shown, setup_found.hash, sizeof shown) != 0);
    for (size_t index = 0; index < sizeof SETUP_FACTS / sizeof SETUP_FACTS[0]; index++) {
        const setup_fact *fact = &SETUP_FACTS[index];
        CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, shown), POSTING_REASON_OK);
        *fact->byte ^= 1u;
        CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, shown),
                     fact->is_place != 0 ? POSTING_REASON_PLACE_CHANGED : POSTING_REASON_STALE_HASH);
        CHECK(test, approval_words_sheet_hash(&post, &setup_found, other));
        CHECK(test, memcmp(shown, other, sizeof shown) != 0);
        *fact->byte ^= 1u;
    }
}

static void t_what_approving_does_is_on_the_sheet(ctest_t *test) {
    approval_words_post post = {.content = &setup_content, .post_id = setup_content.posts[0].post_id, .channel = SETUP_CHANNEL};
    unsigned char *const parts[] = {&post.will.kind, &post.will.why, &post.will.waits, &post.will.is_lost, &post.will.time, (unsigned char *)&post.will.hold};
    uint8_t shown[EDITORIAL_HASH_BYTES];
    setup_open(true);
    setup_found.has_hash = 1;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        CHECK(test, approval_words_sheet_hash(&post, &setup_found, shown));
        *parts[index] ^= 1u;
        CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, shown), POSTING_REASON_STALE_HASH);
        *parts[index] ^= 1u;
        CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, shown), POSTING_REASON_OK);
    }
}

static void t_a_missing_mark_is_not_on_the_sheet(ctest_t *test) {
    approval_words_post post = {.content = &setup_content, .post_id = setup_content.posts[0].post_id, .channel = SETUP_CHANNEL};
    uint8_t plain_hash[EDITORIAL_HASH_BYTES];
    uint8_t missing_hash[EDITORIAL_HASH_BYTES];
    setup_open(true);
    setup_found.has_hash = 1;
    CHECK(test, approval_words_sheet_hash(&post, &setup_found, plain_hash));
    post.will.is_missing = 1u;
    CHECK(test, approval_words_sheet_hash(&post, &setup_found, missing_hash));
    CHECK_EQ_MEM(test, plain_hash, sizeof plain_hash, missing_hash, sizeof missing_hash);
    CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, plain_hash), POSTING_REASON_OK);
}

static void t_a_number_typed_by_hand_is_another_sheet_for_a_live_post_only(ctest_t *test) {
    approval_words_post post = {.content = &setup_content, .post_id = setup_content.posts[0].post_id, .channel = SETUP_CHANNEL};
    uint8_t shown[EDITORIAL_HASH_BYTES];
    for (uint8_t edits_live = 0; edits_live < 2; edits_live++) {
        setup_open(true);
        setup_found.has_hash = 1;
        setup_found.edits_live = edits_live;
        post.next.typed = (core_str_t){NULL, 0};
        CHECK(test, approval_words_sheet_hash(&post, &setup_found, shown));
        post.next.typed = core_str_from_cstr("42");
        CHECK_EQ_U64(test, approval_words_sheet_why(&post, &setup_found, shown),
                     edits_live != 0 ? POSTING_REASON_STALE_HASH : POSTING_REASON_OK);
    }
}

CTEST_SUITE("approval_setup",
            {"a_post_that_is_still_approved_is_told_to_withdraw_first", t_a_post_that_is_still_approved_is_told_to_withdraw_first},
            {"a_missing_mark_is_not_on_the_sheet", t_a_missing_mark_is_not_on_the_sheet},
            {"what_approving_does_is_on_the_sheet", t_what_approving_does_is_on_the_sheet},
            {"a_number_typed_by_hand_is_another_sheet_for_a_live_post_only", t_a_number_typed_by_hand_is_another_sheet_for_a_live_post_only},
            {"the_hash_on_the_sheet_covers_the_words_and_the_place", t_the_hash_on_the_sheet_covers_the_words_and_the_place},
            {"every_changed_setting_has_its_own_words", t_every_changed_setting_has_its_own_words},
            {"two_changed_settings_are_both_named", t_two_changed_settings_are_both_named},
            {"a_brand_without_a_place_is_named", t_a_brand_without_a_place_is_named},
            {"an_event_posting_does_not_hold_gets_no_wrong_advice", t_an_event_posting_does_not_hold_gets_no_wrong_advice},
            {"a_change_on_a_channel_by_hand_is_not_sent", t_a_change_on_a_channel_by_hand_is_not_sent},
            {"the_place_is_named_without_its_id", t_the_place_is_named_without_its_id},
            {"the_test_bot_is_named_after_the_place", t_the_test_bot_is_named_after_the_place},
            {"the_place_line_says_when_the_place_was_changed", t_the_place_line_says_when_the_place_was_changed},
            {"a_live_post_asks_for_nothing", t_a_live_post_asks_for_nothing},
            {"only_a_draft_is_marked_as_said_to_be_approved", t_only_a_draft_is_marked_as_said_to_be_approved},
            {"a_channel_that_cannot_take_down_gets_another_way", t_a_channel_that_cannot_take_down_gets_another_way},
            {"the_picture_of_a_live_post_stays", t_the_picture_of_a_live_post_stays},
            {"a_new_picture_for_a_live_post_is_refused", t_a_new_picture_for_a_live_post_is_refused})
