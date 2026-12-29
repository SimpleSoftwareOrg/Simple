#ifndef LIB_DRV_PAGEREAD_SRC_PAGEREAD_NARROW_H
#define LIB_DRV_PAGEREAD_SRC_PAGEREAD_NARROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

__attribute__((warn_unused_result)) static inline bool pageread_narrow_u8(size_t value, uint8_t *out) {
    if (value > UINT8_MAX) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

__attribute__((warn_unused_result)) static inline bool pageread_narrow_u16(size_t value, uint16_t *out) {
    if (value > UINT16_MAX) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

__attribute__((warn_unused_result)) static inline bool pageread_narrow_u32(uint64_t value, uint32_t *out) {
    if (value > UINT32_MAX) {
        return false;
    }
    memcpy(out, &value, sizeof *out);
    return true;
}

#endif
