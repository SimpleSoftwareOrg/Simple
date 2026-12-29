/* lib/base/core/narrow.h: a number into a smaller type. False, and `*out` as it was, when the value does not fit. */
#ifndef CORE_NARROW_H
#define CORE_NARROW_H

#include <stdbool.h>
#include <stdint.h>

__attribute__((warn_unused_result)) static inline bool core_narrow_u8(uint64_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    *out = value & UINT8_MAX;
    return true;
}

__attribute__((warn_unused_result)) static inline bool core_narrow_u16(uint64_t value, uint16_t *out) {
    if (value > UINT16_MAX) return false;
    *out = value & UINT16_MAX;
    return true;
}

__attribute__((warn_unused_result)) static inline bool core_narrow_u32(uint64_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    *out = value & UINT32_MAX;
    return true;
}

__attribute__((warn_unused_result)) static inline bool core_narrow_i32(int64_t value, int32_t *out) {
    if (value < INT32_MIN || value > INT32_MAX) return false;
    int32_t above = value & INT32_MAX;
    *out = value < 0 ? INT32_MIN + above : above;
    return true;
}

#endif
