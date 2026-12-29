#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"

static void the_last_value_fits_and_the_next_does_not(ctest_t *t) {
    uint16_t small = 7;
    uint32_t middle = 7;
    CHECK(t, !core_narrow_u16((uint64_t)UINT16_MAX + 1u, &small) && small == 7u);
    CHECK(t, core_narrow_u16(UINT16_MAX, &small) && small == UINT16_MAX);
    CHECK(t, !core_narrow_u32((uint64_t)UINT32_MAX + 1u, &middle) && middle == 7u);
    CHECK(t, core_narrow_u32(UINT32_MAX, &middle) && middle == UINT32_MAX);
}

static void a_signed_number_has_two_ends(ctest_t *t) {
    int32_t cents = 7;
    CHECK(t, !core_narrow_i32((int64_t)INT32_MAX + 1, &cents) && !core_narrow_i32((int64_t)INT32_MIN - 1, &cents) && cents == 7);
    CHECK(t, core_narrow_i32(INT32_MIN, &cents) && cents == INT32_MIN);
    CHECK(t, core_narrow_i32(INT32_MAX, &cents) && cents == INT32_MAX);
}

static void a_byte_ends_at_255(ctest_t *t) {
    uint8_t byte = 7;
    CHECK(t, !core_narrow_u8((uint64_t)UINT8_MAX + 1u, &byte) && byte == 7u);
    CHECK(t, core_narrow_u8(UINT8_MAX, &byte) && byte == UINT8_MAX);
}

CTEST_SUITE("narrow",
    {"a_byte_ends_at_255", a_byte_ends_at_255},
    {"the_last_value_fits_and_the_next_does_not", the_last_value_fits_and_the_next_does_not},
    {"a_signed_number_has_two_ends", a_signed_number_has_two_ends})
