#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/rawfile/src/rawfile_internal.h"

static const unsigned char rawfile_magic[RAWFILE_MAGIC_BYTES] = {'S', 'I', 'M', 'P', 'L', 'E', 'E', 'V'};

void rawfile_header_build(unsigned char *header, uint32_t group_max, const unsigned char *value) {
    memset(header, 0, RAWFILE_HEADER_BYTES);
    memcpy(header, rawfile_magic, sizeof rawfile_magic);
    core_store_le32(header + RAWFILE_HEADER_VERSION_AT, RAWFILE_VERSION);
    core_store_le32(header + RAWFILE_HEADER_SIZE_AT, RAWFILE_HEADER_BYTES);
    core_store_le32(header + RAWFILE_HEADER_GROUP_MAX_AT, group_max);
    core_store_le32(header + RAWFILE_HEADER_FRAME_AT, RAWFILE_FRAME_BYTES);
    memcpy(header + RAWFILE_HEADER_VALUE_AT, value, RAWFILE_VALUE_BYTES);
    core_store_le32(header + RAWFILE_HEADER_CRC_AT, rawfile_crc32c(header, RAWFILE_HEADER_CRC_AT));
}

static bool header_sizes_valid(const unsigned char *header) {
    uint32_t group_max = core_load_le32(header + RAWFILE_HEADER_GROUP_MAX_AT);
    if (core_load_le32(header + RAWFILE_HEADER_VERSION_AT) != RAWFILE_VERSION) return false;
    if (core_load_le32(header + RAWFILE_HEADER_SIZE_AT) != RAWFILE_HEADER_BYTES) return false;
    if (core_load_le32(header + RAWFILE_HEADER_FRAME_AT) != RAWFILE_FRAME_BYTES) return false;
    return group_max >= RAWFILE_MIN_GROUP_BYTES && group_max <= RAWFILE_MAX_GROUP_BYTES;
}

bool rawfile_header_check(const unsigned char *header, uint32_t *group_max, uint64_t *value) {
    if (memcmp(header, rawfile_magic, sizeof rawfile_magic) != 0 || !header_sizes_valid(header)) return false;
    if (!rawfile_all_zero(header, RAWFILE_HEADER_ZERO_AT, RAWFILE_HEADER_CRC_AT)) return false;
    if (core_load_le32(header + RAWFILE_HEADER_CRC_AT) != rawfile_crc32c(header, RAWFILE_HEADER_CRC_AT)) return false;
    *group_max = core_load_le32(header + RAWFILE_HEADER_GROUP_MAX_AT);
    *value = core_load_le64(header + RAWFILE_HEADER_VALUE_AT);
    return true;
}
