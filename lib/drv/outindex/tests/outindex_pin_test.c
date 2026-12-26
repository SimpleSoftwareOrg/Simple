#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_kit.h"

enum { SMALL_BYTES = 256 };

static outindex_digest many[OUTINDEX_PINS + 1];
static uint8_t bytes[SMALL_BYTES];

static void setup(ctest_t *test) {
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
}

static outindex_rc pin(size_t process, uint64_t number) {
    const outindex_digest digest = outkit_digest(number);
    return outindex_pin(outkit_index(process), &digest, 1);
}

static outindex_rc unpin(size_t process, uint64_t number) {
    const outindex_digest digest = outkit_digest(number);
    return outindex_unpin(outkit_index(process), &digest, 1);
}

static uint64_t times_pinned(size_t process, uint64_t number) {
    const outindex_digest wanted = outkit_digest(number);
    outindex_pinned pinned;
    uint64_t times = 0;
    if (outindex_hold(outkit_index(process)) != OUTINDEX_OK) return UINT64_MAX;
    for (uint32_t place = 0; place < OUTINDEX_PLACES; place++) {
        if (outindex_pins(outkit_index(process), place, &pinned) != OUTINDEX_OK) times = UINT64_MAX;
        for (size_t row = 0; row < pinned.count; row++) times += memcmp(&pinned.digests[row], &wanted, sizeof wanted) == 0 ? 1u : 0u;
    }
    outindex_release(outkit_index(process));
    return times;
}

static void t_everybody_sees_the_pins_of_the_living(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(1, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(1, 6), OUTINDEX_OK);
    for (size_t process = 0; process < 2u; process++) {
        CHECK_EQ_U64(test, times_pinned(process, 5), 2);
        CHECK_EQ_U64(test, times_pinned(process, 6), 1);
        CHECK_EQ_U64(test, times_pinned(process, 7), 0);
    }
    CHECK(test, outkit_size("pins-00") > 0u && outkit_size("pins-01") > outkit_size("pins-00"));
}

static void t_the_pins_of_the_dead_go_and_their_place_is_free(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(1, 6), OUTINDEX_OK);
    outkit_die(0);
    CHECK(test, outkit_size("pins-00") > 0u);
    CHECK_EQ_U64(test, times_pinned(1, 5), 0);
    CHECK_EQ_U64(test, times_pinned(1, 6), 1);
    CHECK_EQ_U64(test, outkit_size("pins-00"), 0);
    CHECK_EQ_I64(test, outkit_open(2), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(2, 7), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(1, 7), 1);
    CHECK(test, outkit_size("pins-00") > 0u && outkit_size("pins-02") == 0u);
}

static void t_a_new_owner_of_a_place_does_not_inherit(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    outindex_close(outkit_index(0));
    CHECK_EQ_I64(test, pin(1, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_open(2), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(2, 5), 0);
    CHECK_EQ_U64(test, times_pinned(2, 6), 1);
}

static void t_two_pins_need_two_unpins(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, unpin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(0, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, unpin(0, 5), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(1, 5), 1);
    CHECK_EQ_I64(test, unpin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, unpin(0, 5), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(1, 5), 0);
    CHECK_EQ_U64(test, times_pinned(1, 6), 1);
    CHECK_EQ_I64(test, unpin(0, 6), OUTINDEX_OK);
    CHECK_EQ_U64(test, outkit_size("pins-00"), 0);
}

static void t_a_full_list_is_refused_whole(ctest_t *test) {
    setup(test);
    for (uint64_t number = 0; number <= OUTINDEX_PINS; number++) many[number] = outkit_digest(number);
    CHECK_EQ_I64(test, outindex_pin(outkit_index(0), many, OUTINDEX_PINS + 1), OUTINDEX_FULL);
    CHECK_EQ_I64(test, outindex_pin(outkit_index(0), many, OUTINDEX_PINS), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(0, 3), OUTINDEX_FULL);
    CHECK_EQ_U64(test, times_pinned(1, 0), 1);
    CHECK_EQ_U64(test, times_pinned(1, OUTINDEX_PINS - 1), 1);
    CHECK_EQ_I64(test, outindex_unpin(outkit_index(0), many, OUTINDEX_PINS), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(1, 0), 0);
}

static void t_a_damaged_list_of_a_living_one_is_said(ctest_t *test) {
    outindex_pinned pinned;
    setup(test);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    const size_t count = outkit_read("pins-00", bytes, sizeof bytes);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(1)), OUTINDEX_OK);
    for (size_t place = 0; place < count; place++) {
        bytes[place] ^= 1u;
        CHECK(test, outkit_write("pins-00", bytes, count));
        CHECK_EQ_I64(test, outindex_pins(outkit_index(1), 0, &pinned), OUTINDEX_DAMAGED);
        bytes[place] ^= 1u;
        CHECK(test, pinned.count == 0u && outkit_write("pins-00", bytes, count));
        CHECK_EQ_I64(test, outindex_pins(outkit_index(1), 0, &pinned), OUTINDEX_OK);
        CHECK(test, pinned.count == 1u && outkit_write("pins-00", bytes, place));
        CHECK_EQ_I64(test, outindex_pins(outkit_index(1), 0, &pinned), OUTINDEX_DAMAGED);
    }
    outkit_die(0);
    CHECK_EQ_I64(test, outindex_pins(outkit_index(1), 0, &pinned), OUTINDEX_OK);
    CHECK_EQ_U64(test, outkit_size("pins-00"), 0);
}

static void t_pins_are_read_only_while_the_file_is_held(ctest_t *test) {
    outindex_pinned pinned;
    setup(test);
    CHECK_EQ_I64(test, outindex_pins(outkit_index(1), 0, &pinned), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(1)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_pins(outkit_index(1), OUTINDEX_PLACES, &pinned), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_BUSY);
    CHECK_EQ_I64(test, outindex_pin(outkit_index(0), NULL, 0), OUTINDEX_OK);
    CHECK_EQ_I64(test, unpin(0, 5), OUTINDEX_OK);
    CHECK_EQ_I64(test, pin(1, 6), OUTINDEX_OK);
    outindex_release(outkit_index(1));
    CHECK_EQ_U64(test, times_pinned(1, 5), 0);
    CHECK_EQ_U64(test, times_pinned(0, 6), 1);
}

static void t_a_pin_that_was_not_written_does_not_count(ctest_t *test) {
    setup(test);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    CHECK(test, outkit_fault(SIMFS_FAULT_RENAME_IO, 1));
    CHECK_EQ_I64(test, pin(0, 6), OUTINDEX_FAILED);
    CHECK_EQ_U64(test, times_pinned(0, 6), 0);
    CHECK_EQ_I64(test, pin(0, 7), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(1, 5), 1);
    CHECK_EQ_U64(test, times_pinned(1, 6), 0);
    CHECK_EQ_U64(test, times_pinned(1, 7), 1);
}

static void t_the_last_free_place_is_found(ctest_t *test) {
    char name[SMALL_BYTES];
    setup(test);
    for (uint32_t place = 0; place + 1u < OUTINDEX_PLACES; place++) {
        (void)snprintf(name, sizeof name, "pins-%02u.lock", place);
        CHECK(test, outkit_occupy(place, name));
    }
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    CHECK(test, outkit_size("pins-63") > 0u);
    CHECK_EQ_I64(test, pin(1, 6), OUTINDEX_FULL);
    CHECK_EQ_U64(test, times_pinned(1, 5), 1);
    outkit_die(0);
    CHECK_EQ_I64(test, pin(1, 6), OUTINDEX_OK);
}

static void t_a_count_that_is_too_large_is_damage(ctest_t *test) {
    outindex_pinned pinned;
    setup(test);
    CHECK_EQ_I64(test, pin(0, 5), OUTINDEX_OK);
    const size_t count = outkit_read("pins-00", bytes, sizeof bytes);
    const uint64_t large = 1u + (UINT64_MAX / sizeof(outindex_digest) + 1u);
    memcpy(bytes + sizeof large, &large, sizeof large);
    const uint64_t sum = outkit_sum(bytes + sizeof sum, count - sizeof sum);
    memcpy(bytes, &sum, sizeof sum);
    CHECK(test, outkit_write("pins-00", bytes, count));
    CHECK_EQ_I64(test, outindex_hold(outkit_index(1)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_pins(outkit_index(1), 0, &pinned), OUTINDEX_DAMAGED);
}

static void t_an_unpin_that_was_not_written_can_be_repeated(ctest_t *test) {
    const outindex_digest digests[] = {outkit_digest(5), outkit_digest(6)};
    setup(test);
    CHECK_EQ_I64(test, outindex_pin(outkit_index(0), digests, 2), OUTINDEX_OK);
    CHECK(test, pin(0, 5) == OUTINDEX_OK && pin(0, 7) == OUTINDEX_OK);
    CHECK(test, outkit_fault(SIMFS_FAULT_RENAME_IO, 1));
    CHECK_EQ_I64(test, outindex_unpin(outkit_index(0), digests, 2), OUTINDEX_FAILED);
    CHECK_EQ_I64(test, outindex_unpin(outkit_index(0), digests, 2), OUTINDEX_OK);
    CHECK_EQ_U64(test, times_pinned(1, 5), 1);
    CHECK_EQ_U64(test, times_pinned(1, 6), 0);
    CHECK_EQ_U64(test, times_pinned(1, 7), 1);
}

CTEST_SUITE("outindex_pin", {"everybody_sees_the_pins_of_the_living", t_everybody_sees_the_pins_of_the_living},
            {"the_pins_of_the_dead_go_and_their_place_is_free", t_the_pins_of_the_dead_go_and_their_place_is_free},
            {"a_new_owner_of_a_place_does_not_inherit", t_a_new_owner_of_a_place_does_not_inherit},
            {"two_pins_need_two_unpins", t_two_pins_need_two_unpins},
            {"a_full_list_is_refused_whole", t_a_full_list_is_refused_whole},
            {"the_last_free_place_is_found", t_the_last_free_place_is_found},
            {"a_damaged_list_of_a_living_one_is_said", t_a_damaged_list_of_a_living_one_is_said},
            {"an_unpin_that_was_not_written_can_be_repeated", t_an_unpin_that_was_not_written_can_be_repeated},
            {"a_count_that_is_too_large_is_damage", t_a_count_that_is_too_large_is_damage},
            {"pins_are_read_only_while_the_file_is_held", t_pins_are_read_only_while_the_file_is_held},
            {"a_pin_that_was_not_written_does_not_count", t_a_pin_that_was_not_written_does_not_count})
