#include "lib/sim/testfit/testfit.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "rt/conv.h"
#include "rt/require.h"

void testfit_sure(bool held) { rigor_require(held); }

uint8_t testfit_u8(uint64_t value) {
    uint8_t small = 0;
    rigor_require(core_narrow_u8(value, &small));
    return small;
}

uint16_t testfit_u16(uint64_t value) {
    uint16_t small = 0;
    rigor_require(core_narrow_u16(value, &small));
    return small;
}

uint32_t testfit_u32(uint64_t value) {
    uint32_t small = 0;
    rigor_require(core_narrow_u32(value, &small));
    return small;
}

int32_t testfit_i32(uint64_t value) {
    int32_t small = 0;
    rigor_require(value <= INT32_MAX && core_narrow_i32((int64_t)value, &small));
    return small;
}

uint8_t testfit_signed_u8(int64_t value) {
    uint8_t small = 0;
    rigor_require(value >= 0 && core_narrow_u8((uint64_t)value, &small));
    return small;
}

uint16_t testfit_signed_u16(int64_t value) {
    uint16_t small = 0;
    rigor_require(value >= 0 && core_narrow_u16((uint64_t)value, &small));
    return small;
}

int16_t testfit_signed_i16(int64_t value) {
    if (value >= INT16_MIN && value <= INT16_MAX) {
        return value < 0 ? INT16_MIN + ((value - INT16_MIN) & INT16_MAX) : value & INT16_MAX;
    }
    rigor_require(false);
    return 0;
}

uint32_t testfit_signed_u32(int64_t value) {
    uint32_t small = 0;
    rigor_require(value >= 0 && core_narrow_u32((uint64_t)value, &small));
    return small;
}

int32_t testfit_signed_i32(int64_t value) {
    int32_t small = 0;
    rigor_require(core_narrow_i32(value, &small));
    return small;
}

uint8_t testfit_low_u8(int64_t value) {
    return conv_low_u8((uint64_t)value);
}

uint16_t testfit_low_u16(int64_t value) {
    return conv_low_u16((uint64_t)value);
}

uint32_t testfit_low_u32(int64_t value) {
    return conv_low_u32((uint64_t)value);
}

int32_t testfit_low_i32(int64_t value) {
    uint32_t low = testfit_low_u32(value);
    int32_t result = 0;
    memcpy(&result, &low, sizeof result);
    return result;
}

char testfit_ascii(int64_t value) {
    if (value >= 0 && value <= CHAR_MAX) return value & CHAR_MAX;
    rigor_require(false);
    return 0;
}
