#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/verwire/src/verwire_internal.h"

enum { HALF_BITS = 4, HALF_VALUES = 16 };

static const uint32_t half_sums[HALF_VALUES] = {0x00000000, 0x105EC76F, 0x20BD8EDE, 0x30E349B1, 0x417B1DBC, 0x5125DAD3, 0x61C69362, 0x7198540D,
                                                0x82F63B78, 0x92A8FC17, 0xA24BB5A6, 0xB21572C9, 0xC38D26C4, 0xD3D3E1AB, 0xE330A81A, 0xF36E6F75};

static uint32_t half_step(uint32_t sum) {
    return (sum >> HALF_BITS) ^ half_sums[sum % HALF_VALUES];
}

uint32_t verwire_crc32c(const uint8_t *bytes, size_t length) {
    uint32_t sum = UINT32_MAX;
    for (size_t place = 0; place < length; place++) {
        sum = half_step(half_step(sum ^ bytes[place]));
    }
    return sum ^ UINT32_MAX;
}
