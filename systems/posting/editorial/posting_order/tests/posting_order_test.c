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

CTEST_SUITE("posting_order",
            {"nearest_event_first_then_undated_then_ended", t_nearest_event_first_then_undated_then_ended},
            {"equal_ranks_fall_back_to_stamp_kind_and_id", t_equal_ranks_fall_back_to_stamp_kind_and_id},
            {"walk_gives_every_key_once_and_no_hidden_one", t_walk_gives_every_key_once_and_no_hidden_one})
