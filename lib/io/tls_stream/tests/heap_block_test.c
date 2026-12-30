#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "mbedtls/platform.h"

#include "ctest/ctest.h"
#include "lib/io/tls_stream/src/internal.h"

enum {
    UNIT = 16,
    GUARD = 64,
    ARENA = 1024,
    UNITS = ARENA / UNIT,
    SMALL_BLOCKS = 32,
    HELD = 24,
    STEPS = 20000
};

typedef struct tls_blocks_place {
    alignas(16) unsigned char bytes[GUARD + ARENA + GUARD];
} tls_blocks_place;

typedef struct tls_blocks_model {
    bool taken[UNITS];
    size_t first[HELD];
    size_t count[HELD];
    unsigned char *held[HELD];
    unsigned char fill[HELD];
} tls_blocks_model;

static tls_obj_t object;
static tls_blocks_place place;
static unsigned char *const arena = place.bytes + GUARD;
static unsigned char *blocks[SMALL_BLOCKS + 1];
static tls_blocks_model model;

static bool begin(void)
{
    tls_release(&object);
    memset(&object, 0, sizeof object);
    memset(&place, 0, sizeof place);
    tls_heap_setup(&object.heap, arena, ARENA);
    return tls_claim(&object);
}

static unsigned char *get(size_t size)
{
    return mbedtls_calloc(1, size);
}

static bool all_zero(const unsigned char *bytes, size_t len)
{
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

static bool all_are(const unsigned char *bytes, size_t len, unsigned char value)
{
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != value) {
            return false;
        }
    }
    return true;
}

static bool whole_again(void)
{
    unsigned char *all;
    if (object.heap.used != 0 || object.heap.broken || !all_zero(arena + UNIT, ARENA - UNIT)) {
        return false;
    }
    all = get(1008);
    if (all != arena + UNIT || object.heap.used != 1024) {
        return false;
    }
    mbedtls_free(all);
    return object.heap.used == 0;
}

static size_t fill_up(void)
{
    size_t count = 0;
    while (count < SMALL_BLOCKS + 1) {
        blocks[count] = get(16);
        if (blocks[count] == NULL) {
            break;
        }
        count++;
    }
    return count;
}

static void t_the_whole_arena_fits(ctest_t *test)
{
    unsigned char *all;
    CHECK(test, begin());
    all = get(1008);
    CHECK(test, all == arena + 16);
    CHECK_EQ_U64(test, object.heap.used, 1024);
    CHECK(test, !object.heap.failed);
    CHECK(test, get(1) == NULL);
    CHECK(test, object.heap.failed);
    mbedtls_free(all);
    CHECK(test, whole_again());
}

static void t_one_byte_more_than_the_arena_holds_does_not_fit(ctest_t *test)
{
    CHECK(test, begin());
    CHECK(test, get(1009) == NULL);
    CHECK(test, object.heap.failed);
    CHECK_EQ_U64(test, object.heap.used, 0);
    CHECK_EQ_U64(test, object.heap.peak, 0);
    CHECK(test, whole_again());
}

static void t_thirty_two_small_blocks_fit_and_the_next_does_not(ctest_t *test)
{
    CHECK(test, begin());
    CHECK_EQ_U64(test, fill_up(), 32);
    CHECK_EQ_U64(test, object.heap.used, 1024);
    CHECK_EQ_U64(test, object.heap.peak, 1024);
    CHECK(test, object.heap.failed);
    CHECK(test, object.heap.holes == NULL);
    mbedtls_free(blocks[17]);
    CHECK(test, get(17) == NULL);
    CHECK(test, get(16) == blocks[17]);
    CHECK(test, get(1) == NULL);
    for (size_t index = 0; index < SMALL_BLOCKS; index++) {
        mbedtls_free(blocks[index]);
    }
    CHECK(test, whole_again());
}

static void t_a_rest_too_small_for_a_block_goes_with_the_block(ctest_t *test)
{
    unsigned char *most;
    unsigned char *last;
    CHECK(test, begin());
    most = get(976);
    CHECK_EQ_U64(test, object.heap.used, 992);
    last = get(16);
    CHECK(test, last == arena + 1008);
    mbedtls_free(last);
    mbedtls_free(most);
    CHECK(test, whole_again());
    most = get(977);
    CHECK_EQ_U64(test, object.heap.used, 1024);
    CHECK(test, get(1) == NULL);
    mbedtls_free(most);
    CHECK(test, whole_again());
}

static void t_a_request_for_nothing_is_a_block_of_its_own(ctest_t *test)
{
    unsigned char *none;
    unsigned char *other;
    CHECK(test, begin());
    none = mbedtls_calloc(0, 8);
    other = mbedtls_calloc(8, 0);
    CHECK(test, none == arena + 16);
    CHECK(test, other == arena + 48);
    CHECK_EQ_U64(test, object.heap.used, 64);
    mbedtls_free(none);
    mbedtls_free(other);
    CHECK(test, whole_again());
}

static void t_every_order_of_giving_back_makes_the_arena_whole(ctest_t *test)
{
    static const uint8_t orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    for (size_t row = 0; row < 6; row++) {
        CHECK(test, begin());
        blocks[0] = get(100);
        blocks[1] = get(200);
        blocks[2] = get(650);
        CHECK(test, blocks[2] != NULL && object.heap.holes == NULL);
        for (size_t step = 0; step < 3; step++) {
            mbedtls_free(blocks[orders[row][step]]);
        }
        CHECK(test, whole_again());
    }
}

static void t_the_lowest_hole_that_is_large_enough_is_taken(ctest_t *test)
{
    CHECK(test, begin());
    CHECK_EQ_U64(test, fill_up(), 32);
    mbedtls_free(blocks[20]);
    mbedtls_free(blocks[21]);
    mbedtls_free(blocks[4]);
    mbedtls_free(blocks[28]);
    mbedtls_free(blocks[12]);
    CHECK(test, get(48) == blocks[20]);
    CHECK(test, get(16) == blocks[4]);
    CHECK(test, get(16) == blocks[12]);
    CHECK(test, get(16) == blocks[28]);
    CHECK(test, object.heap.holes == NULL);
}

static void t_a_block_given_back_is_wiped_and_a_new_one_is_zero(ctest_t *test)
{
    unsigned char *first;
    unsigned char *second;
    CHECK(test, begin());
    first = get(200);
    second = get(200);
    if (first == NULL || second == NULL) {
        CHECK(test, false);
        return;
    }
    memset(first, 0xA5, 208);
    memset(second, 0x5A, 208);
    mbedtls_free(first);
    CHECK(test, all_zero(first + 16, 192));
    CHECK(test, all_are(second, 208, 0x5A));
    CHECK(test, get(208) == first);
    CHECK(test, all_zero(first, 208));
    mbedtls_free(first);
    mbedtls_free(second);
    CHECK(test, whole_again());
}

static void t_the_bytes_beside_the_arena_stay(ctest_t *test)
{
    CHECK(test, begin());
    memset(place.bytes, 0xC3, GUARD);
    memset(arena + ARENA, 0xC3, GUARD);
    CHECK_EQ_U64(test, fill_up(), 32);
    for (size_t index = 0; index < SMALL_BLOCKS; index++) {
        memset(blocks[index], 0xFF, 16);
    }
    for (size_t index = 0; index < SMALL_BLOCKS; index++) {
        mbedtls_free(blocks[index]);
    }
    CHECK(test, whole_again());
    CHECK(test, all_are(place.bytes, GUARD, 0xC3));
    CHECK(test, all_are(arena + ARENA, GUARD, 0xC3));
}

static void three_blocks(void)
{
    (void) begin();
    for (size_t index = 0; index < 3; index++) {
        blocks[index] = get(48);
        if (blocks[index] != NULL) {
            memset(blocks[index], 0x5A, 48);
        }
    }
}

static bool refused(void *pointer)
{
    static unsigned char kept[ARENA];
    size_t used = object.heap.used;
    memcpy(kept, arena, ARENA);
    mbedtls_free(pointer);
    return object.heap.broken && object.heap.used == used && memcmp(kept, arena, ARENA) == 0 && get(1) == NULL &&
           object.heap.failed;
}

static void t_a_block_given_back_twice_is_refused(ctest_t *test)
{
    three_blocks();
    mbedtls_free(blocks[1]);
    CHECK(test, !object.heap.broken);
    CHECK_EQ_U64(test, object.heap.used, 128);
    CHECK(test, refused(blocks[1]));
}

static void t_a_block_swallowed_by_its_neighbour_is_refused(ctest_t *test)
{
    three_blocks();
    mbedtls_free(blocks[0]);
    mbedtls_free(blocks[1]);
    CHECK(test, !object.heap.broken);
    CHECK(test, refused(blocks[1]));
    three_blocks();
    mbedtls_free(blocks[2]);
    CHECK(test, !object.heap.broken);
    CHECK(test, refused(blocks[2]));
}

static void t_a_foreign_pointer_is_refused(ctest_t *test)
{
    static alignas(16) unsigned char elsewhere[64];
    three_blocks();
    CHECK(test, refused(elsewhere + 32));
    three_blocks();
    CHECK(test, refused(arena - 16));
    three_blocks();
    CHECK(test, refused(arena));
    three_blocks();
    CHECK(test, refused(arena + 1024));
    three_blocks();
    CHECK(test, refused(arena + 1040));
    three_blocks();
    CHECK(test, refused(blocks[1] + 1));
    three_blocks();
    CHECK(test, refused(blocks[1] + 8));
    three_blocks();
    CHECK(test, refused(blocks[1] - 16));
    three_blocks();
    CHECK(test, refused(blocks[1] + 16));
}

static bool refused_with_header(size_t marked, size_t before)
{
    size_t header[2] = {marked, before};
    three_blocks();
    memcpy(blocks[1] + 16, header, sizeof header);
    return refused(blocks[1] + 32);
}

static void t_bytes_that_look_like_a_header_are_refused(ctest_t *test)
{
    CHECK(test, refused_with_header(32 + 10, 0));
    CHECK(test, refused_with_header(16 + 10, 0));
    CHECK(test, refused_with_header(10, 0));
    CHECK(test, refused_with_header(4096 + 10, 0));
    CHECK(test, refused_with_header(SIZE_MAX - 5, 0));
}

static void t_a_short_header_is_refused_when_the_one_behind_agrees(ctest_t *test)
{
    size_t headers[4] = {16 + 10, 0, 16 + 10, 16};
    three_blocks();
    memcpy(blocks[1] + 16, headers, sizeof headers);
    CHECK(test, refused(blocks[1] + 32));
}

static bool refused_with_header_at(size_t offset, size_t size, size_t behind)
{
    size_t marked = size + 10;
    three_blocks();
    memcpy(place.bytes + offset, &marked, sizeof marked);
    memcpy(arena + ARENA, &behind, sizeof behind);
    return refused(place.bytes + offset + 16);
}

static void t_a_header_in_a_wrong_place_is_refused(ctest_t *test)
{
    CHECK(test, refused_with_header_at(GUARD - 16, 1040, 0));
    CHECK(test, refused_with_header_at(GUARD + 24, 992, 992));
    CHECK(test, refused_with_header_at(GUARD + 1008, 32, 0));
    CHECK(test, refused_with_header_at(GUARD + 1040, 32, 0));
}

static void t_the_other_blocks_can_still_be_given_back(ctest_t *test)
{
    three_blocks();
    mbedtls_free(blocks[1]);
    CHECK(test, refused(blocks[1]));
    mbedtls_free(blocks[0]);
    mbedtls_free(blocks[2]);
    CHECK_EQ_U64(test, object.heap.used, 0);
    CHECK(test, all_zero(arena + UNIT, ARENA - UNIT));
}

static void t_giving_back_nothing_is_nothing(ctest_t *test)
{
    three_blocks();
    mbedtls_free(NULL);
    CHECK(test, !object.heap.broken);
    CHECK_EQ_U64(test, object.heap.used, 192);
    tls_release(&object);
    mbedtls_free(blocks[0]);
    CHECK(test, !object.heap.broken);
    CHECK_EQ_U64(test, object.heap.used, 192);
    CHECK(test, get(16) == NULL);
}

static size_t model_room(size_t first, size_t most)
{
    size_t room = 0;
    while (room < most && first + room < UNITS && !model.taken[first + room]) {
        room++;
    }
    return room;
}

static size_t model_first_fit(size_t need)
{
    size_t first = 0;
    while (first < UNITS && model_room(first, need) < need) {
        first++;
    }
    return first;
}

static void model_mark(size_t slot, bool taken)
{
    for (size_t index = 0; index < model.count[slot]; index++) {
        model.taken[model.first[slot] + index] = taken;
    }
}

static bool model_take(size_t slot, size_t size, unsigned char fill)
{
    size_t need = size <= 16 ? 2 : (size + 31) / UNIT;
    size_t first = model_first_fit(need);
    unsigned char *got = get(size);
    if (first == UNITS) {
        return got == NULL;
    }
    if (got != arena + (first + 1) * UNIT || !all_zero(got, size)) {
        return false;
    }
    if (model_room(first, need + 2) == need + 1) {
        need++;
    }
    model.first[slot] = first;
    model.count[slot] = need;
    model.held[slot] = got;
    model.fill[slot] = fill;
    memset(got, fill, (need - 1) * UNIT);
    model_mark(slot, true);
    return true;
}

static bool model_give(size_t slot)
{
    bool same = all_are(model.held[slot], (model.count[slot] - 1) * UNIT, model.fill[slot]);
    model_mark(slot, false);
    mbedtls_free(model.held[slot]);
    model.held[slot] = NULL;
    return same;
}

static size_t model_used(void)
{
    size_t units = 0;
    for (size_t index = 0; index < UNITS; index++) {
        units += model.taken[index] ? 1U : 0U;
    }
    return units * UNIT;
}

static bool model_step(uint32_t dice, unsigned char fill)
{
    size_t slot = (dice >> 8) % HELD;
    bool good = model.held[slot] != NULL ? model_give(slot) : model_take(slot, (dice >> 16) % 150U, fill);
    return good && object.heap.used == model_used() && !object.heap.broken;
}

static void t_a_long_run_places_every_block_as_a_plain_search_would(ctest_t *test)
{
    uint32_t dice = 20261224;
    uint32_t step = 0;
    CHECK(test, begin());
    memset(&model, 0, sizeof model);
    while (step < STEPS && model_step(dice, (unsigned char) (step % 255U + 1U))) {
        dice = dice * 1664525U + 1013904223U;
        step++;
    }
    CHECK_EQ_U64(test, step, 20000);
    CHECK(test, object.heap.failed);
    for (size_t slot = 0; slot < HELD; slot++) {
        CHECK(test, model.held[slot] == NULL || model_give(slot));
    }
    CHECK(test, whole_again());
}

CTEST_SUITE("tls_stream_blocks",
    { "the_whole_arena_fits", t_the_whole_arena_fits },
    { "one_byte_more_than_the_arena_holds_does_not_fit", t_one_byte_more_than_the_arena_holds_does_not_fit },
    { "thirty_two_small_blocks_fit_and_the_next_does_not", t_thirty_two_small_blocks_fit_and_the_next_does_not },
    { "a_rest_too_small_for_a_block_goes_with_the_block", t_a_rest_too_small_for_a_block_goes_with_the_block },
    { "a_request_for_nothing_is_a_block_of_its_own", t_a_request_for_nothing_is_a_block_of_its_own },
    { "every_order_of_giving_back_makes_the_arena_whole", t_every_order_of_giving_back_makes_the_arena_whole },
    { "the_lowest_hole_that_is_large_enough_is_taken", t_the_lowest_hole_that_is_large_enough_is_taken },
    { "a_block_given_back_is_wiped_and_a_new_one_is_zero", t_a_block_given_back_is_wiped_and_a_new_one_is_zero },
    { "the_bytes_beside_the_arena_stay", t_the_bytes_beside_the_arena_stay },
    { "a_block_given_back_twice_is_refused", t_a_block_given_back_twice_is_refused },
    { "a_block_swallowed_by_its_neighbour_is_refused", t_a_block_swallowed_by_its_neighbour_is_refused },
    { "a_foreign_pointer_is_refused", t_a_foreign_pointer_is_refused },
    { "bytes_that_look_like_a_header_are_refused", t_bytes_that_look_like_a_header_are_refused },
    { "a_short_header_is_refused_when_the_one_behind_agrees", t_a_short_header_is_refused_when_the_one_behind_agrees },
    { "a_header_in_a_wrong_place_is_refused", t_a_header_in_a_wrong_place_is_refused },
    { "the_other_blocks_can_still_be_given_back", t_the_other_blocks_can_still_be_given_back },
    { "giving_back_nothing_is_nothing", t_giving_back_nothing_is_nothing },
    { "a_long_run_places_every_block_as_a_plain_search_would", t_a_long_run_places_every_block_as_a_plain_search_would })
