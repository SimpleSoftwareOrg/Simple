#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/measurering/measurering.h"

enum { SMALL = 88, BLOCK = 1008, KIND = 7, LARGE_KIND = 65535, EARLY = -5, CUTS = 60, LONG_BODY = 40, BLOCKS = 63 };

static uint8_t g_storage[MEASURERING_STORAGE_LEAST];
static uint8_t g_body[MEASURERING_RECORD_MOST];
static uint8_t g_copy[MEASURERING_RECORD_MOST];
static measurering g_ring;

static uint64_t put(uint16_t count) {
    measurering_record record = {.bytes = g_body, .kind = KIND, .count = count};
    return measurering_add(&g_ring, &record);
}

static void put_many(uint32_t many, uint16_t count) {
    for (uint32_t index = 0; index < many; index++) (void)put(count);
}

static void begin(ctest_t *test) {
    CHECK(test, measurering_init(&g_ring, g_storage, sizeof g_storage));
}

static void holds(ctest_t *test, uint64_t oldest, uint64_t next, uint64_t used) {
    CHECK_EQ_U64(test, g_ring.oldest, oldest);
    CHECK_EQ_U64(test, g_ring.next, next);
    CHECK_EQ_U64(test, g_ring.end - g_ring.begin, used);
}

static void t_the_ring_forgets_the_oldest_first(ctest_t *test) {
    begin(test);
    put_many(630, SMALL);
    holds(test, 1, 631, 65520);
    CHECK_EQ_U64(test, put(MEASURERING_RECORD_MOST), 631);
    holds(test, 11, 632, 65520);
    CHECK_EQ_U64(test, put(0), 632);
    holds(test, 11, 633, 65536);
    CHECK_EQ_U64(test, put(1), 633);
    holds(test, 12, 634, 65449);
}

static void t_exactly_full_keeps_all(ctest_t *test) {
    begin(test);
    put_many(64, BLOCK);
    holds(test, 1, 65, 65536);
    CHECK_EQ_U64(test, put(0), 65);
    holds(test, 2, 66, 64528);
}

static void t_empty_records_count_too(ctest_t *test) {
    static const measurering_record empty = {.kind = KIND};
    begin(test);
    for (uint32_t index = 0; index < 4096; index++) (void)measurering_add(&g_ring, &empty);
    holds(test, 1, 4097, 65536);
    CHECK_EQ_U64(test, measurering_add(&g_ring, &empty), 4097);
    holds(test, 2, 4098, 65536);
}

static void t_a_record_that_is_too_long_takes_no_number(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, put(MEASURERING_RECORD_MOST), 1);
    CHECK_EQ_U64(test, put(MEASURERING_RECORD_MOST + 1), 0);
    CHECK_EQ_U64(test, put(UINT16_MAX), 0);
    CHECK_EQ_U64(test, put(3), 2);
    holds(test, 1, 3, 1059);
}

static void t_the_storage_has_two_borders(ctest_t *test) {
    static const uint32_t bad[] = {MEASURERING_STORAGE_LEAST - 1, MEASURERING_STORAGE_MOST + 1, 0, UINT32_MAX};
    static const uint32_t good[] = {MEASURERING_STORAGE_LEAST, MEASURERING_STORAGE_LEAST + 1, MEASURERING_STORAGE_MOST};
    measurering_walk walk;
    measurering_record record;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !measurering_init(&g_ring, g_storage, bad[index]));
        CHECK_EQ_U64(test, put(0), 0);
        CHECK_EQ_U64(test, measurering_after(&g_ring, 0, &walk), MEASURERING_END);
        CHECK_EQ_U64(test, measurering_next(&g_ring, &walk, g_copy, &record), MEASURERING_END);
        holds(test, 1, 1, 0);
    }
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK(test, measurering_init(&g_ring, g_storage, good[index]));
        holds(test, 1, 1, 0);
    }
}

static void is_last_whole(ctest_t *test, const uint8_t body[LONG_BODY]) {
    measurering_walk walk;
    measurering_record record = {0};
    CHECK_EQ_U64(test, measurering_after(&g_ring, 64, &walk), MEASURERING_FOUND);
    CHECK_EQ_U64(test, measurering_next(&g_ring, &walk, g_copy, &record), MEASURERING_FOUND);
    CHECK_EQ_U64(test, record.number, 65);
    CHECK_EQ_I64(test, record.time_ms, EARLY);
    CHECK_EQ_U64(test, record.kind, LARGE_KIND);
    CHECK_EQ_U64(test, record.count, LONG_BODY);
    CHECK(test, record.bytes == g_copy && memcmp(g_copy, body, LONG_BODY) == 0);
    CHECK_EQ_U64(test, measurering_next(&g_ring, &walk, g_copy, &record), MEASURERING_END);
}

static void t_a_record_across_the_end_is_whole(ctest_t *test) {
    uint8_t body[LONG_BODY];
    measurering_record last = {.time_ms = EARLY, .bytes = body, .kind = LARGE_KIND, .count = LONG_BODY};
    for (uint8_t index = 0; index < LONG_BODY; index++) body[index] = (KIND + index) & UINT8_MAX;
    for (uint16_t cut = 0; cut <= CUTS; cut++) {
        begin(test);
        put_many(BLOCKS, BLOCK);
        (void)put((BLOCK - cut) & UINT16_MAX);
        CHECK_EQ_U64(test, measurering_add(&g_ring, &last), 65);
        CHECK_EQ_U64(test, g_ring.oldest, cut < LONG_BODY + MEASURERING_HEAD_BYTES ? 2 : 1);
        is_last_whole(test, body);
    }
}

CTEST_SUITE("measurering",
            {"the_ring_forgets_the_oldest_first", t_the_ring_forgets_the_oldest_first},
            {"exactly_full_keeps_all", t_exactly_full_keeps_all},
            {"empty_records_count_too", t_empty_records_count_too},
            {"a_record_that_is_too_long_takes_no_number", t_a_record_that_is_too_long_takes_no_number},
            {"the_storage_has_two_borders", t_the_storage_has_two_borders},
            {"a_record_across_the_end_is_whole", t_a_record_across_the_end_is_whole})
