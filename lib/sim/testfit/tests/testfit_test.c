#include "ctest/ctest.h"
#include "lib/sim/testfit/testfit.h"

#include <limits.h>

static volatile int64_t testfit_kept;

static void t_a_step_that_did_not_hold_ends_the_test(ctest_t *t) {
    testfit_sure(true);
    CHECK_TRAPS(t, testfit_sure(false));
}

static void t_value_that_fits_comes_back(ctest_t *t) {
    CHECK_EQ_U64(t, testfit_u8(0), 0);
    CHECK_EQ_U64(t, testfit_u8(UINT8_MAX), UINT8_MAX);
    CHECK_EQ_U64(t, testfit_u16(UINT16_MAX), UINT16_MAX);
    CHECK_EQ_U64(t, testfit_u32(UINT32_MAX), UINT32_MAX);
    CHECK_EQ_I64(t, testfit_i32(INT32_MAX), INT32_MAX);
    CHECK_EQ_U64(t, testfit_signed_u8(UINT8_MAX), UINT8_MAX);
    CHECK_EQ_U64(t, testfit_signed_u16(UINT16_MAX), UINT16_MAX);
    CHECK_EQ_U64(t, testfit_signed_u32(UINT32_MAX), UINT32_MAX);
    CHECK_EQ_I64(t, testfit_signed_i32(INT32_MIN), INT32_MIN);
    CHECK_EQ_I64(t, testfit_signed_i32(-1), -1);
    CHECK_EQ_I64(t, testfit_signed_i32(INT32_MAX), INT32_MAX);
    CHECK_EQ_I64(t, testfit_signed_i16(INT16_MIN), INT16_MIN);
    CHECK_EQ_I64(t, testfit_signed_i16(-1), -1);
    CHECK_EQ_I64(t, testfit_signed_i16(INT16_MAX), INT16_MAX);
    CHECK_EQ_I64(t, testfit_ascii('z'), 'z');
    CHECK_EQ_I64(t, testfit_ascii(CHAR_MAX), CHAR_MAX);
}

static void t_unsigned_value_too_large_ends_the_test(ctest_t *t) {
    CHECK_TRAPS(t, testfit_kept = testfit_u8(UINT8_MAX + 1u));
    CHECK_TRAPS(t, testfit_kept = testfit_u16(UINT16_MAX + 1u));
    CHECK_TRAPS(t, testfit_kept = testfit_u32(UINT32_MAX + UINT64_C(1)));
    CHECK_TRAPS(t, testfit_kept = testfit_i32(INT32_MAX + UINT64_C(1)));
}

static void t_signed_value_too_large_ends_the_test(ctest_t *t) {
    CHECK_TRAPS(t, testfit_kept = testfit_signed_u8(UINT8_MAX + 1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_u16(UINT16_MAX + 1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_u32(UINT32_MAX + INT64_C(1)));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_i32(INT32_MAX + INT64_C(1)));
}

static void t_value_below_the_type_ends_the_test(ctest_t *t) {
    CHECK_TRAPS(t, testfit_kept = testfit_signed_u8(-1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_u16(-1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_u32(-1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_i32(INT32_MIN - INT64_C(1)));
}

static void t_value_far_out_or_no_ascii_ends_the_test(ctest_t *t) {
    CHECK_TRAPS(t, testfit_kept = testfit_u32(UINT64_MAX));
    CHECK_TRAPS(t, testfit_kept = testfit_ascii(CHAR_MAX + 1));
    CHECK_TRAPS(t, testfit_kept = testfit_ascii(-1));
}

static void t_value_outside_sixteen_signed_bits_ends_the_test(ctest_t *t) {
    CHECK_TRAPS(t, testfit_kept = testfit_signed_i16(INT16_MAX + 1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_i16(INT16_MIN - 1));
    CHECK_TRAPS(t, testfit_kept = testfit_signed_i16(INT64_MIN));
}

static void t_low_bits_wrap_around_and_never_end_the_test(ctest_t *t) {
    CHECK_EQ_U64(t, testfit_low_u32(0), 0);
    CHECK_EQ_U64(t, testfit_low_u32(-1), UINT32_MAX);
    CHECK_EQ_U64(t, testfit_low_u32(UINT32_MAX + INT64_C(1)), 0);
    CHECK_EQ_U64(t, testfit_low_u32(INT64_MIN), 0);
    CHECK_EQ_U64(t, testfit_low_u32(INT64_MAX), UINT32_MAX);
    CHECK_EQ_U64(t, testfit_low_u8(-1), UINT8_MAX);
    CHECK_EQ_U64(t, testfit_low_u8(UINT8_MAX + 1), 0);
    CHECK_EQ_U64(t, testfit_low_u8(INT64_MIN), 0);
    CHECK_EQ_U64(t, testfit_low_u16(-1), UINT16_MAX);
    CHECK_EQ_U64(t, testfit_low_u16(UINT16_MAX + INT64_C(1)), 0);
    CHECK_EQ_U64(t, testfit_low_u16(INT64_MIN), 0);
    CHECK_EQ_I64(t, testfit_low_i32(0), 0);
    CHECK_EQ_I64(t, testfit_low_i32(-1), -1);
    CHECK_EQ_I64(t, testfit_low_i32(INT32_MIN), INT32_MIN);
    CHECK_EQ_I64(t, testfit_low_i32(INT32_MAX), INT32_MAX);
    CHECK_EQ_I64(t, testfit_low_i32(INT32_MAX + INT64_C(1)), INT32_MIN);
    CHECK_EQ_I64(t, testfit_low_i32(INT32_MIN - INT64_C(1)), INT32_MAX);
    CHECK_EQ_I64(t, testfit_low_i32(INT64_MIN), 0);
    CHECK_EQ_I64(t, testfit_low_i32(INT64_MAX), -1);
}

CTEST_SUITE("testfit", {"value_that_fits_comes_back", t_value_that_fits_comes_back},
            {"unsigned_value_too_large_ends_the_test", t_unsigned_value_too_large_ends_the_test},
            {"signed_value_too_large_ends_the_test", t_signed_value_too_large_ends_the_test},
            {"value_below_the_type_ends_the_test", t_value_below_the_type_ends_the_test},
            {"value_far_out_or_no_ascii_ends_the_test", t_value_far_out_or_no_ascii_ends_the_test},
            {"a_step_that_did_not_hold_ends_the_test", t_a_step_that_did_not_hold_ends_the_test},
            {"value_outside_sixteen_signed_bits_ends_the_test", t_value_outside_sixteen_signed_bits_ends_the_test},
            {"low_bits_wrap_around_and_never_end_the_test", t_low_bits_wrap_around_and_never_end_the_test})
