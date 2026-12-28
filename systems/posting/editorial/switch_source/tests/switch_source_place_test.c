#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

static const uint64_t SWITCH_SOURCE_PLACE_LIVE_ONE = 0x3624cc54451d8db9u;
static const uint64_t SWITCH_SOURCE_PLACE_LIVE_TWO = 0x17b28d66f11e3f0eu;
static const uint64_t SWITCH_SOURCE_PLACE_TEST_ONE = 0x1c30158a21847a92u;

static uint32_t switch_source_place_pub_place(uint32_t slot) {
    return (uint32_t)POSTING_CONTENT_POSTS_CAP + slot;
}

static posting_content_post *switch_source_place_post(void) {
    posting_content_post *post;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    if (post == NULL) return NULL;
    if (!switch_source_kit_approve(post, PC_FORM_SEND)) return NULL;
    post->state = POSTING_BOOK_POST_SCHEDULED;
    post->due_utc = 5000;
    return post;
}

static void switch_source_place_test_channel_route_account_and_none(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    post = switch_source_place_post();
    CHECK(test, post != NULL);
    switch_source_kit_place(1u, "chat-one");
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.place_sum, SWITCH_SOURCE_PLACE_LIVE_ONE);
    switch_source_kit_account(1u, POSTING_ROUTE_ACCOUNT_TEST);
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.place_sum, SWITCH_SOURCE_PLACE_TEST_ONE);
    switch_source_kit_account(1u, POSTING_ROUTE_ACCOUNT_LIVE);
    switch_source_kit_route_place(1u, "chat-two");
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.place_sum, SWITCH_SOURCE_PLACE_LIVE_TWO);
    switch_source_kit_state()->places.routes[0].enabled = 0u;
    switch_source_kit_place(1u, "");
    CHECK(test, switch_source_kit_call(1u, 0, 0u, &item));
    CHECK_EQ_U64(test, item.place_sum, 0u);
}

static void switch_source_place_test_deletion_keeps_old_place(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    post = switch_source_place_post();
    switch_source_kit_place(1u, "chat-one");
    pub = switch_source_kit_pub(2u, post);
    CHECK(test, pub != NULL);
    if (pub == NULL) return;
    pub->state = POSTING_BOOK_PUB_LIVE;
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    switch_source_kit_pub_sent(pub);
    switch_source_kit_place(1u, "chat-two");
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_place_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_DELETION);
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_PLACE);
    CHECK_EQ_U64(test, item.place_sum, SWITCH_SOURCE_PLACE_LIVE_ONE);
}

CTEST_SUITE("switch_source_place",
    {"channel_route_account_and_none", switch_source_place_test_channel_route_account_and_none},
    {"deletion_keeps_old_place", switch_source_place_test_deletion_keeps_old_place})
