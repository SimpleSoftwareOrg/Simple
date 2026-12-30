#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

enum {
    POSTING_ANSWER_LINES_OFFER_SLOTS_MAX = 200,
    POSTING_ANSWER_LINES_OFFER_OTHER_POSTS = 23,
    POSTING_ANSWER_LINES_OFFER_DISTRACTOR_POSTS = 9
};

static posts_state posting_answer_lines_offer_posts;
static posting_order_key posting_answer_lines_offer_page_keys[POSTING_ORDER_PAGE_MAX];
static uint32_t posting_answer_lines_offer_old_slots[POSTING_ANSWER_LINES_OFFER_SLOTS_MAX];
static uint32_t posting_answer_lines_offer_new_slots[POSTING_ANSWER_LINES_OFFER_SLOTS_MAX];
static uint32_t posting_answer_lines_offer_slot;

static void posting_answer_lines_offer_set_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    if (number > UINT8_MAX) return;
    out[EDITORIAL_ID_BYTES - 1u] = (uint8_t)number;
}

static void posting_answer_lines_offer_add(uint8_t event_tag, uint8_t post_tag, uint32_t state_slot) {
    static const uint8_t channels[4] = {1u, 2u, 3u, 4u};
    static const uint8_t states[6] = {
        EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_APPROVED_STATE,
        EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE};
    static const char langs[2][EDITORIAL_LANG_BYTES] = {"en", "bg"};
    posts_entry *entry;
    uint32_t number;
    if (posting_answer_lines_offer_slot >= POSTS_CAP) return;
    number = posting_answer_lines_offer_slot + 1u;
    entry = &posting_answer_lines_offer_posts.entries[posting_answer_lines_offer_slot];
    *entry = (posts_entry){.channel = channels[number % 4u], .state = states[state_slot % 6u], .revision = 1u};
    memcpy(entry->lang, langs[number % 2u], EDITORIAL_LANG_BYTES);
    memset(entry->event_id, event_tag, EDITORIAL_ID_BYTES);
    posting_answer_lines_offer_set_id(entry->post_id, post_tag, number);
    posting_answer_lines_offer_slot += 1u;
}

static void posting_answer_lines_offer_seed(uint32_t count) {
    posts_init(&posting_answer_lines_offer_posts);
    posting_answer_lines_offer_slot = 0u;
    for (uint32_t index = 0u; index < count; index++) posting_answer_lines_offer_add(0x71u, 0x31u, index);
    for (uint32_t index = 0u; index < POSTING_ANSWER_LINES_OFFER_OTHER_POSTS; index++) {
        posting_answer_lines_offer_add(0x72u, 0x32u, index + 3u);
    }
    for (uint32_t index = 0u; index < POSTING_ANSWER_LINES_OFFER_DISTRACTOR_POSTS; index++) {
        posting_answer_lines_offer_add(0x73u, 0x33u, 5u);
    }
}

static posting_order_key posting_answer_lines_offer_old_next(const uint8_t event_id[EDITORIAL_ID_BYTES],
                                                             const posting_order_key *cursor) {
    posting_order_key best = {0};
    for (uint32_t index = 0u; index < POSTS_CAP; index++) {
        const posts_entry *entry = &posting_answer_lines_offer_posts.entries[index];
        posting_order_key candidate = {.rank = posting_answer_lines_where_rank(entry), .slot = index, .active = 1u};
        if (entry->state < EDITORIAL_POST_DRAFT || entry->state > EDITORIAL_POST_WITHDRAWN_STATE) continue;
        if (memcmp(entry->event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        memcpy(candidate.item_id, entry->post_id, EDITORIAL_ID_BYTES);
        posting_order_consider(&candidate, cursor, &best);
    }
    return best;
}

static uint32_t posting_answer_lines_offer_old_walk(const uint8_t event_id[EDITORIAL_ID_BYTES], uint32_t *slots) {
    posting_order_key cursor = {0};
    uint32_t total = 0u;
    for (;;) {
        posting_order_key best = posting_answer_lines_offer_old_next(event_id, &cursor);
        if (best.active == 0u) break;
        slots[total] = best.slot;
        total += 1u;
        cursor = best;
    }
    return total;
}

static uint32_t posting_answer_lines_offer_walk(const uint8_t event_id[EDITORIAL_ID_BYTES], uint32_t *slots,
                                                uint32_t *passes) {
    posting_order_key cursor = {0};
    uint32_t total = 0u;
    uint32_t pass_count = 0u;
    for (;;) {
        posting_order_page page;
        if (!posting_order_page_init(&page, posting_answer_lines_offer_page_keys, POSTING_ORDER_PAGE_MAX, &cursor)) break;
        posting_answer_lines_offer_of_event(&posting_answer_lines_offer_posts, event_id, &page);
        pass_count += 1u;
        for (uint32_t index = 0u; index < page.count; index++) {
            slots[total] = page.items[index].slot;
            total += 1u;
        }
        if (page.count < page.cap) break;
        cursor = page.items[page.count - 1u];
    }
    *passes = pass_count;
    return total;
}

static void posting_answer_lines_offer_check_size(ctest_t *test, uint32_t count) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint32_t passes = 0u;
    uint32_t old_count;
    uint32_t new_count;
    memset(event_id, 0x71, EDITORIAL_ID_BYTES);
    posting_answer_lines_offer_seed(count);
    old_count = posting_answer_lines_offer_old_walk(event_id, posting_answer_lines_offer_old_slots);
    new_count = posting_answer_lines_offer_walk(event_id, posting_answer_lines_offer_new_slots, &passes);
    CHECK_EQ_U64(test, old_count, count);
    CHECK_EQ_U64(test, new_count, old_count);
    CHECK_EQ_MEM(test, posting_answer_lines_offer_new_slots, new_count * sizeof(uint32_t),
                 posting_answer_lines_offer_old_slots, old_count * sizeof(uint32_t));
}

static void posting_answer_lines_offer_matches_old_way_for_event_sizes(ctest_t *test) {
    static const uint32_t sizes[7] = {0u, 1u, 40u, 41u, 42u, 82u, 100u};
    for (uint32_t index = 0u; index < 7u; index++) posting_answer_lines_offer_check_size(test, sizes[index]);
}

static void posting_answer_lines_offer_passes_for_zero_41_and_100(ctest_t *test) {
    static const uint32_t counts[3] = {0u, 41u, 100u};
    static const uint32_t wanted[3] = {1u, 2u, 3u};
    uint8_t event_id[EDITORIAL_ID_BYTES];
    memset(event_id, 0x71, EDITORIAL_ID_BYTES);
    for (uint32_t index = 0u; index < 3u; index++) {
        uint32_t passes = 0u;
        uint32_t total = 0u;
        posting_answer_lines_offer_seed(counts[index]);
        total = posting_answer_lines_offer_walk(event_id, posting_answer_lines_offer_new_slots, &passes);
        CHECK_EQ_U64(test, total, counts[index]);
        CHECK_EQ_U64(test, passes, wanted[index]);
    }
}

static void posting_answer_lines_offer_ignores_posts_of_another_event(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint32_t passes = 0u;
    uint32_t total;
    memset(event_id, 0x71, EDITORIAL_ID_BYTES);
    posting_answer_lines_offer_seed(3u);
    total = posting_answer_lines_offer_walk(event_id, posting_answer_lines_offer_new_slots, &passes);
    CHECK_EQ_U64(test, total, 3u);
    CHECK_EQ_U64(test, passes, 1u);
}

static void posting_answer_lines_offer_page_of_41_keys_does_not_end_the_list(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint32_t passes = 0u;
    uint32_t total;
    memset(event_id, 0x71, EDITORIAL_ID_BYTES);
    posting_answer_lines_offer_seed(42u);
    total = posting_answer_lines_offer_walk(event_id, posting_answer_lines_offer_new_slots, &passes);
    CHECK_EQ_U64(test, total, 42u);
    CHECK_EQ_U64(test, passes, 2u);
}

static void posting_answer_lines_offer_pages_continue_after_their_last_key(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint32_t passes = 0u;
    uint32_t total;
    uint32_t unique = 0u;
    memset(event_id, 0x71, EDITORIAL_ID_BYTES);
    posting_answer_lines_offer_seed(82u);
    total = posting_answer_lines_offer_walk(event_id, posting_answer_lines_offer_new_slots, &passes);
    for (uint32_t index = 0u; index < total; index++) {
        bool seen_before = false;
        for (uint32_t check_index = 0u; check_index < index; check_index++) {
            if (posting_answer_lines_offer_new_slots[check_index] == posting_answer_lines_offer_new_slots[index]) seen_before = true;
        }
        if (!seen_before) unique += 1u;
    }
    CHECK_EQ_U64(test, total, 82u);
    CHECK_EQ_U64(test, unique, 82u);
}

CTEST_SUITE("posting_answer_lines_offer",
            {"matches_old_way_for_event_sizes", posting_answer_lines_offer_matches_old_way_for_event_sizes},
            {"passes_for_zero_41_and_100", posting_answer_lines_offer_passes_for_zero_41_and_100},
            {"ignores_posts_of_another_event", posting_answer_lines_offer_ignores_posts_of_another_event},
            {"page_of_41_keys_does_not_end_the_list", posting_answer_lines_offer_page_of_41_keys_does_not_end_the_list},
            {"pages_continue_after_their_last_key", posting_answer_lines_offer_pages_continue_after_their_last_key})
