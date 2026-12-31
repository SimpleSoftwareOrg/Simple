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

static void a_small_signed_number_keeps_every_value(ctest_t *t) {
    int16_t minutes = 7;
    uint32_t wrong = 0;
    for (int32_t value = INT16_MIN; value <= INT16_MAX; value++) {
        if (!core_narrow_i16(value, &minutes) || minutes != value) wrong++;
    }
    CHECK_EQ_U64(t, wrong, 0);
    minutes = 7;
    CHECK(t, !core_narrow_i16((int64_t)INT16_MAX + 1, &minutes) && !core_narrow_i16((int64_t)INT16_MIN - 1, &minutes) && minutes == 7);
    CHECK(t, !core_narrow_i16(INT64_MAX, &minutes) && !core_narrow_i16(INT64_MIN, &minutes) && minutes == 7);
}

static void a_byte_ends_at_255(ctest_t *t) {
    uint8_t byte = 7;
    CHECK(t, !core_narrow_u8((uint64_t)UINT8_MAX + 1u, &byte) && byte == 7u);
    CHECK(t, core_narrow_u8(UINT8_MAX, &byte) && byte == UINT8_MAX);
}

static void a_small_count_stops_at_its_limit(ctest_t *t) {
    CHECK(t, core_at_most_u8(0, 9) == 0u && core_at_most_u8(8, 9) == 8u && core_at_most_u8(9, 9) == 9u && core_at_most_u8(10, 9) == 9u);
}

static void a_count_stops_at_its_limit(ctest_t *t) {
    CHECK(t, core_at_most_u16(299, 300) == 299u && core_at_most_u16(300, 300) == 300u && core_at_most_u16(301, 300) == 300u);
    CHECK(t, core_at_most_u32(69999, 70000) == 69999u && core_at_most_u32(70000, 70000) == 70000u);
    CHECK(t, core_at_most_u32(70001, 70000) == 70000u);
}

static void a_count_stops_at_the_end_of_its_type(ctest_t *t) {
    CHECK(t, core_at_most_u8(UINT8_MAX, UINT8_MAX) == UINT8_MAX && core_at_most_u8((uint64_t)UINT8_MAX + 1u, UINT8_MAX) == UINT8_MAX);
    CHECK(t, core_at_most_u16(UINT16_MAX, UINT16_MAX) == UINT16_MAX);
    CHECK(t, core_at_most_u16((uint64_t)UINT16_MAX + 1u, UINT16_MAX) == UINT16_MAX);
    CHECK(t, core_at_most_u32(UINT32_MAX, UINT32_MAX) == UINT32_MAX);
    CHECK(t, core_at_most_u32((uint64_t)UINT32_MAX + 1u, UINT32_MAX) == UINT32_MAX && core_at_most_u32(UINT64_MAX, 7) == 7u);
}

static void the_low_bits_are_kept_and_the_rest_is_dropped(ctest_t *t) {
    CHECK(t, core_low_u8(0x1FFu) == 0xFFu && core_low_u8(0x100u) == 0u && core_low_u8(7u) == 7u);
    CHECK(t, core_low_u16(0x12345u) == 0x2345u && core_low_u16(UINT16_MAX) == UINT16_MAX);
    CHECK(t, core_low_u32(0x123456789u) == 0x23456789u && core_low_u32(UINT64_MAX) == UINT32_MAX);
}

static void nothing_is_left_when_all_is_taken(ctest_t *t) {
    CHECK(t, core_left_u32(10, 0) == 10u && core_left_u32(10, 9) == 1u && core_left_u32(10, 10) == 0u && core_left_u32(10, 11) == 0u);
    CHECK(t, core_left_u32(UINT32_MAX, 0) == UINT32_MAX && core_left_u32(UINT32_MAX, (uint64_t)UINT32_MAX + 1u) == 0u);
    CHECK(t, core_left_u32(0, 0) == 0u && core_left_u32(0, UINT64_MAX) == 0u);
}

static void a_signed_number_stops_at_both_ends(ctest_t *t) {
    CHECK(t, core_clamp_i32(INT32_MAX) == INT32_MAX && core_clamp_i32((int64_t)INT32_MAX + 1) == INT32_MAX);
    CHECK(t, core_clamp_i32(INT32_MIN) == INT32_MIN && core_clamp_i32((int64_t)INT32_MIN - 1) == INT32_MIN);
    CHECK(t, core_clamp_i32(-5) == -5 && core_clamp_i32(0) == 0 && core_clamp_i32(INT64_MIN) == INT32_MIN && core_clamp_i32(INT64_MAX) == INT32_MAX);
}

CTEST_SUITE("narrow",
    {"a_byte_ends_at_255", a_byte_ends_at_255},
    {"the_last_value_fits_and_the_next_does_not", the_last_value_fits_and_the_next_does_not},
    {"a_signed_number_has_two_ends", a_signed_number_has_two_ends},
    {"a_small_signed_number_keeps_every_value", a_small_signed_number_keeps_every_value},
    {"a_small_count_stops_at_its_limit", a_small_count_stops_at_its_limit},
    {"a_count_stops_at_its_limit", a_count_stops_at_its_limit},
    {"a_count_stops_at_the_end_of_its_type", a_count_stops_at_the_end_of_its_type},
    {"the_low_bits_are_kept_and_the_rest_is_dropped", the_low_bits_are_kept_and_the_rest_is_dropped},
    {"nothing_is_left_when_all_is_taken", nothing_is_left_when_all_is_taken},
    {"a_signed_number_stops_at_both_ends", a_signed_number_stops_at_both_ends})
