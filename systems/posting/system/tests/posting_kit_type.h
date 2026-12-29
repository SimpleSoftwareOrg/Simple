#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_TYPE_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_TYPE_H

#include <limits.h>
#include <stdint.h>

typedef struct ctest ctest_t;

__attribute__((warn_unused_result)) static inline uint32_t posting_kit_u32(uint64_t value) {
    if (value > UINT32_MAX) return UINT32_MAX;
    return value & UINT32_MAX;
}

__attribute__((warn_unused_result)) static inline uint32_t posting_kit_seconds(int64_t value) {
    return value < 0 ? 0u : posting_kit_u32((uint64_t)value);
}

__attribute__((warn_unused_result)) static inline uint16_t posting_kit_u16(uint64_t value) {
    if (value > UINT16_MAX) return UINT16_MAX;
    return value & UINT16_MAX;
}

__attribute__((warn_unused_result)) static inline uint8_t posting_kit_u8(uint64_t value) {
    if (value > UINT8_MAX) return UINT8_MAX;
    return value & UINT8_MAX;
}

__attribute__((warn_unused_result)) static inline int posting_kit_int(uint64_t value) {
    if (value > INT_MAX) return INT_MAX;
    return value & INT_MAX;
}

#endif
