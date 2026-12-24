#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_kit.h"

enum { LATER = 496001, LAST = 496002, CROWD = 6, ORDERS = 720, NOBODY = 0 };

static uint32_t hour_of(size_t process, uint64_t number) {
    const outindex_digest key = outkit_digest(number);
    outindex_result found = {0};
    return outindex_find(outkit_index(process), &key, &found) ? found.hour : 0u;
}

static outindex_rc look_again(size_t process) {
    const outindex_rc said = outindex_hold(outkit_index(process));
    outindex_release(outkit_index(process));
    return said;
}

static outindex_rc use(size_t process, uint64_t number, uint32_t hour) {
    const outindex_digest key = outkit_digest(number);
    return outindex_use(outkit_index(process), &key, 1, hour);
}

static outindex_rc drop(size_t process, uint64_t number) {
    const outindex_digest key = outkit_digest(number);
    return outindex_drop(outkit_index(process), &key, 1);
}

static void setup(ctest_t *test) {
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
}

static void t_what_one_adds_the_others_find(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(1, 6), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, 5) && outkit_finds(1, 6) && outkit_finds(0, 5) && !outkit_finds(0, 6));
    CHECK_EQ_I64(test, look_again(0), OUTINDEX_OK);
    CHECK(test, outkit_finds(0, 6) && !outkit_finds(0, 7));
    CHECK_EQ_I64(test, outkit_open(2), OUTINDEX_OK);
    CHECK(test, outkit_finds(2, 5) && outkit_finds(2, 6));
    CHECK_EQ_U64(test, outindex_count(outkit_index(2)), 2);
}

static void t_a_new_owner_and_a_new_digest_replace_the_old_ones(ctest_t *test) {
    outindex_result result = outkit_result(5);
    outindex_result found = {0};
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    result.workspace = NOBODY;
    result.digest = outkit_digest(99);
    result.hour = 1;
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), &result, 1), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK(test, outindex_find(outkit_index(1), &result.key, &found));
    CHECK(test, found.workspace == NOBODY && found.edit == 5u && memcmp(&found.digest, &result.digest, sizeof found.digest) == 0);
    CHECK_EQ_U64(test, found.hour, outkit_result(5).hour);
    CHECK_EQ_U64(test, outindex_count(outkit_index(1)), 1);
}

static bool found_as(size_t process, const outindex_result *wanted) {
    outindex_result found = {0};
    if (look_again(process) != OUTINDEX_OK || !outindex_find(outkit_index(process), &wanted->key, &found)) return false;
    return memcmp(&found.digest, &wanted->digest, sizeof found.digest) == 0 && found.hour == wanted->hour;
}

static void t_the_same_key_twice_in_one_call_ends_as_the_last_one_said(ctest_t *test) {
    outindex_result pair[] = {outkit_result(5), outkit_result(5)};
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    pair[0].digest = outkit_digest(99);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), pair, 2), OUTINDEX_OK);
    CHECK(test, found_as(0, &pair[1]) && found_as(1, &pair[1]));
    pair[0] = outkit_result(6);
    pair[1] = outkit_result(6);
    pair[0].hour = LAST;
    pair[1].hour = LATER;
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), pair, 2), OUTINDEX_OK);
    CHECK(test, found_as(0, &pair[0]) && found_as(1, &pair[0]));
    CHECK_EQ_U64(test, outindex_count(outkit_index(1)), 2);
}

static void t_a_call_that_failed_leaves_what_the_file_has(ctest_t *test) {
    outindex_result pair[] = {outkit_result(5), outkit_result(6)};
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    pair[0].digest = outkit_digest(99);
    CHECK(test, outkit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), pair, 2), OUTINDEX_FAILED);
    CHECK(test, outkit_finds(0, 5) && !outkit_finds(0, 6));
    CHECK_EQ_U64(test, outindex_count(outkit_index(0)), 1);
}

static void t_the_last_use_only_goes_forward(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, use(0, 5, LAST), OUTINDEX_OK);
    CHECK_EQ_I64(test, use(1, 5, LATER), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(0), OUTINDEX_OK);
    CHECK_EQ_U64(test, hour_of(0, 5), LAST);
    CHECK_EQ_U64(test, hour_of(1, 5), LAST);
}

static void t_nothing_new_writes_nothing(ctest_t *test) {
    uint64_t steps;
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, use(0, 5, LATER), OUTINDEX_OK);
    steps = simfs_steps(outkit_disk());
    CHECK_EQ_I64(test, outkit_add(1, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, use(0, 5, LATER), OUTINDEX_OK);
    CHECK_EQ_I64(test, use(0, 77, LATER), OUTINDEX_OK);
    CHECK_EQ_I64(test, drop(0, 77), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_add(outkit_index(0), NULL, 0), OUTINDEX_OK);
    CHECK_EQ_U64(test, simfs_steps(outkit_disk()), steps);
}

static void t_what_is_gone_is_not_found(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(0, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK_EQ_I64(test, drop(0, 5), OUTINDEX_OK);
    CHECK(test, !outkit_finds(0, 5) && outkit_finds(0, 6));
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK(test, !outkit_finds(1, 5) && outkit_finds(1, 6));
    CHECK_EQ_I64(test, outkit_add(1, 5), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, 5));
}

static outindex_result crowded(uint32_t number) {
    static const uint64_t words[] = {0u, 1018231460777725123u};
    outindex_result result = outkit_result(number);
    memcpy(result.key.bytes, &words[number % 2u], sizeof words[0]);
    return result;
}

static bool only_these(uint32_t left) {
    outindex_result found;
    for (uint32_t number = 0; number < CROWD; number++) {
        const outindex_result wanted = crowded(number);
        const bool known = outindex_find(outkit_index(0), &wanted.key, &found);
        if (known != ((left >> number) % 2u == 1u)) return false;
        if (known && found.edit != wanted.edit) return false;
    }
    return true;
}

static bool drop_in_order(uint32_t order) {
    uint32_t left = (1u << CROWD) - 1u;
    for (uint32_t number = 0; number < CROWD; number++) {
        const outindex_result result = crowded(number);
        if (outindex_add(outkit_index(0), &result, 1) != OUTINDEX_OK) return false;
    }
    if (!only_these(left)) return false;
    for (uint32_t size = CROWD; size > 0u; size--) {
        uint32_t number = 0;
        uint32_t skip = order % size;
        order /= size;
        while ((left >> number) % 2u == 0u || skip-- > 0u) number++;
        const outindex_result result = crowded(number);
        left &= ~(1u << number);
        if (outindex_drop(outkit_index(0), &result.key, 1) != OUTINDEX_OK || !only_these(left)) return false;
    }
    return outindex_count(outkit_index(0)) == 0u;
}

static void t_keys_that_want_the_same_place_do_not_hide_each_other(ctest_t *test) {
    setup(test);
    for (uint32_t order = 0; order < ORDERS; order++) CHECK(test, drop_in_order(order));
}

static void t_every_row_can_be_visited(ctest_t *test) {
    outindex_result found = {0};
    uint64_t sum = 0;
    setup(test);
    for (uint64_t number = 1; number <= 4u; number++) CHECK_EQ_I64(test, outkit_add(0, number), OUTINDEX_OK);
    CHECK_EQ_I64(test, drop(0, 2), OUTINDEX_OK);
    for (uint32_t place = 0; outindex_at(outkit_index(0), place, &found); place++) sum += found.edit;
    CHECK_EQ_U64(test, sum, 1 + 3 + 4);
    CHECK_EQ_U64(test, outindex_count(outkit_index(0)), 3);
}

static void t_a_held_file_is_busy_after_one_second(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(0)), OUTINDEX_ARGUMENT);
    const uint64_t before = outkit_now();
    CHECK_EQ_I64(test, outkit_add(1, 5), OUTINDEX_BUSY);
    CHECK_EQ_U64(test, outkit_now() - before, OUTINDEX_WAIT_MS);
    CHECK_EQ_I64(test, outkit_open(2), OUTINDEX_BUSY);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(1, 6), OUTINDEX_BUSY);
    outindex_release(outkit_index(0));
    CHECK_EQ_I64(test, outkit_add(1, 6), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, 5) && outkit_finds(1, 6));
}

static void t_a_closed_index_answers_nothing(ctest_t *test) {
    outindex_ports ports;
    setup(test);
    CHECK_EQ_I64(test, outkit_add(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(0)), OUTINDEX_OK);
    outindex_close(outkit_index(0));
    CHECK_EQ_I64(test, outkit_add(1, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(0, 6), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(0)), OUTINDEX_ARGUMENT);
    CHECK(test, !outkit_finds(0, 5) && outindex_count(outkit_index(0)) == 0u);
    ports = outkit_index(1)->ports;
    ports.folder.len = 0;
    CHECK_EQ_I64(test, outindex_open(outkit_index(0), &ports), OUTINDEX_ARGUMENT);
    ports.folder.len = OUTINDEX_FOLDER_BYTES + 1;
    CHECK_EQ_I64(test, outindex_open(outkit_index(0), &ports), OUTINDEX_ARGUMENT);
}

CTEST_SUITE("outindex_result", {"what_one_adds_the_others_find", t_what_one_adds_the_others_find},
            {"a_new_owner_and_a_new_digest_replace_the_old_ones", t_a_new_owner_and_a_new_digest_replace_the_old_ones},
            {"the_same_key_twice_in_one_call_ends_as_the_last_one_said", t_the_same_key_twice_in_one_call_ends_as_the_last_one_said},
            {"a_call_that_failed_leaves_what_the_file_has", t_a_call_that_failed_leaves_what_the_file_has},
            {"the_last_use_only_goes_forward", t_the_last_use_only_goes_forward},
            {"nothing_new_writes_nothing", t_nothing_new_writes_nothing}, {"what_is_gone_is_not_found", t_what_is_gone_is_not_found},
            {"keys_that_want_the_same_place_do_not_hide_each_other", t_keys_that_want_the_same_place_do_not_hide_each_other},
            {"every_row_can_be_visited", t_every_row_can_be_visited},
            {"a_held_file_is_busy_after_one_second", t_a_held_file_is_busy_after_one_second},
            {"a_closed_index_answers_nothing", t_a_closed_index_answers_nothing})
