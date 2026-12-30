#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

static uint32_t switch_source_post_pub_place(uint32_t slot) {
    return (uint32_t)POSTING_CONTENT_POSTS_CAP + slot;
}

static void switch_source_post_test_planned_post(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_NEW_POST);
    CHECK_EQ_I64(test, item.due_utc, 5000);
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
    CHECK(test, item.pub_id[0] == 0u);
    CHECK(test, item.text.ptr == post->text && item.text.len == 4u);
}

static void switch_source_post_test_one_thing_as_post_and_publication_stands_once(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 1234;
    pub = switch_source_kit_pub(2u, post);
    pub->due_utc = 1234;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_post_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_NEW_POST);
    CHECK(test, memcmp(item.pub_id, pub->pub_id, POSTING_BOOK_ID_BYTES) == 0);
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, &item));
    CHECK(test, !switch_source_kit_call(1u, 0, 1u, &item));
}

static void switch_source_post_test_under_way_with_yes_gone(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    pub = switch_source_kit_pub(2u, post);
    pub->state = POSTING_BOOK_PUB_UNKNOWN;
    pub->is_lost = 1u;
    post->approved_hash[0] ^= 1u;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_post_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.is_under_way, 1u);
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
    pub->state = POSTING_BOOK_PUB_DUE;
    pub->is_lost = 0u;
    CHECK(test, !switch_source_kit_call(1u, 0, switch_source_post_pub_place(0u), &item));
}

static void switch_source_post_test_kept_back_and_missed_and_other_channel(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    post->is_kept_back = 1u;
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, &item));
    post->is_kept_back = 0u;
    post->missed = 1u;
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, &item));
    post->missed = 0u;
    CHECK(test, !switch_source_kit_call(2u, 0, 0u, &item));
}

static void switch_source_post_test_event_begun_uses_now(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_event *event;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    memset(post->event_id, 0x20, POSTING_BOOK_ID_BYTES);
    post->event_start_utc = 1000;
    event = &switch_source_kit_state()->events[0];
    event->used = 1u;
    memcpy(event->event_id, post->event_id, POSTING_BOOK_ID_BYTES);
    event->has_core = 1u;
    event->start_utc = 1000;
    event->end_utc = 2000;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    event->brand = 1u;
    event->kind = 1u;
    event->name_len = 0u;
    switch_source_kit_state()->places.routes[0] = (posting_route_row){.route_id = 1u, .channel = 1u, .brand = 1u,
        .kind_mask = 15u, .enabled = 1u, .lang = {'e', 'n'}, .used = 1u};
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 1500;
    CHECK(test, switch_source_kit_call(1u, 999, 0u, &item));
    CHECK(test, !switch_source_kit_call(1u, 1000, 0u, &item));
    CHECK(test, !switch_source_kit_call(1u, 1001, 0u, &item));
}

static void switch_source_post_test_channel_by_hand_is_never_listed(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, EDITORIAL_MODE_MANUAL, EDITORIAL_CHAN_CAN_EDIT);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    pub = switch_source_kit_pub(2u, post);
    pub->due_utc = 5000;
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, &item));
    CHECK(test, !switch_source_kit_call(1u, 0, switch_source_post_pub_place(0u), &item));
}

CTEST_SUITE("switch_source_post",
    {"planned_post", switch_source_post_test_planned_post},
    {"one_thing_as_post_and_publication_stands_once", switch_source_post_test_one_thing_as_post_and_publication_stands_once},
    {"under_way_with_yes_gone", switch_source_post_test_under_way_with_yes_gone},
    {"kept_back_and_missed_and_other_channel", switch_source_post_test_kept_back_and_missed_and_other_channel},
    {"event_begun_uses_now", switch_source_post_test_event_begun_uses_now},
    {"channel_by_hand_is_never_listed", switch_source_post_test_channel_by_hand_is_never_listed})
