#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/attemptfile/tests/attemptkit.h"

enum { MORE = 300, STEP = 10, FIRST = 1000 };

static attemptkit_records records;
static attemptkit_records seen;
static attemptkit_file file;

static attemptfile_key key_of(uint64_t seq) {
    return (attemptfile_key){seq, 1, 1};
}

static bool closes(uint64_t seq) {
    const attemptfile_key key = key_of(seq);
    return attemptfile_close(&records.closed, &key);
}

static bool is_closed(uint64_t seq) {
    const attemptfile_key key = key_of(seq);
    return attemptfile_is_closed(&records.closed, &key);
}

static uint32_t close_many(uint64_t first, uint32_t count) {
    uint32_t done = 0;
    for (uint32_t index = 0; index < count; index++) {
        done += closes(first + (uint64_t)index * STEP) ? 1u : 0u;
    }
    return done;
}

static bool reads_back(void) {
    return attemptkit_write(&file, &records, ATTEMPTKIT_CLOSED) && attemptkit_read(&file, &seen, ATTEMPTKIT_CLOSED)
        && memcmp(&seen.closed, &records.closed, sizeof seen.closed) == 0;
}

static void t_a_closed_key_stays_closed_after_300_more(ctest_t *test) {
    memset(&records, 0, sizeof records);
    CHECK(test, closes(FIRST));
    CHECK_EQ_U64(test, close_many(FIRST + STEP, MORE), MORE);
    CHECK_EQ_U64(test, records.closed.count, ATTEMPTFILE_CLOSED_KEYS);
    for (uint32_t index = 0; index <= MORE; index++) {
        CHECK(test, is_closed(FIRST + (uint64_t)index * STEP));
    }
    CHECK(test, reads_back());
}

static void t_without_a_floor_only_listed_keys_are_closed(ctest_t *test) {
    memset(&records, 0, sizeof records);
    CHECK(test, !is_closed(1));
    CHECK_EQ_U64(test, close_many(FIRST, ATTEMPTFILE_CLOSED_KEYS), ATTEMPTFILE_CLOSED_KEYS);
    CHECK_EQ_U64(test, records.closed.floor.seq, 0);
    CHECK(test, !is_closed(FIRST - 1));
}

static void t_a_key_above_the_floor_is_open(ctest_t *test) {
    memset(&records, 0, sizeof records);
    CHECK_EQ_U64(test, close_many(FIRST, ATTEMPTFILE_CLOSED_KEYS + 1u), ATTEMPTFILE_CLOSED_KEYS + 1u);
    CHECK_EQ_U64(test, records.closed.floor.seq, FIRST);
    CHECK(test, is_closed(1));
    CHECK(test, is_closed(FIRST - 1));
    CHECK(test, is_closed(FIRST));
    CHECK(test, !is_closed(FIRST + 1));
    CHECK(test, !is_closed(FIRST + STEP - 1));
    CHECK(test, is_closed(FIRST + STEP));
    CHECK(test, !is_closed(FIRST + ATTEMPTFILE_CLOSED_KEYS * STEP + 1));
}

static void t_keys_in_any_order_give_the_same_list(ctest_t *test) {
    memset(&records, 0, sizeof records);
    for (uint32_t index = MORE; index > 0u; index--) {
        CHECK(test, closes((uint64_t)index * STEP));
    }
    CHECK_EQ_U64(test, records.closed.count, ATTEMPTFILE_CLOSED_KEYS);
    CHECK_EQ_U64(test, records.closed.floor.seq, (MORE - ATTEMPTFILE_CLOSED_KEYS) * STEP);
    CHECK(test, reads_back());
    seen = records;
    memset(&records, 0, sizeof records);
    CHECK_EQ_U64(test, close_many(STEP, MORE), MORE);
    CHECK(test, memcmp(&seen, &records, sizeof seen) == 0);
}

static void t_a_key_closed_twice_takes_one_place(ctest_t *test) {
    memset(&records, 0, sizeof records);
    CHECK(test, closes(5) && closes(5));
    CHECK_EQ_U64(test, records.closed.count, 1);
    CHECK(test, reads_back());
}

static void t_a_key_of_another_epoch_or_cluster_is_not_taken(ctest_t *test) {
    const attemptfile_key epoch = {5, 1, 2};
    const attemptfile_key cluster = {5, 2, 1};
    const attemptfile_key none = {0, 1, 1};
    memset(&records, 0, sizeof records);
    CHECK(test, !attemptfile_close(&records.closed, &none));
    CHECK(test, closes(5));
    seen = records;
    CHECK(test, !attemptfile_close(&records.closed, &epoch) && !attemptfile_is_closed(&records.closed, &epoch));
    CHECK(test, !attemptfile_close(&records.closed, &cluster) && !attemptfile_is_closed(&records.closed, &cluster));
    CHECK(test, !attemptfile_close(&records.closed, &none) && !attemptfile_is_closed(&records.closed, &none));
    CHECK(test, memcmp(&seen, &records, sizeof seen) == 0);
}

static void t_an_empty_list_reads_back(ctest_t *test) {
    memset(&records, 0, sizeof records);
    CHECK(test, reads_back());
}

static bool refused(const attemptfile_closed *closed) {
    attemptkit_sample(&records);
    if (!attemptkit_write(&file, &records, ATTEMPTKIT_CLOSED)) {
        return false;
    }
    memcpy(file.bytes + sizeof(uint32_t[2]), closed, sizeof *closed);
    records.closed = *closed;
    return attemptkit_seal(&file) && !attemptkit_read(&file, &seen, ATTEMPTKIT_CLOSED) && attemptkit_zeros(&seen, ATTEMPTKIT_CLOSED)
        && !attemptkit_write(&file, &records, ATTEMPTKIT_CLOSED);
}

static void t_a_list_out_of_order_is_refused(ctest_t *test) {
    static const attemptfile_closed bad[] = {
        {.floor = {7, 1, 1}, .count = 2, .seqs = {9, 8}},
        {.floor = {7, 1, 1}, .count = 2, .seqs = {9, 9}},
        {.floor = {7, 1, 1}, .count = 1, .seqs = {7}},
        {.floor = {0, 1, 1}, .count = 1, .seqs = {0}},
        {.floor = {0, 1, 1}, .count = 1, .seqs = {3, 4}},
        {.floor = {7, 1, 1}},
        {.floor = {0, 1, 1}},
        {.floor = {0, 0, 1}, .count = 1, .seqs = {3}},
        {.floor = {0, 1, 0}, .count = 1, .seqs = {3}},
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_U64(test, refused(&bad[index]) ? index : UINT64_MAX, index);
    }
}

static void t_a_count_above_a_full_list_is_refused(ctest_t *test) {
    static attemptfile_closed full;
    memset(&full, 0, sizeof full);
    full.floor = key_of(0);
    full.count = ATTEMPTFILE_CLOSED_KEYS;
    for (uint64_t place = 0; place < ATTEMPTFILE_CLOSED_KEYS; place++) {
        full.seqs[place] = place + 1u;
    }
    records.closed = full;
    CHECK(test, reads_back());
    full.count = ATTEMPTFILE_CLOSED_KEYS + 1u;
    CHECK(test, refused(&full));
    full.count = UINT64_MAX;
    CHECK(test, refused(&full));
}

CTEST_SUITE("attemptfile_closed",
            {"a_closed_key_stays_closed_after_300_more", t_a_closed_key_stays_closed_after_300_more},
            {"a_key_above_the_floor_is_open", t_a_key_above_the_floor_is_open},
            {"without_a_floor_only_listed_keys_are_closed", t_without_a_floor_only_listed_keys_are_closed},
            {"keys_in_any_order_give_the_same_list", t_keys_in_any_order_give_the_same_list},
            {"a_key_closed_twice_takes_one_place", t_a_key_closed_twice_takes_one_place},
            {"a_key_of_another_epoch_or_cluster_is_not_taken", t_a_key_of_another_epoch_or_cluster_is_not_taken},
            {"an_empty_list_reads_back", t_an_empty_list_reads_back},
            {"a_list_out_of_order_is_refused", t_a_list_out_of_order_is_refused},
            {"a_count_above_a_full_list_is_refused", t_a_count_above_a_full_list_is_refused})
