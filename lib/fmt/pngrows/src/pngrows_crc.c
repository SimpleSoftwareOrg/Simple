#include "lib/base/core/bytes.h"
#include "lib/fmt/pngrows/src/pngrows_internal.h"

static const uint32_t PNGROWS_CRC_POLYNOMIAL = 0xEDB88320u;

uint32_t pngrows_crc32(const uint8_t *bytes, size_t length) {
    uint32_t crc = UINT32_MAX;
    for (size_t index = 0; index < length; index++) {
        uint32_t next = bytes[index];
        crc ^= next;
        for (uint32_t bit = 0; bit < CORE_BITS_OF_BYTE; bit++) {
            uint32_t mask = 0u - (crc & 1u);
            crc = (crc >> 1) ^ (PNGROWS_CRC_POLYNOMIAL & mask);
        }
    }
    return ~crc;
}
