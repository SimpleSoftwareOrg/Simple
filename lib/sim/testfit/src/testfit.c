#include "lib/sim/testfit/testfit.h"

#include <limits.h>
#include <string.h>

#include "lib/base/core/narrow.h"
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
    rigor_require(value <= INT32_MAX);
    return value & INT32_MAX;
}

uint8_t testfit_signed_u8(int64_t value) {
    rigor_require(value >= 0 && value <= UINT8_MAX);
    return value & UINT8_MAX;
}

uint16_t testfit_signed_u16(int64_t value) {
    rigor_require(value >= 0 && value <= UINT16_MAX);
    return value & UINT16_MAX;
}

int16_t testfit_signed_i16(int64_t value) {
    int16_t above = value & INT16_MAX;
    rigor_require(value >= INT16_MIN && value <= INT16_MAX);
    return value < 0 ? INT16_MIN + above : above;
}

uint32_t testfit_signed_u32(int64_t value) {
    rigor_require(value >= 0 && value <= UINT32_MAX);
    return value & UINT32_MAX;
}

int32_t testfit_signed_i32(int64_t value) {
    int32_t small = 0;
    rigor_require(core_narrow_i32(value, &small));
    return small;
}

uint8_t testfit_low_u8(int64_t value) {
    return (uint64_t)value & UINT8_MAX;
}

uint32_t testfit_low_u32(int64_t value) {
    return (uint64_t)value & UINT32_MAX;
}

int32_t testfit_low_i32(int64_t value) {
    uint32_t low = testfit_low_u32(value);
    int32_t result = 0;
    memcpy(&result, &low, sizeof result);
    return result;
}

char testfit_ascii(int64_t value) {
    rigor_require(value >= 0 && value <= CHAR_MAX);
    return value & CHAR_MAX;
}
