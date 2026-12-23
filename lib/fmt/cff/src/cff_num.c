#include "lib/fmt/cff/src/cff_internal.h"

#include <limits.h>
#include <string.h>

enum {
    CFF_BIAS_SMALL = 107,
    CFF_BIAS_MEDIUM = 1131,
    CFF_BIAS_LARGE = 32768,
    CFF_BIAS_LIMIT_SMALL = 1240,
    CFF_BIAS_LIMIT_MEDIUM = 33900
};

int32_t cff_subr_bias(uint32_t count) {
    if (count < CFF_BIAS_LIMIT_SMALL) {
        return CFF_BIAS_SMALL;
    }
    if (count < CFF_BIAS_LIMIT_MEDIUM) {
        return CFF_BIAS_MEDIUM;
    }
    return CFF_BIAS_LARGE;
}

bool cff_narrow_u16(uint64_t value, uint16_t *out) {
    if (value > UINT16_MAX) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

bool cff_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

uint16_t cff_read_u16_be(const uint8_t *bytes) {
    uint32_t high = (uint32_t)bytes[0] << 8;
    uint32_t low = (uint32_t)bytes[1];
    uint16_t result = 0u;
    if (cff_narrow_u16((uint64_t)(high | low), &result)) {
        return result;
    }
    return 0u;
}

uint32_t cff_read_u32_be(const uint8_t *bytes) {
    uint32_t value = (uint32_t)bytes[0] << 24;
    value |= (uint32_t)bytes[1] << 16;
    value |= (uint32_t)bytes[2] << 8;
    value |= (uint32_t)bytes[3];
    return value;
}

uint32_t cff_read_offset_be(const uint8_t *bytes, uint8_t off_size) {
    uint32_t value = 0;
    for (uint8_t step = 0; step < off_size; step++) {
        value = (value << 8) | (uint32_t)bytes[step];
    }
    return value;
}

int32_t cff_u32_to_i32(uint32_t bits) {
    if (bits <= 0x7FFFFFFFu) {
        return (int32_t)bits;
    }
    return (int32_t)(bits - 0x80000000u) - INT32_MAX - 1;
}

int32_t cff_i16_to_fixed(int32_t whole) {
    uint32_t shifted = (uint32_t)whole * 65536u;
    return cff_u32_to_i32(shifted);
}

bool cff_add_i32(int32_t left, int32_t right, int32_t *out) {
    if (right > 0 && left > INT32_MAX - right) {
        return false;
    }
    if (right < 0 && left < INT32_MIN - right) {
        return false;
    }
    *out = left + right;
    return true;
}

int32_t cff_round_to_256th(int32_t value) {
    int32_t quotient = value / 256;
    int32_t remainder = value % 256;
    if (remainder >= 128) {
        return quotient + 1;
    }
    if (remainder <= -128) {
        return quotient - 1;
    }
    return quotient;
}

bool cff_fixed_is_whole(int32_t value) {
    uint32_t bits = (uint32_t)value;
    return (bits & 0xFFFFu) == 0u;
}

uint64_t cff_abs_diff_i32(int32_t end_val, int32_t start_val) {
    int64_t diff = (int64_t)end_val - (int64_t)start_val;
    if (diff < 0) {
        return (uint64_t)(0 - diff);
    }
    return (uint64_t)diff;
}
