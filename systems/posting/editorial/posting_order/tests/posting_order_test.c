#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_order/posting_order.h"

enum { ORDER_NOW = 1800000000, ORDER_DAY = 86400, ORDER_KEYS = 6 };

static int64_t order_rank(int64_t start_after_s, int64_t end_after_s) {
    return posting_order_rank((posting_order_event){.start_utc = ORDER_NOW + start_after_s, .end_utc = ORDER_NOW + end_after_s},
                              ORDER_NOW);
}

static void t_nearest_event_first_then_undated_then_ended(ctest_t *test) {
    int64_t undated = posting_order_rank((posting_order_event){.start_utc = 0, .end_utc = 0}, ORDER_NOW);
    CHECK(test, order_rank(60, 120) < order_rank(ORDER_DAY, ORDER_DAY));
    CHECK(test, order_rank(-60, 0) < order_rank(60, 120));
    CHECK(test, order_rank(ORDER_DAY, ORDER_DAY) < undated);
    CHECK(test, undated < order_rank(-60, -1));
    CHECK(test, order_rank(-60, -1) < order_rank(-ORDER_DAY, -60));
    CHECK(test, posting_order_rank((posting_order_event){.start_utc = POSTING_ORDER_UNDATED, .end_utc = INT64_MAX}, ORDER_NOW) ==
                    POSTING_ORDER_UNDATED);
    CHECK(test, posting_order_rank((posting_order_event){.start_utc = INT64_MIN, .end_utc = INT64_MIN}, ORDER_NOW) == undated);
}

static void t_equal_ranks_fall_back_to_stamp_kind_and_id(ctest_t *test) {
    posting_order_key left = {.rank = 1, .stamp = 1, .kind = 1u};
    posting_order_key right = left;
    CHECK(test, !posting_order_before(&left, &right));
    right.item_id[15] = 1u;
    CHECK(test, posting_order_before(&left, &right) && !posting_order_before(&right, &left));
    left.kind = 2u;
    CHECK(test, !posting_order_before(&left, &right) && posting_order_before(&right, &left));
    right.stamp = 2;
    CHECK(test, posting_order_before(&left, &right) && !posting_order_before(&right, &left));
    left.rank = 2;
    CHECK(test, !posting_order_before(&left, &right) && posting_order_before(&right, &left));
}

static posting_order_key order_next(const posting_order_key *keys, const posting_order_key *cursor) {
    posting_order_key best = {0};
    for (uint32_t index = 0; index < ORDER_KEYS; index++) posting_order_consider(&keys[index], cursor, &best);
    return best;
}

static void t_walk_gives_every_key_once_and_no_hidden_one(ctest_t *test) {
    static const int64_t ranks[ORDER_KEYS] = {5, 3, 9, 3, 1, 7};
    static const uint32_t wanted[ORDER_KEYS] = {4, 1, 3, 0, 5, 2};
    posting_order_key keys[ORDER_KEYS];
    posting_order_key cursor = {0};
    memset(keys, 0, sizeof keys);
    for (uint32_t index = 0; index < ORDER_KEYS; index++) {
        keys[index] = (posting_order_key){.rank = ranks[index], .stamp = index, .slot = index, .active = 1u};
    }
    for (uint32_t step = 0; step < ORDER_KEYS; step++) {
        cursor = order_next(keys, &cursor);
        CHECK(test, cursor.active != 0 && cursor.slot == wanted[step]);
    }
    CHECK(test, order_next(keys, &cursor).active == 0);
    cursor.active = 0;
    keys[4].rank = POSTING_ORDER_HIDDEN;
    CHECK_EQ_U64(test, order_next(keys, &cursor).slot, 1);
}

enum { ORDER_TRIAL_KEYS = 80 };

static posting_order_key order_test_items[41];
static posting_order_key order_test_trial_keys[ORDER_TRIAL_KEYS];
static posting_order_page order_test_page;

static uint64_t order_next_rand(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

static void order_put_id(posting_order_key *key, uint32_t value) {
    memset(key->item_id, 0, EDITORIAL_ID_BYTES);
    key->item_id[12] = (uint8_t)((value >> 24) & 0xFFu);
    key->item_id[13] = (uint8_t)((value >> 16) & 0xFFu);
    key->item_id[14] = (uint8_t)((value >> 8) & 0xFFu);
    key->item_id[15] = (uint8_t)(value & 0xFFu);
}

static posting_order_key order_make_key(int64_t rank, uint32_t slot, uint8_t kind, uint32_t item_num) {
    posting_order_key key = {.rank = rank, .stamp = 10, .slot = slot, .kind = kind, .active = 1u};
    order_put_id(&key, item_num);
    return key;
}

static void t_page_init_limits_and_null_checks(ctest_t *test) {
    CHECK(test, !posting_order_page_init(NULL, order_test_items, 1u, NULL));
    CHECK(test, !posting_order_page_init(&order_test_page, NULL, 1u, NULL));
    CHECK(test, posting_order_page_init(&order_test_page, NULL, 0u, NULL));
    CHECK_EQ_U64(test, order_test_page.cap, 0u);
    CHECK(test, posting_order_page_init(&order_test_page, order_test_items, 41u, NULL));
    CHECK_EQ_U64(test, order_test_page.cap, 41u);
    CHECK_EQ_U64(test, order_test_page.count, 0u);
    CHECK(test, !posting_order_page_init(&order_test_page, order_test_items, 42u, NULL));
    CHECK_EQ_U64(test, order_test_page.cap, 0u);
}

static void t_page_offer_ties_cursor_and_last_row(ctest_t *test) {
    posting_order_key cursor = order_make_key(5, 0u, 1u, 10u);
    posting_order_key dup = order_make_key(5, 99u, 1u, 10u);
    posting_order_key hidden = order_make_key(POSTING_ORDER_HIDDEN, 1u, 0u, 0u);
    posting_order_key equal_later = order_make_key(5, 2u, 2u, 10u);
    posting_order_key equal_first = order_make_key(5, 3u, 1u, 11u);
    posting_order_key equal_dup = order_make_key(5, 4u, 1u, 11u);
    posting_order_key third = order_make_key(5, 5u, 3u, 1u);
    posting_order_key fourth = order_make_key(5, 6u, 4u, 1u);
    CHECK(test, posting_order_page_init(&order_test_page, order_test_items, 3u, &cursor));
    posting_order_page_offer(&order_test_page, &hidden);
    posting_order_page_offer(&order_test_page, &cursor);
    posting_order_page_offer(&order_test_page, &dup);
    posting_order_page_offer(&order_test_page, &fourth);
    posting_order_page_offer(&order_test_page, &third);
    posting_order_page_offer(&order_test_page, &equal_later);
    posting_order_page_offer(&order_test_page, &equal_first);
    posting_order_page_offer(&order_test_page, &equal_dup);
    CHECK_EQ_U64(test, order_test_page.count, 3u);
    CHECK_EQ_U64(test, order_test_page.items[0].slot, 3u);
    CHECK_EQ_U64(test, order_test_page.items[1].slot, 2u);
    CHECK_EQ_U64(test, order_test_page.items[2].slot, 5u);
}

static void t_page_offer_keeps_last_row_at_edge_cap(ctest_t *test) {
    CHECK(test, posting_order_page_init(&order_test_page, order_test_items, 41u, NULL));
    for (uint32_t value = 60u; value >= 1u; value--) {
        posting_order_key key = {.rank = 1, .stamp = (int64_t)value, .slot = value, .active = 1u};
        order_put_id(&key, value);
        posting_order_page_offer(&order_test_page, &key);
    }
    CHECK_EQ_U64(test, order_test_page.count, 41u);
    CHECK_EQ_U64(test, order_test_page.items[0].slot, 1u);
    CHECK_EQ_U64(test, order_test_page.items[40].slot, 41u);
    for (uint32_t value = 42u; value <= 80u; value++) {
        posting_order_key key = {.rank = 1, .stamp = (int64_t)value, .slot = value, .active = 1u};
        order_put_id(&key, value);
        posting_order_page_offer(&order_test_page, &key);
    }
    CHECK_EQ_U64(test, order_test_page.count, 41u);
    CHECK_EQ_U64(test, order_test_page.items[40].slot, 41u);
}

static void order_check_trial(ctest_t *test, uint64_t *seed, uint32_t cap) {
    posting_order_key cursor = {0};
    for (uint32_t slot = 0u; slot < ORDER_TRIAL_KEYS; slot++) {
        uint64_t draw = order_next_rand(seed);
        int64_t rank = (draw % 7u == 0u) ? POSTING_ORDER_HIDDEN : (int64_t)(draw % 4u);
        order_test_trial_keys[slot] = (posting_order_key){.rank = rank, .stamp = (int64_t)((draw >> 8) % 3u),
                                                          .slot = slot, .kind = (uint8_t)((draw >> 16) % 3u), .active = 1u};
        order_put_id(&order_test_trial_keys[slot], (uint32_t)((draw >> 24) % 5u));
    }
    if (order_next_rand(seed) % 2u == 0u) cursor = order_test_trial_keys[order_next_rand(seed) % ORDER_TRIAL_KEYS];
    CHECK(test, posting_order_page_init(&order_test_page, order_test_items, cap, &cursor));
    for (uint32_t slot = 0u; slot < ORDER_TRIAL_KEYS; slot++) posting_order_page_offer(&order_test_page, &order_test_trial_keys[slot]);
    for (uint32_t step = 0u; step < cap; step++) {
        posting_order_key best = {0};
        for (uint32_t slot = 0u; slot < ORDER_TRIAL_KEYS; slot++) posting_order_consider(&order_test_trial_keys[slot], &cursor, &best);
        if (best.active == 0u) {
            CHECK_EQ_U64(test, order_test_page.count, step);
            return;
        }
        CHECK(test, step < order_test_page.count);
        CHECK_EQ_U64(test, order_test_page.items[step].slot, best.slot);
        cursor = best;
    }
    CHECK_EQ_U64(test, order_test_page.count, cap);
}

static void t_page_offer_matches_consider_walk(ctest_t *test) {
    uint64_t seed = 0x123456789abcdef1ull;
    for (uint32_t trial = 0u; trial < 200u; trial++) {
        order_check_trial(test, &seed, (trial % 41u) + 1u);
    }
}

CTEST_SUITE("posting_order",
            {"nearest_event_first_then_undated_then_ended", t_nearest_event_first_then_undated_then_ended},
            {"equal_ranks_fall_back_to_stamp_kind_and_id", t_equal_ranks_fall_back_to_stamp_kind_and_id},
            {"walk_gives_every_key_once_and_no_hidden_one", t_walk_gives_every_key_once_and_no_hidden_one},
            {"page_init_limits_and_null_checks", t_page_init_limits_and_null_checks},
            {"page_offer_ties_cursor_and_last_row", t_page_offer_ties_cursor_and_last_row},
            {"page_offer_keeps_last_row_at_edge_cap", t_page_offer_keeps_last_row_at_edge_cap},
            {"page_offer_matches_consider_walk", t_page_offer_matches_consider_walk})
