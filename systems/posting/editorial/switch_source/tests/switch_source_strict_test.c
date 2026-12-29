#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

static uint32_t switch_source_strict_pub_place(uint32_t slot) {
    return (uint32_t)POSTING_CONTENT_POSTS_CAP + slot;
}

static void switch_source_strict_test_deletion_runs_under_way(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    pub = switch_source_kit_pub(2u, post);
    pub->state = POSTING_BOOK_PUB_LIVE;
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_strict_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_DELETION);
    CHECK_EQ_U64(test, item.is_under_way, 1u);
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
}

static void switch_source_strict_test_lost_waiting_pub_is_under_way(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    pub = switch_source_kit_pub(2u, post);
    pub->state = POSTING_BOOK_PUB_WAITS;
    pub->is_lost = 1u;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_strict_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_NEW_POST);
    CHECK_EQ_U64(test, item.is_under_way, 1u);
    CHECK(test, memcmp(item.pub_id, pub->pub_id, SWITCH_LIST_ID_BYTES) == 0);
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, &item));
}

static void switch_source_strict_test_begun_event_keeps_a_call_that_is_out(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    memset(post->event_id, 0x20, POSTING_BOOK_ID_BYTES);
    post->event_start_utc = 1000;
    pub = switch_source_kit_pub(2u, post);
    pub->due_utc = 900;
    pub->state = POSTING_BOOK_PUB_IN_FLIGHT;
    CHECK(test, switch_source_kit_call(1u, 1000, switch_source_strict_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.is_under_way, 1u);
    post->state = POSTING_BOOK_POST_WITHDRAWN;
    CHECK(test, switch_source_kit_call(1u, 1000, switch_source_strict_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
    pub->state = POSTING_BOOK_PUB_DUE;
    CHECK(test, !switch_source_kit_call(1u, 1000, switch_source_strict_pub_place(0u), &item));
}

CTEST_SUITE("switch_source_strict",
    {"deletion_runs_under_way", switch_source_strict_test_deletion_runs_under_way},
    {"lost_waiting_pub_is_under_way", switch_source_strict_test_lost_waiting_pub_is_under_way},
    {"begun_event_keeps_a_call_that_is_out", switch_source_strict_test_begun_event_keeps_a_call_that_is_out})
