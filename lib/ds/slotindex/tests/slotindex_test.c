#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/slotindex/slotindex.h"

enum { FEW = 5, KEY_STEP = 3, FIRST_KEY = 700000, LONGEST_CHAIN = 16, KEY_BYTES = 16 };

static slotindex g_index;
static uint32_t g_keys[SLOTINDEX_SLOTS];
static uint32_t g_filled[SLOTINDEX_SLOTS];

static uint32_t find(uint32_t key) {
    uint32_t slot = slotindex_first(&g_index, slotindex_of_number(key));
    while (slot != SLOTINDEX_NONE && g_keys[slot] != key) slot = slotindex_next(&g_index, slot);
    return slot;
}

static void replace(uint32_t slot, uint32_t key) {
    if (g_keys[slot] != 0) slotindex_drop(&g_index, slotindex_of_number(g_keys[slot]), slot);
    g_keys[slot] = key;
    slotindex_add(&g_index, slotindex_of_number(key), slot);
}

static void start(void) {
    memset(&g_index, 0, sizeof g_index);
    memset(g_keys, 0, sizeof g_keys);
}

static void t_an_empty_index_has_no_slot(ctest_t *test) {
    uint32_t listed = 0;
    start();
    for (uint32_t bucket = 0; bucket < SLOTINDEX_SLOTS; bucket++) {
        if (slotindex_first(&g_index, bucket) != SLOTINDEX_NONE) listed++;
    }
    CHECK_EQ_U64(test, listed, 0);
    CHECK_EQ_U64(test, slotindex_next(&g_index, 0), SLOTINDEX_NONE);
}

static void t_a_bucket_lists_its_slots_newest_first(ctest_t *test) {
    uint32_t slot = 0;
    start();
    for (uint32_t index = 0; index < FEW; index++) slotindex_add(&g_index, 9, index * 10);
    slot = slotindex_first(&g_index, 9);
    for (uint32_t index = FEW; index > 0; index--) {
        CHECK_EQ_U64(test, slot, (index - 1) * 10);
        slot = slotindex_next(&g_index, slot);
    }
    CHECK_EQ_U64(test, slot, SLOTINDEX_NONE);
}

static void t_a_drop_leaves_the_other_slots_in_place(ctest_t *test) {
    for (uint32_t gone = 0; gone < FEW; gone++) {
        uint32_t seen = 0;
        start();
        for (uint32_t slot = 0; slot < FEW; slot++) slotindex_add(&g_index, 9, slot);
        slotindex_drop(&g_index, 9, gone);
        slotindex_drop(&g_index, 9, gone);
        for (uint32_t slot = slotindex_first(&g_index, 9); slot != SLOTINDEX_NONE; slot = slotindex_next(&g_index, slot)) {
            CHECK(test, slot != gone);
            seen++;
        }
        CHECK_EQ_U64(test, seen, FEW - 1);
    }
}

static void t_a_full_ring_replaced_twice_finds_only_what_it_holds(ctest_t *test) {
    uint32_t wrong = 0;
    start();
    for (uint32_t number = 0; number < 3 * SLOTINDEX_SLOTS; number++) {
        replace(number % SLOTINDEX_SLOTS, FIRST_KEY + number * KEY_STEP);
    }
    for (uint32_t number = 0; number < 3 * SLOTINDEX_SLOTS; number++) {
        uint32_t wanted = number < 2 * SLOTINDEX_SLOTS ? SLOTINDEX_NONE : number % SLOTINDEX_SLOTS;
        if (find(FIRST_KEY + number * KEY_STEP) != wanted) wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static uint32_t longest(void) {
    uint32_t most = 0;
    for (uint32_t bucket = 0; bucket < SLOTINDEX_SLOTS; bucket++) most = g_filled[bucket] > most ? g_filled[bucket] : most;
    return most;
}

static void t_keys_spread_over_the_buckets(ctest_t *test) {
    unsigned char bytes[KEY_BYTES] = {0};
    memset(g_filled, 0, sizeof g_filled);
    for (uint32_t number = 0; number < SLOTINDEX_SLOTS; number++) g_filled[slotindex_of_number(FIRST_KEY + number)]++;
    CHECK(test, longest() <= LONGEST_CHAIN);
    memset(g_filled, 0, sizeof g_filled);
    for (uint32_t number = 0; number < SLOTINDEX_SLOTS; number++) {
        memcpy(bytes + 4, &number, sizeof number);
        g_filled[slotindex_of_bytes(bytes, sizeof bytes)]++;
    }
    CHECK(test, longest() <= LONGEST_CHAIN);
}

static void t_a_slot_or_a_link_out_of_range_is_none(ctest_t *test) {
    static slotindex before;
    start();
    slotindex_add(&g_index, 3, SLOTINDEX_SLOTS);
    slotindex_add(&g_index, 3, UINT32_MAX);
    slotindex_drop(&g_index, 3, UINT32_MAX);
    CHECK_EQ_MEM(test, &g_index, sizeof g_index, &before, sizeof before);
    g_index.first[3] = UINT32_MAX;
    CHECK_EQ_U64(test, slotindex_first(&g_index, 3), SLOTINDEX_NONE);
    slotindex_drop(&g_index, 3, 0);
    CHECK_EQ_U64(test, slotindex_next(&g_index, UINT32_MAX), SLOTINDEX_NONE);
    slotindex_add(&g_index, SLOTINDEX_SLOTS + 5u, 8);
    CHECK_EQ_U64(test, slotindex_first(&g_index, 5), 8);
}

static void t_a_drop_ends_on_a_loop(ctest_t *test) {
    start();
    slotindex_add(&g_index, 3, 1);
    slotindex_add(&g_index, 3, 2);
    g_index.after[1] = 3;
    slotindex_drop(&g_index, 3, 7);
    CHECK_EQ_U64(test, slotindex_first(&g_index, 3), 2);
}

CTEST_SUITE("slotindex",
            {"an_empty_index_has_no_slot", t_an_empty_index_has_no_slot},
            {"a_bucket_lists_its_slots_newest_first", t_a_bucket_lists_its_slots_newest_first},
            {"a_drop_leaves_the_other_slots_in_place", t_a_drop_leaves_the_other_slots_in_place},
            {"a_full_ring_replaced_twice_finds_only_what_it_holds", t_a_full_ring_replaced_twice_finds_only_what_it_holds},
            {"keys_spread_over_the_buckets", t_keys_spread_over_the_buckets},
            {"a_slot_or_a_link_out_of_range_is_none", t_a_slot_or_a_link_out_of_range_is_none},
            {"a_drop_ends_on_a_loop", t_a_drop_ends_on_a_loop})
