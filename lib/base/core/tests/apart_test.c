#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/apart.h"

enum { PLACES = 12 };

static unsigned char room[PLACES * 2];

static bool share_a_byte(size_t left, size_t left_bytes, size_t right, size_t right_bytes) {
    for (size_t place = left; place < left + left_bytes; place++) {
        if (place >= right && place - right < right_bytes) return true;
    }
    return false;
}

static void t_ranges_with_bytes_are_apart_exactly_when_they_share_none(ctest_t *test) {
    uint32_t wrong = 0;
    for (size_t left = 0; left < PLACES; left++) {
        for (size_t right = 0; right < PLACES; right++) {
            for (size_t sizes = 0; sizes < PLACES * PLACES; sizes++) {
                size_t left_bytes = sizes / PLACES + 1u;
                size_t right_bytes = sizes % PLACES + 1u;
                bool apart = core_apart(room + left, left_bytes, room + right, right_bytes);
                wrong += apart == share_a_byte(left, left_bytes, right, right_bytes) ? 1u : 0u;
            }
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_a_length_past_the_end_of_memory_does_not_wrap(ctest_t *test) {
    CHECK(test, !core_apart(room, SIZE_MAX, room + 4, 1));
    CHECK(test, !core_apart(room + 4, 1, room, SIZE_MAX));
    CHECK(test, core_apart(room, 4, room + 4, SIZE_MAX));
}

static void t_an_empty_range_meets_only_strictly_inside(ctest_t *test) {
    CHECK(test, core_apart(room, 0, room, 4) && core_apart(room + 4, 0, room, 4));
    CHECK(test, core_apart(room, 0, room, 0) && core_apart(room, 4, room, 0));
    CHECK(test, !core_apart(room + 2, 0, room, 4) && !core_apart(room, 4, room + 2, 0));
}

CTEST_SUITE("core_apart",
            {"ranges_with_bytes_are_apart_exactly_when_they_share_none",
             t_ranges_with_bytes_are_apart_exactly_when_they_share_none},
            {"a_length_past_the_end_of_memory_does_not_wrap", t_a_length_past_the_end_of_memory_does_not_wrap},
            {"an_empty_range_meets_only_strictly_inside", t_an_empty_range_meets_only_strictly_inside})
