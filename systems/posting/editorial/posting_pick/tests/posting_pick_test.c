#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_pick/posting_pick.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum {
    PICK_TEST_MANY = 100,
    PICK_TEST_PASS = POSTS_CAP + PUBLICATIONS_CAP
};

static posts_state pick_test_posts;
static publications_book pick_test_pubs;
static int64_t pick_test_post_rank[POSTS_CAP];
static int64_t pick_test_pub_rank[PUBLICATIONS_CAP];
static uint8_t pick_test_post_waits[POSTS_CAP];
static posting_order_pages pick_test_pages;
static uint64_t pick_test_looked_at;
static posting_order_key pick_test_chosen[POSTING_ORDER_PAGE_MAX];

static const posting_pick_lists PICK_TEST_LISTS = {.posts = &pick_test_posts, .pubs = &pick_test_pubs, .post_rank = pick_test_post_rank,
                                                   .pub_rank = pick_test_pub_rank, .post_waits = pick_test_post_waits,
                                                   .pages = &pick_test_pages, .looked_at = &pick_test_looked_at};

static void pick_test_reset(uint32_t shown) {
    memset(&pick_test_posts, 0, sizeof(pick_test_posts));
    memset(&pick_test_pubs, 0, sizeof(pick_test_pubs));
    memset(pick_test_post_waits, 0, sizeof(pick_test_post_waits));
    pick_test_looked_at = 0u;
    for (uint32_t slot = 0u; slot < POSTS_CAP; slot++) {
        pick_test_posts.entries[slot].post_id[0] = 1u;
        pick_test_posts.entries[slot].post_id[1] = (uint8_t)(slot & 0xffu);
        pick_test_posts.entries[slot].post_id[2] = (uint8_t)(slot >> 8u);
        pick_test_post_rank[slot] = slot < shown ? (int64_t)(shown - slot) : POSTING_ORDER_HIDDEN;
    }
    for (uint32_t slot = 0u; slot < PUBLICATIONS_CAP; slot++) pick_test_pub_rank[slot] = POSTING_ORDER_HIDDEN;
}

static uint32_t pick_test_after(const uint8_t *after, size_t total, posting_pick_target *target) {
    *target = (posting_pick_target){.chosen = pick_test_chosen, .total = total, .rows = 3u, .first_rows = 3u};
    return posting_pick_select(&PICK_TEST_LISTS, after, target);
}

static void pick_test_nothing(ctest_t *test) {
    posting_order_key cursor = {0};
    posting_pick_target target;
    pick_test_reset(0u);
    CHECK_EQ_U64(test, posting_pick_fill(&PICK_TEST_LISTS, &cursor, 5u), 0u);
    CHECK(test, posting_pick_skip(&PICK_TEST_LISTS, 0u, &cursor));
    CHECK(test, !posting_pick_skip(&PICK_TEST_LISTS, 1u, &cursor));
    CHECK_EQ_U64(test, pick_test_after(NULL, 0u, &target), 0u);
}

static void pick_test_batches(ctest_t *test) {
    CHECK_EQ_U64(test, posting_pick_batch(0u), 0u);
    CHECK_EQ_U64(test, posting_pick_batch(40u), 40u);
    CHECK_EQ_U64(test, posting_pick_batch(41u), 41u);
    CHECK_EQ_U64(test, posting_pick_batch(SIZE_MAX), 41u);
}

static void pick_test_every_offset(ctest_t *test) {
    pick_test_reset(PICK_TEST_MANY);
    for (uint32_t offset = 0u; offset < PICK_TEST_MANY; offset++) {
        posting_order_key cursor = {0};
        CHECK(test, posting_pick_skip(&PICK_TEST_LISTS, offset, &cursor));
        CHECK_EQ_U64(test, posting_pick_fill(&PICK_TEST_LISTS, &cursor, 1u), 1u);
        CHECK_EQ_U64(test, pick_test_pages.keys[0].slot, PICK_TEST_MANY - 1u - offset);
    }
}

static void pick_test_end_of_list(ctest_t *test) {
    posting_order_key cursor = {0};
    pick_test_reset(PICK_TEST_MANY);
    CHECK(test, posting_pick_skip(&PICK_TEST_LISTS, PICK_TEST_MANY, &cursor));
    CHECK_EQ_U64(test, posting_pick_fill(&PICK_TEST_LISTS, &cursor, 1u), 0u);
    cursor = (posting_order_key){0};
    CHECK(test, !posting_pick_skip(&PICK_TEST_LISTS, PICK_TEST_MANY + 1u, &cursor));
}

static void pick_test_kinds(ctest_t *test) {
    posting_order_key cursor = {0};
    uint8_t held_id[EDITORIAL_ID_BYTES] = {0};
    pick_test_reset(2u);
    pick_test_post_waits[1] = POSTING_VIEW_GROUP_HELD;
    pick_test_posts.entries[1].revision = 2u;
    pick_test_posts.entries[1].channel = 1u;
    pick_test_pub_rank[7] = 9;
    pick_test_pubs.records[7].pub_id[0] = 77u;
    CHECK(test, publications_key(pick_test_posts.entries[1].post_id, 2u, 1u, held_id));
    CHECK_EQ_U64(test, posting_pick_fill(&PICK_TEST_LISTS, &cursor, 5u), 3u);
    CHECK_EQ_U64(test, pick_test_pages.keys[0].kind, POSTING_VIEW_ROW_HELD);
    CHECK(test, memcmp(pick_test_pages.keys[0].item_id, held_id, EDITORIAL_ID_BYTES) == 0);
    CHECK_EQ_U64(test, pick_test_pages.keys[1].kind, POSTING_VIEW_ROW_POST);
    CHECK_EQ_U64(test, pick_test_pages.keys[2].kind, POSTING_VIEW_ROW_PUB);
    CHECK_EQ_U64(test, pick_test_pages.keys[2].item_id[0], 77u);
}

static void pick_test_page_behind(ctest_t *test) {
    posting_pick_target target;
    pick_test_reset(5u);
    CHECK_EQ_U64(test, pick_test_after(pick_test_posts.entries[3].post_id, 5u, &target), 3u);
    CHECK_EQ_U64(test, target.offset, 2u);
    CHECK_EQ_U64(test, pick_test_chosen[0].slot, 2u);
    CHECK_EQ_U64(test, pick_test_chosen[2].slot, 0u);
    CHECK_EQ_U64(test, pick_test_looked_at, 2u * PICK_TEST_PASS);
}

static void pick_test_page_first(ctest_t *test) {
    static const uint8_t UNKNOWN[EDITORIAL_ID_BYTES] = {200u};
    posting_pick_target target;
    pick_test_reset(5u);
    CHECK_EQ_U64(test, pick_test_after(UNKNOWN, 5u, &target), 3u);
    CHECK_EQ_U64(test, target.offset, 0u);
    CHECK_EQ_U64(test, pick_test_chosen[0].slot, 4u);
    CHECK_EQ_U64(test, pick_test_looked_at, PICK_TEST_PASS);
    CHECK_EQ_U64(test, pick_test_after(pick_test_posts.entries[0].post_id, 5u, &target), 3u);
    CHECK_EQ_U64(test, target.offset, 0u);
    CHECK_EQ_U64(test, pick_test_chosen[0].slot, 4u);
}

CTEST_SUITE("posting_pick",
            {"pick_test_nothing", pick_test_nothing},
            {"pick_test_batches", pick_test_batches},
            {"pick_test_every_offset", pick_test_every_offset},
            {"pick_test_end_of_list", pick_test_end_of_list},
            {"pick_test_kinds", pick_test_kinds},
            {"pick_test_page_behind", pick_test_page_behind},
            {"pick_test_page_first", pick_test_page_first})
