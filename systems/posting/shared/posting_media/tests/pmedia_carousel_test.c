#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_media/posting_media.h"

static posting_media_carousel_item pmedia_test_carousel_item(uint8_t slot, uint8_t total, const char *identifier,
                                                             uint8_t length) {
    posting_media_carousel_item item;
    memset(&item, 0, sizeof item);
    if (identifier != NULL && length <= POSTING_MEDIA_CONTAINER_ID_MAX) {
        memcpy(item.container_id, identifier, length);
    }
    item.id_len = length;
    item.slot = slot;
    item.total = total;
    return item;
}

static void pmedia_test_carousel_ready_common(posting_media_carousel_ready *ready, const unsigned char *tail,
                                              size_t tail_len, uint16_t id_bytes) {
    memset(ready, 0, sizeof *ready);
    ready->tail = tail;
    ready->tail_len = tail_len;
    ready->container_id_bytes = id_bytes;
    ready->channel = 1;
    ready->slot = 1;
    ready->total = 2;
}

static void pmedia_test_carousel_add_clears_replaced_id_tail(ctest_t *test) {
    static posting_media_carousel_state state;
    posting_media_carousel_item item = pmedia_test_carousel_item(2, 3, "ctr_first", 9);
    char expected[32];
    memset(&state, 0, sizeof state);
    CHECK(test, posting_media_carousel_add(&state, &item));
    CHECK_EQ_U64(test, state.done, 2);
    CHECK_EQ_U64(test, state.total, 3);
    CHECK_EQ_U64(test, state.id_lens[1], 9);
    item = pmedia_test_carousel_item(2, 3, "ab", 2);
    CHECK(test, posting_media_carousel_add(&state, &item));
    memset(expected, 0, sizeof expected);
    memcpy(expected, "ab", 2);
    CHECK_EQ_U64(test, state.id_lens[1], 2);
    CHECK_EQ_MEM(test, state.ids[1], 32, expected, 32);
    CHECK_EQ_U64(test, state.id_lens[0], 0);
}

static void pmedia_test_carousel_add_accepts_total_bounds(ctest_t *test) {
    static posting_media_carousel_state state;
    posting_media_carousel_item item;
    memset(&state, 0, sizeof state);
    item = pmedia_test_carousel_item(2, 2, "a", 1);
    CHECK(test, posting_media_carousel_add(&state, &item));
    CHECK_EQ_U64(test, state.total, 2);
    CHECK_EQ_U64(test, state.done, 2);
    CHECK_EQ_MEM(test, state.ids[1], 1, "a", 1);
    item = pmedia_test_carousel_item(4, 4, "AZaz09_-", 8);
    CHECK(test, posting_media_carousel_add(&state, &item));
    CHECK_EQ_U64(test, state.total, 4);
    CHECK_EQ_U64(test, state.done, 4);
    CHECK_EQ_U64(test, state.id_lens[3], 8);
}

static void pmedia_test_carousel_add_rejects_bounds_and_bad_ids(ctest_t *test) {
    static posting_media_carousel_state state;
    static const char id32[] = "12345678901234567890123456789012";
    posting_media_carousel_item item;
    memset(&state, 0, sizeof state);
    item = pmedia_test_carousel_item(1, 1, "a", 1);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = pmedia_test_carousel_item(1, 5, "a", 1);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = pmedia_test_carousel_item(0, 2, "a", 1);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = pmedia_test_carousel_item(5, 4, "a", 1);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = pmedia_test_carousel_item(1, 2, "a", 0);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = pmedia_test_carousel_item(1, 2, id32, 32);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    item = pmedia_test_carousel_item(1, 2, "bad id", 6);
    CHECK(test, !posting_media_carousel_add(&state, &item));
    CHECK(test, !posting_media_carousel_add(NULL, &item));
    CHECK(test, !posting_media_carousel_add(&state, NULL));
    CHECK_EQ_U64(test, state.total, 0);
    CHECK_EQ_U64(test, state.done, 0);
}

static void pmedia_test_carousel_ready_add_records_valid_item(ctest_t *test) {
    static posting_media_carousel_state state;
    static const unsigned char tail[] = "ctr_ready";
    posting_media_carousel_ready ready;
    memset(&state, 0, sizeof state);
    pmedia_test_carousel_ready_common(&ready, tail, 9, 9);
    CHECK(test, posting_media_carousel_ready_add(&state, &ready));
    CHECK_EQ_U64(test, state.total, 2);
    CHECK_EQ_U64(test, state.done, 1);
    CHECK_EQ_U64(test, state.id_lens[0], 9);
    CHECK_EQ_MEM(test, state.ids[0], 9, "ctr_ready", 9);
}

static void pmedia_test_carousel_ready_add_accepts_31_byte_id(ctest_t *test) {
    static posting_media_carousel_state state;
    static unsigned char tail[31];
    posting_media_carousel_ready ready;
    memset(&state, 0, sizeof state);
    memset(tail, 'q', sizeof tail);
    pmedia_test_carousel_ready_common(&ready, tail, 31, 31);
    ready.channel = 16;
    ready.slot = 4;
    ready.total = 4;
    CHECK(test, posting_media_carousel_ready_add(&state, &ready));
    CHECK_EQ_U64(test, state.total, 4);
    CHECK_EQ_U64(test, state.done, 4);
    CHECK_EQ_U64(test, state.id_lens[3], 31);
    CHECK_EQ_MEM(test, state.ids[3], 31, tail, 31);
}

static void pmedia_test_carousel_ready_add_rejects_bounds(ctest_t *test) {
    static posting_media_carousel_state state;
    static unsigned char tail[32];
    posting_media_carousel_ready ready;
    memset(&state, 0, sizeof state);
    memset(tail, 't', sizeof tail);
    pmedia_test_carousel_ready_common(&ready, tail, 2, 2);
    CHECK(test, !posting_media_carousel_ready_add(NULL, &ready));
    CHECK(test, !posting_media_carousel_ready_add(&state, NULL));
    ready.channel = 0;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.channel = 17;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.channel = 1;
    ready.slot = 0;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.slot = 5;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.slot = 1;
    ready.total = 1;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.total = 5;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.total = 2;
    ready.slot = 3;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    CHECK_EQ_U64(test, state.total, 0);
    CHECK_EQ_U64(test, state.done, 0);
}

static void pmedia_test_carousel_ready_add_rejects_container_and_tail(ctest_t *test) {
    static posting_media_carousel_state state;
    static unsigned char tail[32];
    posting_media_carousel_ready ready;
    memset(&state, 0, sizeof state);
    memset(tail, 't', sizeof tail);
    pmedia_test_carousel_ready_common(&ready, tail, 2, 2);
    ready.container_id_bytes = 0;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.container_id_bytes = 32;
    ready.tail_len = 32;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.container_id_bytes = 1;
    ready.tail = NULL;
    ready.tail_len = 0;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    ready.tail = tail;
    ready.tail_len = 1;
    ready.container_id_bytes = 2;
    CHECK(test, !posting_media_carousel_ready_add(&state, &ready));
    CHECK_EQ_U64(test, state.total, 0);
    CHECK_EQ_U64(test, state.done, 0);
}

static void pmedia_test_item_digit_maps_zero_to_three(ctest_t *test) {
    uint8_t index = 9;
    CHECK(test, posting_media_item_digit('0', &index));
    CHECK_EQ_U64(test, index, 0);
    CHECK(test, posting_media_item_digit('1', &index));
    CHECK_EQ_U64(test, index, 1);
    CHECK(test, posting_media_item_digit('2', &index));
    CHECK_EQ_U64(test, index, 2);
    CHECK(test, posting_media_item_digit('3', &index));
    CHECK_EQ_U64(test, index, 3);
    CHECK(test, !posting_media_item_digit('4', &index));
    CHECK(test, !posting_media_item_digit('9', &index));
    CHECK(test, !posting_media_item_digit('a', &index));
    CHECK(test, !posting_media_item_digit(0, &index));
    CHECK(test, !posting_media_item_digit('1', NULL));
    CHECK_EQ_U64(test, index, 3);
}

static void pmedia_test_id_zero_checks_all_bytes(ctest_t *test) {
    static const uint8_t zeroes[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    uint8_t values[8] = {0, 0, 0, 0, 1, 0, 0, 0};
    CHECK(test, posting_media_id_zero(zeroes, 8));
    CHECK(test, posting_media_id_zero(zeroes, 0));
    CHECK(test, posting_media_id_zero(NULL, 0));
    CHECK(test, !posting_media_id_zero(values, 8));
    CHECK(test, !posting_media_id_zero(values, 5));
    CHECK(test, posting_media_id_zero(values, 4));
}

CTEST_SUITE("posting_media_carousel",
            {"add_clears_replaced_id_tail", pmedia_test_carousel_add_clears_replaced_id_tail},
            {"add_accepts_total_bounds", pmedia_test_carousel_add_accepts_total_bounds},
            {"add_rejects_bounds_and_bad_ids", pmedia_test_carousel_add_rejects_bounds_and_bad_ids},
            {"ready_add_records_valid_item", pmedia_test_carousel_ready_add_records_valid_item},
            {"ready_add_accepts_31_byte_id", pmedia_test_carousel_ready_add_accepts_31_byte_id},
            {"ready_add_rejects_bounds", pmedia_test_carousel_ready_add_rejects_bounds},
            {"ready_add_rejects_container_and_tail", pmedia_test_carousel_ready_add_rejects_container_and_tail},
            {"item_digit_maps_zero_to_three", pmedia_test_item_digit_maps_zero_to_three},
            {"id_zero_checks_all_bytes", pmedia_test_id_zero_checks_all_bytes})
