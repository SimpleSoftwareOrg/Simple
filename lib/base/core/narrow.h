/* lib/base/core/narrow.h: a number into a smaller type.
   core_narrow_*: false, and `*out` as it was, when the value does not fit. For what may only be stored whole.
   core_at_most_*: the value, or `limit` when the value is larger. For counts and times that stop at a limit.
   core_low_*: the low bits, the rest is dropped. For values that were checked when they were written, and for wrapping clocks.
   core_left_u32: what is left of `whole` after `taken`, never below 0.
   core_clamp_i32: the value, or the nearest end of int32_t. */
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

__attribute__((warn_unused_result)) static inline bool core_narrow_i16(int64_t value, int16_t *out) {
    if (value < INT16_MIN || value > INT16_MAX) return false;
    *out = value < 0 ? INT16_MIN + ((value - INT16_MIN) & INT16_MAX) : value & INT16_MAX;
    return true;
}

__attribute__((warn_unused_result)) static inline bool core_narrow_i32(int64_t value, int32_t *out) {
    if (value < INT32_MIN || value > INT32_MAX) return false;
    *out = value < 0 ? INT32_MIN + ((value - INT32_MIN) & INT32_MAX) : value & INT32_MAX;
    return true;
}

__attribute__((warn_unused_result)) static inline uint8_t core_at_most_u8(uint64_t value, uint8_t limit) {
    return value < limit ? value & UINT8_MAX : limit;
}

__attribute__((warn_unused_result)) static inline uint16_t core_at_most_u16(uint64_t value, uint16_t limit) {
    return value < limit ? value & UINT16_MAX : limit;
}

__attribute__((warn_unused_result)) static inline uint32_t core_at_most_u32(uint64_t value, uint32_t limit) {
    return value < limit ? value & UINT32_MAX : limit;
}

__attribute__((warn_unused_result)) uint8_t core_low_u8(uint64_t value);
__attribute__((warn_unused_result)) uint16_t core_low_u16(uint64_t value);
__attribute__((warn_unused_result)) uint32_t core_low_u32(uint64_t value);

__attribute__((warn_unused_result)) static inline uint32_t core_left_u32(uint32_t whole, uint64_t taken) {
    return taken < whole ? (whole - taken) & UINT32_MAX : 0u;
}

__attribute__((warn_unused_result)) static inline int32_t core_clamp_i32(int64_t value) {
    int32_t fitting = 0;
    if (core_narrow_i32(value, &fitting)) return fitting;
    return value < 0 ? INT32_MIN : INT32_MAX;
}

#endif
