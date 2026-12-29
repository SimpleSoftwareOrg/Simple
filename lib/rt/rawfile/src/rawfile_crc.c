#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

enum { STEP_BYTES = 8, BYTE_BITS = 8, BYTE_MASK = 0xFF };

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the first byte of a step is the lowest of its word");

static const uint32_t CRC_START = 0xFFFFFFFFu;
static const uint32_t CRC_FINISH = 0xFFFFFFFFu;

static uint32_t step_whole(uint32_t crc, const unsigned char *data) {
    uint64_t word;
    uint32_t folded = 0;
    memcpy(&word, data, sizeof word);
    word ^= crc;
    for (unsigned slice = STEP_BYTES; slice > 0; slice--) {
        folded ^= rawfile_crc_tables[slice - 1u][word & BYTE_MASK];
        word >>= BYTE_BITS;
    }
    return folded;
}

static uint32_t step_bytes(uint32_t crc, const unsigned char *data, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        crc = rawfile_crc_tables[0][(crc ^ data[index]) & BYTE_MASK] ^ (crc >> BYTE_BITS);
    }
    return crc;
}

uint32_t rawfile_crc32c(const void *bytes, size_t count) {
    const unsigned char *data = bytes;
    uint32_t crc = CRC_START;
    size_t index = 0;
    if (data == NULL) return 0;
    while (count - index >= STEP_BYTES) {
        crc = step_whole(crc, data + index);
        index += STEP_BYTES;
    }
    crc = step_bytes(crc, data + index, count - index);
    return crc ^ CRC_FINISH;
}
