#include <stdint.h>

#include "lib/drv/listframe/src/listframe_internal.h"

enum { LISTFRAME_NIBBLE_BITS = 4, LISTFRAME_NIBBLES = 16 };

static const uint32_t listframe_sums[LISTFRAME_NIBBLES] = {0x00000000, 0x105EC76F, 0x20BD8EDE, 0x30E349B1, 0x417B1DBC, 0x5125DAD3,
                                                           0x61C69362, 0x7198540D, 0x82F63B78, 0x92A8FC17, 0xA24BB5A6, 0xB21572C9,
                                                           0xC38D26C4, 0xD3D3E1AB, 0xE330A81A, 0xF36E6F75};

uint32_t listframe_sum(const unsigned char *bytes, uint32_t length) {
    uint32_t sum = UINT32_MAX;
    for (uint32_t index = 0; index < length; index++) {
        sum ^= bytes[index];
        sum = sum >> LISTFRAME_NIBBLE_BITS ^ listframe_sums[sum % LISTFRAME_NIBBLES];
        sum = sum >> LISTFRAME_NIBBLE_BITS ^ listframe_sums[sum % LISTFRAME_NIBBLES];
    }
    return sum ^ UINT32_MAX;
}
