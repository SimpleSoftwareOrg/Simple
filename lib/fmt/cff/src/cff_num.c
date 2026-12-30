#include "lib/base/core/bytes.h"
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

enum { CFF_FIXED_PER_256TH = CFF_FIXED_ONE / 256, CFF_FIXED_HALF_256TH = CFF_FIXED_PER_256TH / 2 };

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

uint32_t cff_read_offset_be(const uint8_t *bytes, uint8_t off_size) {
    uint32_t value = 0;
    for (uint8_t step = 0; step < off_size; step++) {
        value = (value << CORE_BITS_OF_BYTE) | (uint32_t)bytes[step];
    }
    return value;
}

int32_t cff_u32_to_i32(uint32_t bits) {
    if (bits <= INT32_MAX) {
        return (int32_t)bits;
    }
    return (int32_t)(bits & INT32_MAX) + INT32_MIN;
}

int32_t cff_i16_to_fixed(int32_t whole) {
    uint32_t shifted = (uint32_t)whole * CFF_FIXED_ONE;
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
    int32_t quotient = value / CFF_FIXED_PER_256TH;
    int32_t remainder = value % CFF_FIXED_PER_256TH;
    if (remainder >= CFF_FIXED_HALF_256TH) {
        return quotient + 1;
    }
    if (remainder <= -CFF_FIXED_HALF_256TH) {
        return quotient - 1;
    }
    return quotient;
}

bool cff_fixed_is_whole(int32_t value) {
    uint32_t bits = (uint32_t)value;
    return (bits & UINT16_MAX) == 0u;
}

uint64_t cff_abs_diff_i32(int32_t end_val, int32_t start_val) {
    int64_t diff = (int64_t)end_val - (int64_t)start_val;
    if (diff < 0) {
        return (uint64_t)(0 - diff);
    }
    return (uint64_t)diff;
}
