#include "lib/base/core/narrow.h"
#include "rt/conv.h"
#include "rt/platform.h"

uint8_t core_low_u8(uint64_t value) {
    return conv_low_u8(value);
}

uint16_t core_low_u16(uint64_t value) {
    return conv_low_u16(value);
}

uint32_t core_low_u32(uint64_t value) {
    return conv_low_u32(value);
}
