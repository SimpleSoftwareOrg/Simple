#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_TYPE_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_KIT_TYPE_H

#include <limits.h>
#include <stdint.h>

typedef struct ctest ctest_t;

static inline uint32_t posting_kit_u32(uint64_t value) {
    return value > UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

static inline uint32_t posting_kit_seconds(int64_t value) {
    return value < 0 ? 0u : posting_kit_u32((uint64_t)value);
}

static inline uint16_t posting_kit_u16(uint64_t value) {
    return value > UINT16_MAX ? UINT16_MAX : (uint16_t)value;
}

static inline uint8_t posting_kit_u8(uint64_t value) {
    return value > UINT8_MAX ? UINT8_MAX : (uint8_t)value;
}

static inline int posting_kit_int(uint64_t value) {
    return value > INT_MAX ? INT_MAX : (int)value;
}

#endif
